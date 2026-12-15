// The importer on the device: tools/importer.py run by python.org's CPython in
// a process of the app's own (docs/android-install-round.md, wave I1, unit
// I1-i; seams 1 and 8). The game's flavour alone: its manifest
// (src/game/AndroidManifest.xml) declares Bof3xSetup$Host, and its APK holds
// the payload (assets/bof3x-python, tools/android_payload.py) and
// libbof3x_python.so (android/native/bof3x_python.cpp).
//
// THE CONTRACT (for the import screen, unit I1-u):
//
//   int rc = Bof3xSetup.run(context, new String[] {"setup", "--home", home, "--json-progress"}, line -> ...);
//
//   - argv is importer.py's argument list, as `python tools/importer.py ARGV...`
//     takes it on a computer ("check", "sources --home H add FILE",
//     "setup --home H --json-progress", "verify --cache C", ...).
//   - run() blocks until the command ends and returns its exit code (0 is
//     success; importer.py's own codes; 1 for an exception it did not catch,
//     whose traceback is in the log; 130 after cancel()), or one of the
//     EXIT_* codes below when the command could not run to its end.
//   - Call it from a worker thread, never from the main thread (it throws
//     IllegalStateException there): the binding's answers come on the main
//     thread.
//   - The listener gets each line the command writes to its stdout, without
//     the line end, in order, as it is written, on a thread of Bof3xSetup's
//     own (not the caller's), one at a time; run() returns after the last one.
//     For setup --json-progress that is only the `progress`, `done` and
//     `error` lines of docs/install-sources.md 4. The listener may be null.
//   - Everything else the command writes (stderr, and stdout too) goes to
//     logcat (tag bof3x.python) and to <home>/python.log, where home is the
//     app's external files folder (the game's home): one "==" line with the
//     arguments before each command, one with its exit code and time after.
//   - The command runs in the process "<package>:setup", never in the game's
//     process: no Python is loaded where the game runs, the setup's memory
//     (about 300 MB at its peak) is the system's again when the command ends,
//     and a crash of the interpreter ends that process alone (EXIT_ENDED).
//     That process ends about a second after the last Session closes (a
//     command still running ends with it); a Session opened in that second
//     takes the same process. A Session runs several commands in one
//     interpreter, one after another: the tools' modules are loaded again
//     for each command and the interpreter is not finalised (CPython does not
//     promise a second start in one process). run() is a Session of one
//     command. Commands of two Sessions at once wait for each other.
//   - The first command after an install or an update of the app whose
//     payload changed unpacks it into the app's files folder first (659
//     files, 37 MB, 1 to 2.3 s in the emulator; logged), and later commands
//     do not. Its first commands then write the tools' bytecode (5.5 MB).
//   - TMPDIR in that process is <home>/.bof3x-tmp, emptied when the process
//     starts; bytecode goes to <files>/bof3x-python/pycache.
//   - cancel() asks the running command to stop: KeyboardInterrupt in its
//     thread at its next Python instruction, as Ctrl-C on a computer, so it
//     leaves what Ctrl-C leaves there (the setup's *.new folders until the next
//     setup). A long step inside one C call (a decompression) ends first.
//     run() then returns 130 (or the command's own code if it ended first),
//     and the setup process ends after it: an interrupted interpreter takes
//     no other command (a Session's next run() returns EXIT_ENDED; open a new
//     one). Closing the Session instead ends the process where it stands, as
//     Android ending it would.
package org.bof3x.app;

import android.app.Service;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.res.AssetManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.os.SystemClock;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Arrays;
import java.util.Date;
import java.util.Locale;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

public final class Bof3xSetup {
    private Bof3xSetup() {}

    static final String TAG = "bof3x.python";

    /** The setup process ended before the command did (a crash, or Android ended it). */
    public static final int EXIT_ENDED = 250;
    /** The interpreter could not start: no payload for this device, an unpack that failed, no home. */
    public static final int EXIT_NO_START = 251;
    /** The setup process could not be reached. */
    public static final int EXIT_NO_PROCESS = 252;

