// The test app of org.bof3x.app.Bof3xDisc (android/discprobe/build.sh builds
// it with that class compiled in from android/app/src/main/java; run_tests.sh
// drives it). No screen of its own: each start does one step, named by the
// extra "op", and writes its lines to logcat under the tag DPROBE, each line
// beginning with the extra "label", the last one "<label> DONE".
//
//   op=pick   Bof3xDisc.pickIntent() through the system's picker, then the road
//   op=uri    the road on the URIs this start was given with a read grant
//             (the intent's data and ClipData: the provider app's Tool)
//   op=clean  Bof3xDisc.cleanAtStart on the home
//
// The road: Bof3xDisc.picked (or describe), plan, checkSpace with the extra
// "need" (bytes, the setup's need), copy, then the copied files listed with
// their sizes and SHA-256, then Bof3xDisc.delete unless the extra "keep" is
// true. Extras for the copy: "cancelAt" (bytes: the cancel flag is set when
// the copy has done that many), "slowMs" (a sleep after each MiB, so that a
// test can end the process in the middle). Every start first logs whether the
// home holds the scratch folder.
//
// Its id is org.bof3x.tmp.discprobe, under the probes' temporary ids; its home
// is its own external files folder, as the game's is.
package org.bof3x.discprobe;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;

import org.bof3x.app.Bof3xDisc;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.atomic.AtomicBoolean;

public class Probe extends Activity {
    static final String TAG = "DPROBE";
    private String label = "x";
    private Bundle opts = new Bundle();
    private File home;

    private void L(String s) {
        Log.i(TAG, label + " " + s);
    }

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        Intent it = getIntent();
        if (it.getExtras() != null) opts = it.getExtras();
        label = opts.getString("label", "x");
        home = getExternalFilesDir(null);
        File s = Bof3xDisc.scratch(home);
        L("start home=" + home + " scratch=" + s.exists() + listing(s));
        String op = opts.getString("op", "");
        if (op.equals("pick")) {
            startActivityForResult(Bof3xDisc.pickIntent(), Bof3xDisc.PICK_REQUEST);
        } else if (op.equals("uri")) {
            final Intent data = it;
            new Thread(() -> {
                road(Bof3xDisc.picked(getContentResolver(), RESULT_OK, data));
            }).start();
        } else if (op.equals("clean")) {
            new Thread(() -> {
                try {
                    L("clean deleted=" + Bof3xDisc.cleanAtStart(home) + " scratch=" + s.exists());
                } catch (Bof3xDisc.Stop e) {
                    L("STOP why=" + e.why + " " + e.getMessage());
                }
                L("DONE");
            }).start();
        } else {
            L("no op " + op);
            L("DONE");
        }
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        L("result req=" + req + " code=" + res + " data=" + (data == null ? null : data.getData())
                + " clip=" + (data == null || data.getClipData() == null ? 0 : data.getClipData().getItemCount()));
        new Thread(() -> road(Bof3xDisc.picked(getContentResolver(), res, data))).start();
    }

    private void road(List<Bof3xDisc.Picked> picks) {
        long t0 = System.nanoTime();
        File s = Bof3xDisc.scratch(home);
        try {
            L("picked " + picks.size());
            for (Bof3xDisc.Picked p : picks) L("picked name=" + p.name + " size=" + p.size + " uri=" + p.uri);
            Bof3xDisc.Plan plan = Bof3xDisc.plan(getContentResolver(), picks);
            StringBuilder b = new StringBuilder();
            for (Bof3xDisc.Entry e : plan.copy) b.append(" ").append(e.target()).append("/").append(e.kind());
            L("plan copy=[" + b.toString().trim() + "] skipped=" + plan.skipped.size() + " bytes=" + plan.bytes
                    + " sizeUnknown=" + plan.sizeUnknown + " source=" + plan.source().target());
            long need = opts.getLong("need", 0);
            long free = Bof3xDisc.checkSpace(home, plan, need);
            L("space ok need=" + need + " usable=" + free);
            final long cancelAt = opts.getLong("cancelAt", -1);
            final int slowMs = opts.getInt("slowMs", 0);
            final AtomicBoolean cancel = new AtomicBoolean();
            final long[] shown = {0, 0};
            Bof3xDisc.Copied c = Bof3xDisc.copy(getContentResolver(), home, plan, need, cancel, (done, total, file) -> {
                if (done - shown[0] >= (64L << 20)) {
                    shown[0] = done;
                    L("progress done=" + done + " total=" + total + " file=" + file + " parts=" + parts(s));
                }
                if (cancelAt >= 0 && done >= cancelAt && !cancel.get()) {
                    L("cancel set at done=" + done);
                    cancel.set(true);
                }
                if (slowMs > 0 && done - shown[1] >= (1L << 20)) {
                    shown[1] = done;
                    try {
                        Thread.sleep(slowMs);
                    } catch (InterruptedException e) {
                        Thread.currentThread().interrupt();
                    }
                }
            });
            L("copied source=" + c.source + " kind=" + c.kind + " bytes=" + c.bytes + " ms="
                    + (System.nanoTime() - t0) / 1_000_000L);
            for (File f : files(s)) {
                L("file " + s.toPath().relativize(f.toPath()) + " size=" + f.length()
                        + (opts.getBoolean("sha", true) ? " sha256=" + sha(f) : ""));
            }
            if (!opts.getBoolean("keep", false)) {
                Bof3xDisc.delete(home);
                L("deleted scratch=" + s.exists());
            }
        } catch (Bof3xDisc.Stop e) {
            L("STOP why=" + e.why + " file=" + e.file + " need=" + e.need + " free=" + e.free + " msg=" + e.getMessage());
            L("after the stop scratch=" + s.exists() + listing(s));
        } catch (Throwable t) {
            L("FAIL " + Log.getStackTraceString(t).replace('\n', '|'));
        }
        L("DONE");
    }

    static List<File> files(File d) {
        List<File> out = new ArrayList<>();
        File[] l = d.listFiles();
        if (l == null) return out;
        for (File f : l) {
            if (f.isDirectory()) out.addAll(files(f));
            else out.add(f);
        }
        Collections.sort(out);
        return out;
    }

    static String listing(File d) {
        if (!d.exists()) return "";
        StringBuilder b = new StringBuilder(" [");
        for (File f : files(d)) b.append(" ").append(f.getName()).append("=").append(f.length());
        return b.append(" ]").toString();
    }

    static int parts(File d) {
        int n = 0;
        for (File f : files(d)) if (f.getName().endsWith(Bof3xDisc.PART)) ++n;
        return n;
    }

    static String sha(File f) throws IOException {
        try (InputStream in = new FileInputStream(f)) {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] b = new byte[1 << 20];
            int n;
            while ((n = in.read(b)) > 0) md.update(b, 0, n);
            StringBuilder s = new StringBuilder();
            for (byte x : md.digest()) s.append(String.format("%02x", x));
            return s.toString();
        } catch (java.security.NoSuchAlgorithmException e) {
            throw new IOException(e);
        }
    }
}
