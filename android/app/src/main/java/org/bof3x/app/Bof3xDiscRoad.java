// The import screen's second road: the install made on the device from a
// PlayStation disc file (docs/android-install-round.md, wave I1, unit I1-u;
// seams 5, 6, 7, 10 and 11). The screen is Bof3xImport's; this class is the
// work behind it, on a worker thread, and it writes the sentences the player
// reads (res/values/strings.xml).
//
// The road, each step whole or stopped with one sentence:
//   1. The pick's plan (Bof3xDisc.plan: the names and the .cue's text; its
//      refusals by id).
//   2. The free space (seam 5): the picked files' sizes, plus the install
//      (INSTALL), plus, for a .zip, its contents again (the importer unpacks
//      it under cache/tmp; zipContents), plus the interpreter's first unpack
//      when it is not done yet (PYTHON_FIRST), plus Bof3xImport.SPACE_MARGIN.
//   3. The mark (MARK): what the home held before, so that a stop or a cut
//      can put the home back as it was. The home's sources.toml is moved into
//      the mark, so the setup's source list is the picked disc alone.
//   4. The copy into <home>/.bof3x-disc (Bof3xDisc.copy), with its progress.
//   5. In one Bof3xSetup session (the setup process):
//        sources --home HOME add COPY --json   the importer's answer, one JSON
//          object (docs/install-sources.md 4): a PlayStation disc that is ok
//          goes on; anything else is refused with one sentence (seam 10)
//        setup --home HOME --json-progress     its progress lines drawn as a
//          bar that never goes down
//   6. The install checked by the start's own rule (Bof3xImport.noInstall);
//      the copy deleted (call 4); the mark deleted. The source row stays
//      (seam 11, below).
// Every stop after step 3 (a refusal, Cancel, a failure, the setup process
// ended) puts the home back (restore) before the sentence shows.
//
// A cut (the process ended: the player, the system, a crash, a restart of the
// device): the next start finds the mark. With an install in the home (the
// setup had made it; the cut came before step 6's end) it ends step 6 and the
// game starts. Without one it puts the home back and the screen says in one
// sentence that the install did not finish (recover).
//
// What the setup itself cleans at its start (tools/player_sources.py
// run_setup): game.new and cache.new; and at its end cache/tmp and the .old
// folders of its swap. The setup process empties <home>/.bof3x-tmp when it
// starts (Bof3xSetup). restore() deletes what the cut left all the same
// (after it has ended any setup process), because the screen's free-space
// check comes before any setup runs and would count a leftover game.new or
// cache.new as used space, and so that the home is as it was.
//
// The source row (seam 11, call 4): it stays in sources.toml after the copy
// is deleted, and names a file that is gone. Read at this commit: the game's
// start does not read the source list but for a PC folder played in place
// (common/home.cpp HomeInPlaceFolder, which skips any other row), so a normal
// start is not slower and shows no error; `importer.py stale` reads the
// cache's build records and not the list; `sources list --json` says the
// row's file is gone (ok false); a later `setup` stops with "A listed source
// is no longer there" before it changes anything. Kept, because the row is
// the one record of which disc made the install (its build id, label and so
// its language), which the app needs to ask for the right disc again when a
// release needs a rebuild; that request is not built in this wave. A new
// pick on this road starts from no source list (step 3), so a kept row never
// refuses the same disc picked again.
package org.bof3x.app;

import android.app.ActivityManager;
import android.content.ContentResolver;
import android.content.Context;
import android.os.ParcelFileDescriptor;
import android.os.Process;
import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;
import android.text.format.Formatter;
import android.util.Log;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.FileDescriptor;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.atomic.AtomicBoolean;

import org.bof3x.tmp.R;

final class Bof3xDiscRoad {
    static final String TAG = "bof3x-discroad";

