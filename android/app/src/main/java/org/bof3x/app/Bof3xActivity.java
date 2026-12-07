// The game's activity (docs/android-round.md section 8.4, the harness's road
// H2; unit N1-so): SDL's own activity, with one change. SDL hands what
// getArguments() returns to SDL_main as argv[1].. after "app_process"
// (SDL_android.c nativeRunMain), and SDL's own returns nothing. Here, when the
// intent that started the activity carries the extra bof3x.run, SDL_main gets
// "--run <name>": the start (src/hook/android_start.cpp) then reads the run
// file <home>/runs/<name>.env and writes <home>/runs/<name>.exit at the end.
// A player's start from the icon has no extra and no arguments.
//
// The harness starts a run with
//   adb shell am start -S -W -n <application id>/org.bof3x.app.Bof3xActivity --es bof3x.run <name>
// -S stops a running copy first: the activity is singleInstance, so without
// it a second start goes to the running game and its extra is not read.
package org.bof3x.app;

import android.content.Intent;

import org.libsdl.app.SDLActivity;

public class Bof3xActivity extends SDLActivity {
    /** The intent's extra that names a run (a string). */
    public static final String RUN_EXTRA = "bof3x.run";

    @Override
    protected String[] getArguments() {
        Intent intent = getIntent();
        String run = intent == null ? null : intent.getStringExtra(RUN_EXTRA);
        if (run == null) {
            return new String[0];
        }
        // The name is checked by the start, which refuses a bad one by name.
        return new String[] {"--run", run};
    }
}