    /** Each line of the command's stdout. */
    public interface Listener {
        void line(String line);
    }

    /** One command at a time: run(), and a Session's run(). */
    public static int run(Context context, String[] argv, Listener listener) throws InterruptedException {
        Session s = open(context);
        try {
            return s.run(argv, listener);
        } finally {
            s.close();
        }
    }

    /** The Session whose command runs now, for cancel(); null when none. */
    private static volatile Session sRunning;

    /** Cancel the command that runs now, if any (see the contract). From any thread. */
    public static void cancel() {
        Session s = sRunning;
        if (s != null) s.cancel();
    }

    /** A binding to the setup process: several commands in one interpreter. */
    public static Session open(Context context) throws InterruptedException {
        if (Looper.myLooper() == Looper.getMainLooper()) {
            throw new IllegalStateException("Bof3xSetup runs from a worker thread, not the main thread");
        }
        return new Session(context.getApplicationContext());
    }

    // Messages between the two processes.
    private static final int MSG_RUN = 1;      // to the host: argv; replyTo
    private static final int MSG_CANCEL = 2;   // to the host
    private static final int MSG_LINE = 3;     // to the client: one stdout line
    private static final int MSG_DONE = 4;     // to the client: arg1 the exit code

    public static final class Session implements AutoCloseable {
        private final Context mContext;
        private final HandlerThread mThread;
        private final CountDownLatch mBound = new CountDownLatch(1);
        private volatile Messenger mHost;
        private volatile boolean mDead;
        private volatile CountDownLatch mDone;
        private volatile int mRc;
        private volatile Listener mListener;
        private final Messenger mReply;
        private boolean mClosed;
        private final ServiceConnection mConn = new ServiceConnection() {
            @Override public void onServiceConnected(ComponentName n, IBinder b) {
                mHost = new Messenger(b);
                mBound.countDown();
            }
            @Override public void onServiceDisconnected(ComponentName n) { ended("the setup process ended"); }
            @Override public void onBindingDied(ComponentName n) { ended("the binding to the setup process died"); }
            @Override public void onNullBinding(ComponentName n) { ended("the setup process gave no binding"); }
        };

        Session(Context context) throws InterruptedException {
            mContext = context;
            mThread = new HandlerThread("bof3x-setup-lines");
            mThread.start();
            mReply = new Messenger(new Handler(mThread.getLooper()) {
                @Override public void handleMessage(Message m) {
                    if (m.what == MSG_LINE) {
                        Listener l = mListener;
                        String line = m.getData().getString("line");
                        if (l != null && line != null) {
                            try {
                                l.line(line);
                            } catch (RuntimeException e) {
                                Log.e(TAG, "the listener threw", e);
                            }
                        }
                    } else if (m.what == MSG_DONE) {
                        mRc = m.arg1;
                        CountDownLatch d = mDone;
                        if (d != null) d.countDown();
                    }
                }
            });
            boolean ok;
            try {
                ok = context.bindService(new Intent(context, Host.class), mConn, Context.BIND_AUTO_CREATE);
            } catch (SecurityException e) {
                Log.e(TAG, "bindService", e);
                ok = false;
            }
            if (!ok || !mBound.await(60, TimeUnit.SECONDS) || mHost == null) {
                Log.e(TAG, "the setup process could not be reached");
                mDead = true;
            }
        }

        private void ended(String why) {
            Log.w(TAG, why);
            mDead = true;
            mBound.countDown();
            CountDownLatch d = mDone;
            if (d != null) {
                mRc = EXIT_ENDED;
                d.countDown();
            }
        }