    /**
     * The install's room: 1,000 MiB (1,048,576,000 bytes). Measured: a first
     * setup of the US disc peaks at the final install, 890,504,829 bytes
     * (docs/android-install-round.md 8.1; the other four discs are smaller,
     * 888.7 MB for Europe); this is that and 18 % more.
     */
    static final long INSTALL = 1000L << 20;
    /** The interpreter's first unpack and its bytecode (I1-i: 46,012 KiB in files/bof3x-python), when not done yet. */
    static final long PYTHON_FIRST = 48L << 20;
    /** A .zip whose list of contents cannot be read (a provider that streams): the largest disc, the US .bin (480,334,848 bytes), rounded up. */
    static final long LARGEST_DISC = 512L << 20;
    /** The mark in the home while the road works; MARK_NEW while it is made. */
    static final String MARK = ".bof3x-setup";
    static final String MARK_NEW = ".bof3x-setup.new";
    /** In the mark: the home's names before the work, one a line (and cache/NAME for the cache's). */
    static final String BEFORE = "before";
    /** The home's files the road never deletes: the logs of the setup and of the interpreter. */
    static final Set<String> KEEP = new HashSet<>(Arrays.asList("python.log", "setup.log", MARK, MARK_NEW));
    static final String SOURCES = "sources.toml";
    /** The setup process's TMPDIR in the home (Bof3xSetup.Host.start). */
    static final String TMP = ".bof3x-tmp";

    /** What the screen shows. Called on the worker thread; the screen posts to its own. */
    interface Screen {
        void phase(Phase phase, String sentence);
        /** The copy: bytes done and the total (-1 when not known). */
        void copied(long done, long total);
        /** The setup: its progress per thousand, never less than the last. */
        void setupProgress(int perThousand, int step, int steps);
        /** The install is in place; the sentence says so. */
        void finished(String sentence);
        /** Stopped (refused, cancelled, failed), the home as it was; the sentence says why and what to do. */
        void stopped(String sentence);
    }

    enum Phase { EXAMINE, COPY, IDENTIFY, SETUP, CLEAN, RECOVER }

    private final Context context;
    private final File home;
    private final Screen screen;
    private final AtomicBoolean cancel = new AtomicBoolean();
    private volatile boolean inSetupProcess;
    private int lastProgress;

    Bof3xDiscRoad(Context context, File home, Screen screen) {
        this.context = context;
        this.home = home;
        this.screen = screen;
    }

    private String s(int id, Object... args) {
        return context.getString(id, args);
    }

    private String size(long bytes) {
        return Formatter.formatShortFileSize(context, bytes);
    }

    /** Cancel: the copy stops at its next read, the importer's command at its next instruction. Any thread. */
    void cancel() {
        Log.i(TAG, "cancel");
        cancel.set(true);
        if (inSetupProcess) Bof3xSetup.cancel();
    }

    // --- The road ----------------------------------------------------------------

