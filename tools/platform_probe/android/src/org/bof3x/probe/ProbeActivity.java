// The low-memory probe's one screen (docs/IDEAS.md I75). It loads
// tools/platform_probe/lowmem_probe.cpp and window_probe.cpp (the based
// image's 4 GB window, docs/based-image-code-words.md) as shared libraries
// inside this app's process and runs each twice: once before the window
// exists and once three seconds after, when the system's drawing code has
// taken what it takes. The answers go to the log under the tag BOF3XPROBE
// (the window probe's lines prefixed "window-") and onto the screen.
package org.bof3x.probe;

import android.app.Activity;
import android.os.Bundle;
import android.util.Log;
import android.widget.ScrollView;
import android.widget.TextView;

public class ProbeActivity extends Activity {
    private static final String TAG = "BOF3XPROBE";

    static {
        System.loadLibrary("lowmem_probe");
        System.loadLibrary("window_probe");
    }

    private native String run();
    private native String runWindow();

    private static void say(String when, String text) {
        for (String line : text.split("\n")) {
            Log.i(TAG, when + "| " + line);
        }
    }

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        final String early = run();
        say("early", early);
        final String windowEarly = runWindow();
        say("window-early", windowEarly);
        final TextView view = new TextView(this);
        view.setTextSize(9);
        view.setText(early + "\n" + windowEarly);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(view);
        setContentView(scroll);
        view.postDelayed(new Runnable() {
            @Override
            public void run() {
                String late = ProbeActivity.this.run();
                say("late", late);
                String windowLate = ProbeActivity.this.runWindow();
                say("window-late", windowLate);
                view.setText(late + "\n" + windowLate);
                Log.i(TAG, "PROBE-DONE");
            }
        }, 3000);
    }
}