        /** As Bof3xSetup.run, in this Session's interpreter. */
        public synchronized int run(String[] argv, Listener listener) throws InterruptedException {
            if (mClosed) throw new IllegalStateException("the Session is closed");
            if (mDead || mHost == null) return mHost == null ? EXIT_NO_PROCESS : EXIT_ENDED;
            mListener = listener;
            CountDownLatch done = new CountDownLatch(1);
            mDone = done;
            mRc = EXIT_ENDED;
            Message m = Message.obtain(null, MSG_RUN);
            Bundle b = new Bundle();
            b.putStringArray("argv", argv);
            m.setData(b);
            m.replyTo = mReply;
            sRunning = this;
            try {
                mHost.send(m);
                // The answer comes on the lines thread after the last line;
                // a process that ends releases it too (ended()).
                done.await();
                // The last lines' handler ran before MSG_DONE's: one queue.
                return mRc;
            } catch (RemoteException e) {
                Log.e(TAG, "the setup process ended before the command was sent", e);
                return EXIT_ENDED;
            } finally {
                if (sRunning == this) sRunning = null;
                mDone = null;
                mListener = null;
            }
        }

        public void cancel() {
            Messenger h = mHost;
            if (h == null || mDead) return;
            try {
                h.send(Message.obtain(null, MSG_CANCEL));
            } catch (RemoteException e) {
                Log.w(TAG, "cancel: the setup process has ended", e);
            }
        }

        /** Ends the binding; the setup process ends when no Session holds it. */
        @Override public synchronized void close() {
            if (mClosed) return;
            mClosed = true;
            try {
                mContext.unbindService(mConn);
            } catch (IllegalArgumentException e) {
                // never bound
            }
            mThread.quitSafely();
        }
    }

    /** What the native start calls with the command's output. */
    interface Sink {
        void output(int stream, byte[] data);
    }

    /**
     * The setup process ("<package>:setup"): the payload unpacked, the
     * interpreter started once, the commands run one after another on one
     * thread. It ends its process when the last client unbinds.
     */
    public static final class Host extends Service {
        static final String ROOT = "bof3x-python";
        static final String ASSETS = "bof3x-python";
        static final String HOST_MODULE = "bof3x_android_host";
        static final String PY_XY = "3.14";

        static native int nativeStart(String root, String[] paths, String pycache, String tools, String host);
        static native int nativeRun(String[] argv, String home, Sink sink);
        static native void nativeCancel();

        // One interpreter for the process, whichever Host instance (a bind
        // after the last unbind makes a new one in the same process while it
        // has not ended yet): its thread, its queue and its start are static.
        private static final LinkedBlockingQueue<Runnable> sQueue = new LinkedBlockingQueue<>();
        private static Thread sThread;
        private static boolean sStarted;               // the python thread's alone
        private static int sStartRc;                   // the python thread's alone
        private static volatile boolean sReady;        // the interpreter has started: cancel() may reach it
        private static volatile boolean sCancelled;    // a cancel came: this interpreter takes no more commands
        private static File sHome;                     // the python thread's alone
        private static final Handler sMain = new Handler(Looper.getMainLooper());
        private static final Runnable sEnd = () -> {
            android.util.Log.i(TAG, "no client: the setup process ends");
            android.os.Process.killProcess(android.os.Process.myPid());
        };
        private Messenger mMessenger;

        @Override public void onCreate() {
            super.onCreate();
            sMain.removeCallbacks(sEnd);      // a new client came before the process ended
            mMessenger = new Messenger(new Handler(Looper.getMainLooper()) {
                @Override public void handleMessage(Message m) {
                    if (m.what == MSG_RUN) {
                        final String[] argv = m.getData().getStringArray("argv");
                        final Messenger reply = m.replyTo;
                        sQueue.add(() -> command(argv == null ? new String[0] : argv, reply));
                    } else if (m.what == MSG_CANCEL) {
                        if (sReady) {
                            sCancelled = true;
                            new Thread(Host::nativeCancel, "bof3x-setup-cancel").start();
                        }
                    }
                }
            });
            if (sThread == null) {
                // The interpreter's own thread: 64 MB of stack for the importer's
                // deepest recursion (the probe of wave I0 ran with as much).
                sThread = new Thread(null, () -> {
                    while (true) {
                        try {
                            sQueue.take().run();
                        } catch (InterruptedException e) {
                            return;
                        }
                    }
                }, "python", 64L << 20);
                sThread.setDaemon(true);
                sThread.start();
                Log.i(TAG, "the setup process starts (pid " + android.os.Process.myPid() + ")");
            }
        }