    /** Steps 1 to 6 for the picker's answer. Worker thread; every end calls finished or stopped. */
    void run(int resultCode, android.content.Intent data) {
        ContentResolver cr = context.getContentResolver();
        List<Bof3xDisc.Picked> picks = Bof3xDisc.picked(cr, resultCode, data);
        Log.i(TAG, "picked " + picks);
        if (picks.isEmpty()) {
            screen.stopped(null);
            return;
        }
        screen.phase(Phase.EXAMINE, s(R.string.disc_examining, shown(picks)));
        Bof3xDisc.Plan plan;
        long setupNeed;
        try {
            plan = Bof3xDisc.plan(cr, picks);
            long zip = plan.source().kind() == Bof3xDisc.Kind.ZIP ? zipContents(cr, plan.source().picked) : 0;
            boolean python = new File(context.getFilesDir(), "bof3x-python/payload.id").isFile();
            setupNeed = INSTALL + zip + (python ? 0 : PYTHON_FIRST) + Bof3xImport.SPACE_MARGIN;
            Log.i(TAG, "the setup's need: install " + INSTALL + ", the zip's contents " + zip + ", the interpreter's unpack "
                    + (python ? 0 : PYTHON_FIRST) + ", margin " + Bof3xImport.SPACE_MARGIN);
            Bof3xDisc.checkSpace(home, plan, setupNeed);
        } catch (Bof3xDisc.Stop e) {
            Log.i(TAG, "refused before the copy: " + e.getMessage());
            screen.stopped(sentence(e));
            return;
        }

        long t0 = System.nanoTime();
        try {
            mark();
        } catch (IOException e) {
            Log.e(TAG, "the mark cannot be made", e);
            String why = s(R.string.disc_write_failed, home.getPath(), e.toString());
            screen.stopped(restoreAfter(why));
            return;
        }
        Bof3xWork.begin(context, s(R.string.work_copying));
        String failed = null;
        boolean done = false;
        Bof3xSetup.Session session = null;
        try {
            // 4. The copy.
            screen.phase(Phase.COPY, s(R.string.disc_copying, plan.source().picked.name == null ? "" : plan.source().picked.name));
            final long[] shownAt = {0};
            Bof3xDisc.Copied copied = Bof3xDisc.copy(cr, home, plan, setupNeed, cancel, (d, total, file) -> {
                long now = System.nanoTime();
                if (now - shownAt[0] < 200_000_000L && d != total) return;
                shownAt[0] = now;
                screen.copied(d, total);
                Bof3xWork.update(context, s(R.string.work_copying), total > 0 ? (int) (d * 1000 / total) : -2);
            });
            Log.i(TAG, "copied " + copied.bytes + " bytes in " + ms(t0) + " ms: " + copied.source + " (" + copied.kind + ")");
            if (cancel.get()) throw new Cancelled();

            // 5. The importer's answer, then the setup, in one session.
            screen.phase(Phase.IDENTIFY, s(R.string.disc_identifying));
            Bof3xWork.update(context, s(R.string.work_identifying), -2);
            session = Bof3xSetup.open(context);
            inSetupProcess = true;
            if (cancel.get()) throw new Cancelled();
            final JSONObject[] answer = {null};
            long t1 = System.nanoTime();
            int rc = session.run(new String[] {"sources", "--home", home.getAbsolutePath(), "add",
                    copied.source.getAbsolutePath(), "--json"}, line -> {
                        String l = line.trim();
                        if (!l.startsWith("{")) return;
                        try {
                            answer[0] = new JSONObject(l);
                        } catch (JSONException e) {
                            Log.w(TAG, "not a JSON line from sources add: " + l);
                        }
                    });
            Log.i(TAG, "sources add: exit " + rc + " after " + ms(t1) + " ms: " + answer[0]);
            if (cancel.get()) throw new Cancelled();
            String refused = judge(rc, answer[0], copied.source.getName());
            if (refused != null) {
                failed = refused;
                return;
            }

            screen.phase(Phase.SETUP, s(R.string.disc_setup));
            Bof3xWork.update(context, s(R.string.work_setup), 0);
            lastProgress = 0;
            final String[] error = {null};
            final boolean[] doneLine = {false};
            long t2 = System.nanoTime();
            rc = session.run(new String[] {"setup", "--home", home.getAbsolutePath(), "--json-progress", "--permille"},
                    line -> onSetupLine(line, error, doneLine));
            Log.i(TAG, "setup: exit " + rc + " after " + ms(t2) + " ms, done line " + doneLine[0] + ", error " + error[0]);
            if (cancel.get() && rc != 0) throw new Cancelled();
            if (rc != 0) {
                failed = setupFailed(rc, error[0]);
                return;
            }
            String why = Bof3xImport.noInstall(home);
            if (why != null) {
                Log.e(TAG, "setup ended with 0 and the home holds no install: " + why);
                failed = s(R.string.disc_setup_failed, "the setup gave no install (" + why + ")", log());
                return;
            }

            // 6. The copy deleted, the mark deleted.
            screen.phase(Phase.CLEAN, s(R.string.disc_cleaning));
            session.close();
            session = null;
            inSetupProcess = false;
            finish();
            done = true;
            Log.i(TAG, "the install is in the home " + home + ", " + ms(t0) + " ms from the copy's start");
            screen.finished(kept(plan));
        } catch (Cancelled e) {
            failed = s(R.string.disc_cancelled);
        } catch (Bof3xDisc.Stop e) {
            Log.i(TAG, "stopped: " + e.getMessage());
            failed = e.why == Bof3xDisc.Why.CANCELLED ? s(R.string.disc_cancelled) : sentence(e);
        } catch (InterruptedException e) {
            Log.e(TAG, "interrupted", e);
            failed = s(R.string.disc_setup_failed, e.toString(), log());
        } catch (IOException | RuntimeException e) {
            Log.e(TAG, "the road failed", e);
            failed = s(R.string.disc_setup_failed, e.toString(), log());
        } finally {
            inSetupProcess = false;
            if (session != null) session.close();
            if (!done) {
                String sentence = restoreAfter(failed == null ? s(R.string.disc_setup_failed, "?", log()) : failed);
                Bof3xWork.end(context);
                screen.stopped(sentence);
            } else {
                Bof3xWork.end(context);
            }
        }
    }

