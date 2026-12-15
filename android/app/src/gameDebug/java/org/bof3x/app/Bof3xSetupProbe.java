// The setup's test entry, the game's debug build alone (src/gameDebug;
// docs/android-install-round.md, I1-i): importer.py commands through
// Bof3xSetup, started by adb, logged under the tag bof3x.setupprobe.
//
//   adb shell am start -n <id>/org.bof3x.app.Bof3xSetupProbe \
//       --es cmds 'check;;sources|--home|@HOME@|add|@HOME@/disc.bin' \
//       [--ez session false] [--ei hold 30] [--ei cancelAfter 5000]
//
// cmds: commands split by ";;", arguments by "|"; @HOME@ is the app's
// external files folder. session (default true): all commands in one
// Session (one interpreter); false: Bof3xSetup.run() for each (a process
// each). hold: seconds the Session stays open after the last command (a
// memory sample of the setup process). cancelAfter: Bof3xSetup.cancel() that
// many ms into the first command. Each line: "LINE text", then "RC code ms",
// and "PROBE-END" after the last.
package org.bof3x.app;

import android.app.Activity;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.Log;

import java.io.File;

public class Bof3xSetupProbe extends Activity {
    static final String TAG = "bof3x.setupprobe";

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        if (b != null) {
            // Made again by the system (its thread of the first is still running): nothing new to run.
            Log.i(TAG, "the activity was made again; its commands are already running");
            return;
        }
        String cmds = getIntent().getStringExtra("cmds");
        boolean session = getIntent().getBooleanExtra("session", true);
        int hold = getIntent().getIntExtra("hold", 0);
        int cancelAfter = getIntent().getIntExtra("cancelAfter", 0);
        File home = getExternalFilesDir(null);
        if (cmds == null || home == null) {
            Log.e(TAG, "no cmds extra, or no home");
            finish();
            return;
        }
        new Thread(() -> {
            try {
                String[] list = cmds.split(";;");
                Bof3xSetup.Session s = session ? Bof3xSetup.open(this) : null;
                for (int i = 0; i < list.length; i++) {
                    String[] argv = list[i].replace("@HOME@", home.getAbsolutePath()).split("\\|");
                    if (i == 0 && cancelAfter > 0) {
                        new Thread(() -> {
                            SystemClock.sleep(cancelAfter);
                            Log.i(TAG, "CANCEL");
                            Bof3xSetup.cancel();
                        }).start();
                    }
                    long t0 = SystemClock.elapsedRealtime();
                    Bof3xSetup.Listener l = line -> Log.i(TAG, "LINE " + line);
                    int rc = s != null ? s.run(argv, l) : Bof3xSetup.run(this, argv, l);
                    Log.i(TAG, "RC " + rc + " " + (SystemClock.elapsedRealtime() - t0) + " " + String.join(" ", argv));
                }
                if (s != null) {
                    if (hold > 0) {
                        Log.i(TAG, "HOLD " + hold);
                        SystemClock.sleep(hold * 1000L);
                    }
                    s.close();
                }
            } catch (InterruptedException e) {
                Log.e(TAG, "interrupted", e);
            }
            Log.i(TAG, "PROBE-END");
            runOnUiThread(this::finish);
        }, "bof3x-setupprobe").start();
    }
}