        @Override public IBinder onBind(Intent intent) {
            sMain.removeCallbacks(sEnd);
            return mMessenger.getBinder();
        }

        @Override public boolean onUnbind(Intent intent) {
            stopSelf();
            return false;
        }

        @Override public void onDestroy() {
            // No client: the interpreter cannot be finalised safely, so the
            // process ends and its memory is the system's again; a command
            // still running ends with it, as when Android ends the process.
            // A moment's grace for a bind already on its way (onCreate takes
            // the end back).
            sMain.postDelayed(sEnd, 1000);
            super.onDestroy();
        }

        private static void send(Messenger to, Message m) {
            try {
                to.send(m);
            } catch (RemoteException e) {
                Log.w(TAG, "the client has gone", e);
            }
        }

        private void command(String[] argv, Messenger reply) {
            long t0 = SystemClock.elapsedRealtime();
            PyLog log = new PyLog(this);
            log.write("== " + new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.ROOT).format(new Date())
                      + " importer.py " + String.join(" ", argv) + "\n");
            int rc;
            if (!sStarted) {
                sStarted = true;
                sStartRc = start(log);
                sReady = sStartRc == 0;
            }
            if (sCancelled) {
                rc = EXIT_ENDED;          // the process ends (below); this command never ran
            } else if (sStartRc != 0) {
                rc = EXIT_NO_START;
            } else {
                Lines out = new Lines(log, reply);
                rc = nativeRun(argv, sHome.getAbsolutePath(), out);
                out.flush();
            }
            long ms = SystemClock.elapsedRealtime() - t0;
            log.write("== exit " + rc + " after " + ms + " ms\n");
            log.close();
            Log.i(TAG, "importer.py " + String.join(" ", argv) + ": exit " + rc + " after " + ms + " ms");
            Message done = Message.obtain(null, MSG_DONE);
            done.arg1 = rc;
            if (reply != null) send(reply, done);
            if (sCancelled) {
                // KeyboardInterrupt can land anywhere, in the standard
                // library's own state too (a lock, a half-made import): the
                // interrupted interpreter is not trusted with another
                // command. The process ends; the Session's next run() returns
                // EXIT_ENDED, and a new Session gets a new process.
                android.util.Log.i(TAG, "after a cancel the setup process ends");
                sMain.postDelayed(() -> android.os.Process.killProcess(android.os.Process.myPid()), 100);
            }
        }

        /** The payload, TMPDIR and the interpreter; 0 or the step that failed (logged). */
        private int start(PyLog log) {
            sHome = getExternalFilesDir(null);
            if (sHome == null) {
                log.write("the system gives no external files folder (the home)\n");
                return 1;
            }
            File root = new File(getFilesDir(), ROOT);
            String abi = null;
            try {
                abi = unpack(root, log);
            } catch (IOException e) {
                Log.e(TAG, "the payload cannot be unpacked", e);
                log.write("the payload cannot be unpacked: " + e + "\n");
                return 2;
            }
            if (abi == null) {
                log.write("the APK has no interpreter for this device's ABIs " + Arrays.toString(Build.SUPPORTED_ABIS) + "\n");
                return 3;
            }
            // TMPDIR inside the home, made before Python starts on every API
            // level (Android 8.0 to 10 set none; docs/android-round.md 14.6);
            // the importer's tempfile.mkstemp lands there (build_reuse.py).
            File tmp = new File(sHome, ".bof3x-tmp");
            try {
                if (tmp.exists()) deleteTree(tmp);
                if (!tmp.mkdirs()) throw new IOException("cannot make " + tmp);
                Os.setenv("TMPDIR", tmp.getAbsolutePath(), true);
            } catch (IOException | ErrnoException e) {
                log.write("TMPDIR " + tmp + " cannot be made: " + e + "\n");
                return 4;
            }
            String lib = new File(root, "lib/python" + PY_XY).getAbsolutePath();
            String tools = new File(root, "bof3x/tools").getAbsolutePath();
            try {
                // The library this one needs by name, loaded first from the
                // files folder: the APK's lib/<abi>/ does not hold it (packed
                // in the payload; tools/android_payload.py).
                System.load(new File(root, "lib/libpython" + PY_XY + ".so").getAbsolutePath());
                // Any other library of the payload's lib/ (libcrypto_python.so
                // when it carries OpenSSL's _hashlib): loaded here so that an
                // extension module that needs it by name finds it loaded.
                File[] more = new File(root, "lib").listFiles();
                if (more != null) {
                    Arrays.sort(more);
                    for (File f : more) {
                        if (f.isFile() && f.getName().endsWith(".so") && !f.getName().startsWith("libpython")) {
                            System.load(f.getAbsolutePath());
                        }
                    }
                }
                System.loadLibrary("bof3x_python");
            } catch (UnsatisfiedLinkError e) {
                Log.e(TAG, "the interpreter's libraries cannot be loaded", e);
                log.write("the interpreter's libraries cannot be loaded: " + e + "\n");
                return 5;
            }
            String[] paths = {lib, lib + "/lib-dynload", new File(root, "host").getAbsolutePath(), tools};
            int rc = nativeStart(root.getAbsolutePath(), paths, new File(root, "pycache").getAbsolutePath(), tools,
                                 HOST_MODULE);
            if (rc != 0) {
                log.write("the interpreter did not start (" + rc + "; logcat, tag " + TAG + ")\n");
                return 10 + rc;
            }
            return 0;
        }