    private static final class Cancelled extends Exception {
        private static final long serialVersionUID = 1L;
    }

    private static long ms(long t0) {
        return (System.nanoTime() - t0) / 1_000_000L;
    }

    private String log() {
        return new File(home, "setup.log").getPath();
    }

    /** The finished sentence: it names every file of the disc that the player picked (a .cue and its tracks too). */
    private String kept(Bof3xDisc.Plan plan) {
        List<Bof3xDisc.Picked> files = new ArrayList<>();
        for (Bof3xDisc.Entry e : plan.copy) files.add(e.picked);
        files.addAll(plan.skipped);
        if (files.size() == 1) return s(R.string.disc_done, shown(files));
        return s(R.string.disc_done_files, shown(files));
    }

    private static String shown(List<Bof3xDisc.Picked> picks) {
        List<String> names = new ArrayList<>();
        for (Bof3xDisc.Picked p : picks) names.add(p.name == null ? "?" : p.name);
        return String.join(", ", names);
    }

    /**
     * One progress line of `setup --json-progress`: "progress N M text"
     * (docs/install-sources.md 4; any number of them, any field after M
     * read as text), "done ...", or "error SENTENCE". The bar is (N - 1) / M,
     * as N counts the step that starts, and it never goes down.
     */
    private void onSetupLine(String line, String[] error, boolean[] doneLine) {
        if (line.startsWith("error ")) {
            error[0] = line.substring(6).trim();
            return;
        }
        if (line.startsWith("done")) {
            doneLine[0] = true;
            lastProgress = 1000;
            screen.setupProgress(1000, -1, -1);
            Bof3xWork.update(context, s(R.string.work_setup), 1000);
            return;
        }
        if (cancel.get()) Bof3xSetup.cancel();    // a cancel that came before the command ran
        if (!line.startsWith("progress ")) return;
        String[] f = line.split("\\s+", 4);
        if (f.length < 3) return;
        int n, m;
        try {
            n = Integer.parseInt(f[1]);
            m = Integer.parseInt(f[2]);
        } catch (NumberFormatException e) {
            return;
        }
        if (m <= 0) return;
        int p = (int) Math.max(0, Math.min(1000, (long) Math.max(n - 1, 0) * 1000 / m));
        // With --permille (unit I1-m) the third number is the whole setup's
        // part done, of 1000: the bar is drawn from it. A line with no such
        // number is drawn from the step numbers.
        if (f.length > 3) {
            String[] g = f[3].split("\\s+", 2);
            if (g[0].matches("\\d{1,4}")) p = Math.min(1000, Integer.parseInt(g[0]));
        }
        if (p > lastProgress) lastProgress = p;
        screen.setupProgress(lastProgress, Math.min(Math.max(n, 1), m), m);
        Bof3xWork.update(context, s(R.string.work_setup_step, Math.min(Math.max(n, 1), m), m), lastProgress);
    }

    // --- What the importer says (seam 10) ----------------------------------------

    /**
     * Null when the importer took the copy as a PlayStation disc of the game
     * (`sources add --json`: ok true, kind "psx"); else the sentence. The
     * machine-readable fields decide (ok, kind, build); the problem's text is
     * read only for "is not complete" (tools/psx_disc.py Incomplete, an image
     * cut short), which has no field of its own.
     */
    private String judge(int rc, JSONObject o, String file) {
        if (rc == Bof3xSetup.EXIT_ENDED || rc == Bof3xSetup.EXIT_NO_PROCESS) return s(R.string.disc_process_ended);
        if (rc == Bof3xSetup.EXIT_NO_START) return s(R.string.disc_no_start, rc, new File(home, "python.log").getPath());
        if (o == null) return s(R.string.disc_identify_failed, rc, new File(home, "python.log").getPath());
        boolean ok = o.optBoolean("ok", false);
        String kind = o.isNull("kind") ? null : o.optString("kind", null);
        String build = o.isNull("build") ? null : o.optString("build", null);
        String problem = o.isNull("problem") ? "" : o.optString("problem", "");
        Log.i(TAG, "the importer's answer: ok " + ok + ", kind " + kind + ", build " + build + ", problem " + problem);
        if ("psp".equals(kind)) return s(R.string.disc_psp);
        if (kind != null && kind.startsWith("pc-")) return s(R.string.disc_pc);
        if (ok && "psx".equals(kind)) {
            return rc == 0 ? null : s(R.string.disc_identify_failed, rc, new File(home, "python.log").getPath());
        }
        if (problem.contains("is not complete")) return s(R.string.disc_incomplete, file);
        if ("psx".equals(kind) && build != null) return s(R.string.disc_cooked);   // the catalogued disc as a 2,048-byte .iso
        if ("psx".equals(kind)) return s(R.string.disc_differs);
        if (ok) return s(R.string.disc_identify_failed, rc, new File(home, "python.log").getPath());
        return s(R.string.disc_not_game);
    }

    private String setupFailed(int rc, String error) {
        if (rc == Bof3xSetup.EXIT_ENDED || rc == Bof3xSetup.EXIT_NO_PROCESS) return s(R.string.disc_process_ended);
        if (rc == Bof3xSetup.EXIT_NO_START) return s(R.string.disc_no_start, rc, new File(home, "python.log").getPath());
        return s(R.string.disc_setup_failed, error != null ? error : "exit code " + rc, log());
    }

    /** The sentence for a refusal or a stop of Bof3xDisc. */
    private String sentence(Bof3xDisc.Stop e) {
        String f = e.file == null ? "" : e.file;
        switch (e.why) {
            case NOTHING_PICKED: return null;
            case SAME_NAME: return s(R.string.disc_same_name, f);
            case NO_NAME: return s(R.string.disc_no_name);
            case TWO_DISCS: return s(R.string.disc_two_discs);
            case EXTRA_FILE: return s(R.string.disc_extra_file, f);
            case CUE_NO_TRACK: return s(R.string.disc_cue_no_track, f);
            case CUE_PATH: return s(R.string.disc_cue_path, f);
            case CUE_ALONE: return s(R.string.disc_cue_alone, f);
            case EMPTY: return s(R.string.disc_empty, f);
            case NOT_A_DISC: return s(R.string.disc_not_a_disc, f);
            case NO_SPACE: return s(R.string.disc_space, size(e.need), size(e.free));
            case ACCESS_LOST: return s(R.string.disc_access_lost, f);
            case READ_FAILED: return s(R.string.disc_read_failed, f);
            case WRITE_FAILED: return s(R.string.disc_write_failed, f, e.getMessage());
            case DISK_FULL: return s(R.string.disc_full);
            case LENGTH_DIFFERS: return s(R.string.disc_length_differs, f);
            case CANCELLED: return s(R.string.disc_cancelled);
            case CLEAN_FAILED: return s(R.string.import_clean_failed, Bof3xDisc.scratch(home).getPath(), e.getMessage());
        }
        return e.getMessage();
    }

    // --- A .zip's contents (seam 5) ----------------------------------------------

    /**
     * The sum of a .zip's uncompressed sizes, from its central directory read
     * through the picked file's descriptor; LARGEST_DISC when the descriptor
     * does not seek (a provider that streams) or the directory cannot be read.
     * An upper bound of what the importer unpacks (the .cue and its data
     * track, or the one image: player_sources.py unpack_zip).
     */
    static long zipContents(ContentResolver cr, Bof3xDisc.Picked p) {
        try (ParcelFileDescriptor pfd = cr.openFileDescriptor(p.uri, "r")) {
            if (pfd == null) return LARGEST_DISC;
            FileDescriptor fd = pfd.getFileDescriptor();
            long size = Os.lseek(fd, 0, OsConstants.SEEK_END);
            if (size < 22) return LARGEST_DISC;
            // The end of central directory record: in the last 22 + 65,535 bytes.
            int tail = (int) Math.min(size, 22 + 65535);
            byte[] b = new byte[tail];
            preadFully(fd, b, size - tail);
            int at = -1;
            for (int i = tail - 22; i >= 0; --i) {
                if (b[i] == 'P' && b[i + 1] == 'K' && b[i + 2] == 5 && b[i + 3] == 6) {
                    at = i;
                    break;
                }
            }
            if (at < 0) return LARGEST_DISC;
            int entries = u16(b, at + 10);
            long dirSize = u32(b, at + 12), dirAt = u32(b, at + 16);
            if (entries == 0xffff || dirSize == 0xffffffffL || dirAt == 0xffffffffL || dirAt + dirSize > size
                    || dirSize > (64L << 20)) {
                return LARGEST_DISC;    // ZIP64 or a directory no disc's .zip has: the bound
            }
            byte[] dir = new byte[(int) dirSize];
            preadFully(fd, dir, dirAt);
            long sum = 0;
            int i = 0;
            for (int n = 0; n < entries; ++n) {
                if (i + 46 > dir.length || u32(dir, i) != 0x02014b50L) return LARGEST_DISC;
                long uncompressed = u32(dir, i + 24);
                if (uncompressed == 0xffffffffL) return LARGEST_DISC;
                sum += uncompressed;
                i += 46 + u16(dir, i + 28) + u16(dir, i + 30) + u16(dir, i + 32);
            }
            Log.i(TAG, "the .zip " + p.name + " holds " + entries + " entries, " + sum + " bytes unpacked");
            return sum;
        } catch (ErrnoException | IOException | RuntimeException e) {
            Log.i(TAG, "the .zip " + p.name + "'s list cannot be read (" + e + "): the largest disc is assumed");
            return LARGEST_DISC;
        }
    }