        /**
         * <files>/bof3x-python from the APK's assets when its payload.id is
         * not the APK's: the shared zip and this device's ABI's, into a new
         * folder that replaces the old one when it is whole. The ABI is the
         * first of the device's that the APK has (the rule Android uses for
         * lib/<abi>/). Returns the ABI, or null when none fits.
         */
        private String unpack(File root, PyLog log) throws IOException {
            AssetManager am = getAssets();
            String want = readAsset(am, ASSETS + "/payload.id").trim();
            String[] have = am.list(ASSETS);
            String abi = null;
            for (String a : Build.SUPPORTED_ABIS) {
                if (have != null && Arrays.asList(have).contains(a + ".zip")) {
                    abi = a;
                    break;
                }
            }
            if (abi == null) return null;
            File idFile = new File(root, "payload.id");
            String id = want + " " + abi;
            if (idFile.isFile() && id.equals(readFile(idFile).trim())) return abi;
            long t0 = SystemClock.elapsedRealtime();
            File fresh = new File(getFilesDir(), ROOT + ".new");
            if (fresh.exists()) deleteTree(fresh);
            long[] n = {0, 0};
            unzip(am.open(ASSETS + "/common.zip"), fresh, n);
            unzip(am.open(ASSETS + "/" + abi + ".zip"), fresh, n);
            try (OutputStream o = new FileOutputStream(new File(fresh, "payload.id"))) {
                o.write((id + "\n").getBytes(StandardCharsets.UTF_8));
            }
            if (root.exists()) deleteTree(root);
            if (!fresh.renameTo(root)) throw new IOException("cannot rename " + fresh + " to " + root);
            String msg = "unpacked the payload " + id + ": " + n[0] + " files, " + n[1] + " bytes in "
                         + (SystemClock.elapsedRealtime() - t0) + " ms";
            Log.i(TAG, msg);
            log.write(msg + "\n");
            return abi;
        }