    private static void preadFully(FileDescriptor fd, byte[] b, long at) throws ErrnoException, IOException {
        int done = 0;
        while (done < b.length) {
            int r = Os.pread(fd, b, done, b.length - done, at + done);
            if (r <= 0) throw new IOException("short read at " + (at + done));
            done += r;
        }
    }

    private static int u16(byte[] b, int i) {
        return (b[i] & 0xff) | (b[i + 1] & 0xff) << 8;
    }

    private static long u32(byte[] b, int i) {
        return (u16(b, i) | (long) u16(b, i + 2) << 16) & 0xffffffffL;
    }

    // --- The mark, the restore, the end ------------------------------------------

    /** The home's names now, and the cache folder's as cache/NAME; the mark's own left out. */
    private List<String> names() {
        List<String> out = new ArrayList<>();
        String[] top = home.list();
        if (top != null) {
            for (String n : top) if (!n.equals(MARK) && !n.equals(MARK_NEW)) out.add(n);
        }
        String[] cache = new File(home, "cache").list();
        if (cache != null) for (String n : cache) out.add("cache/" + n);
        return out;
    }

    /** Step 3: the mark made whole (MARK_NEW, renamed), then the home's sources.toml moved into it. */
    private void mark() throws IOException {
        File fresh = new File(home, MARK_NEW), mark = new File(home, MARK);
        Bof3xImport.deleteTree(fresh.toPath());
        if (mark.exists()) throw new IOException(mark + " is there already");
        if (!fresh.mkdirs()) throw new IOException("cannot make " + fresh);
        List<String> before = names();
        try (FileOutputStream o = new FileOutputStream(new File(fresh, BEFORE))) {
            o.write((String.join("\n", before) + "\n").getBytes(StandardCharsets.UTF_8));
            o.getFD().sync();
        }
        Files.move(fresh.toPath(), mark.toPath(), StandardCopyOption.ATOMIC_MOVE);
        File sources = new File(home, SOURCES);
        if (sources.exists()) {
            Files.move(sources.toPath(), new File(mark, SOURCES).toPath(), StandardCopyOption.ATOMIC_MOVE);
        }
        Log.i(TAG, "the mark is made; the home held " + before);
    }

    /** Puts the home back, and returns the sentence, with the restore's own failure after it when it fails. */
    private String restoreAfter(String sentence) {
        try {
            restore(context, home);
            return sentence;
        } catch (IOException | Bof3xDisc.Stop e) {
            Log.e(TAG, "the home cannot be put back", e);
            return sentence + " " + s(R.string.import_clean_failed, home.getPath(), e.toString());
        }
    }

    /**
     * The home as the mark says it was: the setup process ended, the copy
     * deleted, an .old folder of the setup's swap put back where its folder
     * is missing, every entry the work made deleted (the logs kept), the
     * sources.toml of before put back, and the mark deleted. Worker thread.
     */
    static void restore(Context context, File home) throws IOException, Bof3xDisc.Stop {
        endSetupProcess(context);
        File mark = new File(home, MARK);
        Bof3xDisc.delete(home);
        Bof3xImport.deleteTree(new File(home, MARK_NEW).toPath());
        if (!mark.isDirectory()) return;
        Set<String> before = new HashSet<>();
        File list = new File(mark, BEFORE);
        if (list.isFile()) {
            for (String l : new String(Files.readAllBytes(list.toPath()), StandardCharsets.UTF_8).split("\n")) {
                if (!l.isEmpty()) before.add(l);
            }
        }
        for (String n : new String[] {"game", "cache"}) {
            File cur = new File(home, n), old = new File(home, n + ".old");
            if (!Files.exists(cur.toPath(), LinkOption.NOFOLLOW_LINKS) && old.exists() && before.contains(n)) {
                Files.move(old.toPath(), cur.toPath(), StandardCopyOption.ATOMIC_MOVE);
                Log.i(TAG, "put " + n + ".old back as " + n);
            }
        }
        List<String> gone = new ArrayList<>();
        String[] cache = new File(home, "cache").list();
        if (cache != null && before.contains("cache")) {
            for (String n : cache) {
                if (!before.contains("cache/" + n)) {
                    Bof3xImport.deleteTree(new File(home, "cache/" + n).toPath());
                    gone.add("cache/" + n);
                }
            }
        }
        String[] top = home.list();
        if (top != null) {
            for (String n : top) {
                if (before.contains(n) || KEEP.contains(n)) continue;
                Bof3xImport.deleteTree(new File(home, n).toPath());
                gone.add(n);
            }
        }
        // The setup process's TMPDIR (Bof3xSetup): emptied at that process's
        // start too, but a cut leaves the step records there until a next
        // setup, and no setup process runs now (endSetupProcess above).
        File[] tmp = new File(home, TMP).listFiles();
        if (tmp != null) {
            for (File t : tmp) {
                Bof3xImport.deleteTree(t.toPath());
                gone.add(TMP + "/" + t.getName());
            }
        }
        File saved = new File(mark, SOURCES);
        if (saved.exists()) {
            Files.move(saved.toPath(), new File(home, SOURCES).toPath(), StandardCopyOption.REPLACE_EXISTING,
                    StandardCopyOption.ATOMIC_MOVE);
            gone.add("(sources.toml put back)");
        }
        Bof3xImport.deleteTree(mark.toPath());
        Log.i(TAG, "the home is as it was: deleted " + gone);
    }

    /** Step 6: the copy and the mark deleted; the new sources.toml (the picked disc's row) kept. */
    private void finish() throws IOException, Bof3xDisc.Stop {
        Bof3xDisc.delete(home);
        Bof3xImport.deleteTree(new File(home, MARK).toPath());
    }

    /** A start finds the mark: true when there is one (a cut). */
    static boolean marked(File home) {
        return new File(home, MARK).exists() || new File(home, MARK_NEW).exists();
    }

    /**
     * The start after a cut. With an install in the home, step 6 is ended (the
     * copy and the mark deleted) and false is returned: the game starts. With
     * none, the home is put back and true is returned: the screen says that
     * the install did not finish. Worker thread.
     */
    static boolean recover(Context context, File home) throws IOException, Bof3xDisc.Stop {
        if (Bof3xImport.noInstall(home) == null) {
            Log.i(TAG, "a mark and an install: the setup had ended; the copy and the mark are deleted");
            endSetupProcess(context);
            Bof3xDisc.delete(home);
            Bof3xImport.deleteTree(new File(home, MARK).toPath());
            Bof3xImport.deleteTree(new File(home, MARK_NEW).toPath());
            return false;
        }
        Log.i(TAG, "a mark and no install: the last install did not finish; the home is put back");
        restore(context, home);
        return true;
    }

    /**
     * The setup process of an earlier start, if it still runs (its client
     * ended, and it ends about a second later; Bof3xSetup), is ended now, so
     * that no command writes in the home while it is put back.
     */
    static void endSetupProcess(Context context) {
        ActivityManager am = context.getSystemService(ActivityManager.class);
        List<ActivityManager.RunningAppProcessInfo> ps = am == null ? null : am.getRunningAppProcesses();
        if (ps == null) return;
        String want = context.getPackageName() + ":setup";
        for (ActivityManager.RunningAppProcessInfo p : ps) {
            if (want.equals(p.processName) && p.pid != Process.myPid()) {
                Log.i(TAG, "ending the setup process " + p.pid);
                Process.killProcess(p.pid);
                for (int i = 0; i < 50 && new File("/proc/" + p.pid).exists(); ++i) {
                    try {
                        Thread.sleep(20);
                    } catch (InterruptedException e) {
                        Thread.currentThread().interrupt();
                        return;
                    }
                }
            }
        }
    }

}