        private static void unzip(InputStream in, File dest, long[] n) throws IOException {
            byte[] buf = new byte[1 << 16];
            String top = dest.getCanonicalPath() + File.separator;
            try (ZipInputStream z = new ZipInputStream(new BufferedInputStream(in, 1 << 16))) {
                for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                    File out = new File(dest, e.getName());
                    if (!out.getCanonicalPath().startsWith(top)) throw new IOException("bad entry " + e.getName());
                    if (e.isDirectory()) {
                        out.mkdirs();
                        continue;
                    }
                    File parent = out.getParentFile();
                    if (parent != null && !parent.isDirectory() && !parent.mkdirs()) {
                        throw new IOException("cannot make " + parent);
                    }
                    try (OutputStream o = new FileOutputStream(out)) {
                        for (int r; (r = z.read(buf)) > 0; ) {
                            o.write(buf, 0, r);
                            n[1] += r;
                        }
                    }
                    n[0]++;
                }
            }
        }

        private static String readAsset(AssetManager am, String name) throws IOException {
            try (InputStream in = am.open(name)) {
                return new String(readAll(in), StandardCharsets.UTF_8);
            }
        }

        private static String readFile(File f) throws IOException {
            try (InputStream in = new java.io.FileInputStream(f)) {
                return new String(readAll(in), StandardCharsets.UTF_8);
            }
        }

        private static byte[] readAll(InputStream in) throws IOException {
            ByteArrayOutputStream b = new ByteArrayOutputStream();
            byte[] buf = new byte[8192];
            for (int r; (r = in.read(buf)) > 0; ) b.write(buf, 0, r);
            return b.toByteArray();
        }

        static void deleteTree(File f) throws IOException {
            File[] kids = f.isDirectory() ? f.listFiles() : null;
            if (kids != null) for (File k : kids) deleteTree(k);
            if (f.exists() && !f.delete()) throw new IOException("cannot delete " + f);
        }

        /** <home>/python.log, appended, and logcat. */
        static final class PyLog {
            private OutputStream mOut;

            PyLog(Host host) {
                File home = host.getExternalFilesDir(null);
                if (home == null) return;
                try {
                    mOut = new FileOutputStream(new File(home, "python.log"), true);
                } catch (IOException e) {
                    android.util.Log.w(TAG, "python.log cannot be opened", e);
                }
            }

            synchronized void write(String s) {
                android.util.Log.i(TAG, s.endsWith("\n") ? s.substring(0, s.length() - 1) : s);
                raw(s.getBytes(StandardCharsets.UTF_8));
            }

            synchronized void raw(byte[] b) {
                if (mOut == null) return;
                try {
                    mOut.write(b);
                } catch (IOException e) {
                    android.util.Log.w(TAG, "python.log", e);
                    mOut = null;
                }
            }

            synchronized void close() {
                if (mOut == null) return;
                try {
                    mOut.close();
                } catch (IOException e) {
                    android.util.Log.w(TAG, "python.log", e);
                }
                mOut = null;
            }
        }

        /** The command's two streams: whole lines to logcat and python.log, stdout's to the client too. */
        static final class Lines implements Sink {
            private final PyLog mLog;
            private final Messenger mReply;
            private final ByteArrayOutputStream[] mPart = {null, new ByteArrayOutputStream(), new ByteArrayOutputStream()};

            Lines(PyLog log, Messenger reply) {
                mLog = log;
                mReply = reply;
            }

            @Override public synchronized void output(int stream, byte[] data) {
                int s = stream == 1 ? 1 : 2;
                mLog.raw(data);
                ByteArrayOutputStream part = mPart[s];
                for (byte c : data) {
                    if (c == '\n') {
                        line(s, new String(part.toByteArray(), StandardCharsets.UTF_8));
                        part.reset();
                    } else {
                        part.write(c);
                    }
                }
            }

            synchronized void flush() {
                for (int s = 1; s <= 2; s++) {
                    if (mPart[s].size() > 0) {
                        mLog.raw(new byte[] {'\n'});
                        line(s, new String(mPart[s].toByteArray(), StandardCharsets.UTF_8));
                        mPart[s].reset();
                    }
                }
            }

            private void line(int s, String text) {
                if (text.endsWith("\r")) text = text.substring(0, text.length() - 1);
                android.util.Log.println(s == 1 ? android.util.Log.INFO : android.util.Log.WARN,
                                         s == 1 ? "bof3x.python.out" : "bof3x.python.err", text);
                if (s == 1 && mReply != null) {
                    Message m = Message.obtain(null, MSG_LINE);
                    Bundle b = new Bundle();
                    b.putString("line", text);
                    m.setData(b);
                    send(mReply, m);
                }
            }
        }
    }
}
