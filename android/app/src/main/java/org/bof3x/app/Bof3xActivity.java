// The game's activity (docs/android-round.md section 8.4, the harness's road
// H2; unit N1-so): SDL's own activity, with three changes.
//
// 1. The run's name. SDL hands what getArguments() returns to SDL_main as
//    argv[1].. after "app_process" (SDL_android.c nativeRunMain), and SDL's own
//    returns nothing. Here, when the intent that started the activity carries
//    the extra bof3x.run, SDL_main gets "--run <name>": the start
//    (src/hook/android_start.cpp) then reads the run file
//    <home>/runs/<name>.env and writes <home>/runs/<name>.exit at the end. A
//    player's start from the icon has no extra and no arguments.
//
//    The harness starts a run with
//      adb shell am start -S -W -n <application id>/org.bof3x.app.Bof3xActivity --es bof3x.run <name>
//    -S stops a running copy first: the activity is singleInstance, so without
//    it a second start goes to the running game and its extra is not read.
//
// 2. The import (Bof3xImport; the owner's call of 2026-12-08). In the game's
//    flavour (the resource bof3x_import, android/app/build.gradle), a start
//    with no run whose home holds no install shows the import's screen in
//    place of SDL's surface, so SDL_main waits; after the copy SDL's layout is
//    put back and the game starts in the same launch. A start with a run
//    never shows it: a harness start with no install goes on to SDL_main,
//    which stops with the start's own sentence (AndroidNoInstall) and writes
//    the exit file, as before, so an unattended run never waits on a screen.
//    The probe flavours never show it.
//
// 3. The system bars are hidden over the game and the screen (immersive: a
//    swipe from the edge shows them for a moment). Set at the start, on each
//    resume and on each focus gain. SDL's own road for it is a fullscreen
//    window (SDL_SetWindowFullscreen sends COMMAND_CHANGE_WINDOW_STYLE); the
//    game's window is windowed by default (DIV-0032's Cfg_Fullscreen), and
//    SDL's onCreate asks for the windowed style, which shows the bars. On a
//    handheld the app is the whole screen whatever the game's window mode is,
//    so the style SDL asks for is replaced here by the hidden bars, in Java,
//    and no code of the game changes.
package org.bof3x.app;

import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.KeyEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import java.io.File;
import java.io.IOException;

import org.libsdl.app.SDLActivity;

import org.bof3x.tmp.R;

public class Bof3xActivity extends SDLActivity {
    /** The intent's extra that names a run (a string). */
    public static final String RUN_EXTRA = "bof3x.run";
    private static final String TAG = "bof3x";

    /** The import's screen while it is the content; null otherwise. UI thread. */
    private Bof3xImport mImport;

    private String runName() {
        Intent intent = getIntent();
        return intent == null ? null : intent.getStringExtra(RUN_EXTRA);
    }

    @Override
    protected String[] getArguments() {
        String run = runName();
        if (run == null) {
            return new String[0];
        }
        // The name is checked by the start, which refuses a bad one by name.
        return new String[] {"--run", run};
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mBrokenLibraries || mSingleton != this) {
            return;   // SDL's own error dialog is up
        }
        hideSystemBars();
        // No focus frame over the game. Once a key has come (a pad's button),
        // Android leaves touch mode and draws its default focus highlight on
        // the focused view, and SDL's surface holds the focus: a frame round
        // the whole screen over the game (seen on the emulator and the Switch
        // after the import was driven by keys; API 26+).
        mSurface.setDefaultFocusHighlightEnabled(false);
        if (!getResources().getBoolean(R.bool.bof3x_import) || runName() != null) {
            return;
        }
        File home = getExternalFilesDir(null);
        if (home == null) {
            // The start stops with its own sentence (common/home.cpp AndroidHome).
            Log.e(Bof3xImport.TAG, "the system gives no external files folder; SDL_main's start says why");
            return;
        }
        // The runs folder, as the start makes it on every start
        // (src/hook/android_start.cpp step 3): a harness starts the app once
        // with no run before it pushes its first run file, and a folder that
        // adb's shell makes here is the shell's, not the app's (the emulator's
        // FUSE). With no install that start stops at this screen, so the
        // folder is made here too.
        File runs = new File(home, "runs");
        if (!runs.isDirectory() && !runs.mkdirs()) {
            Log.e(Bof3xImport.TAG, "the runs folder " + runs + " cannot be made");
        }
        File partial = new File(home, Bof3xImport.PARTIAL);
        String why = Bof3xImport.noInstall(home);
        if (why == null) {
            if (partial.exists()) {
                // An import was cut after its last move: what is left is not used.
                new Thread(() -> {
                    try {
                        Bof3xImport.deleteTree(partial.toPath());
                        Log.i(Bof3xImport.TAG, "deleted the partial copy " + partial);
                    } catch (IOException e) {
                        Log.e(Bof3xImport.TAG, "the partial copy " + partial + " cannot be deleted", e);
                    }
                }, "bof3x-import-clean").start();
            }
            return;
        }
        Log.i(Bof3xImport.TAG, "no install in the home: " + why);
        mImport = new Bof3xImport(this, home);
        mImport.show(partial.exists());
    }

    /** The import is done: SDL's layout back, its surface made, and SDL_main starts. */
    void importFinished() {
        if (mImport == null) return;
        mImport = null;
        Log.i(Bof3xImport.TAG, "the game starts");
        setContentView(mLayout);
        mSurface.requestFocus();
        hideSystemBars();
    }

    /** Exit on the import's screen: the activity ends, and with it the process (onDestroy). */
    void importExit() {
        Log.i(Bof3xImport.TAG, "exit from the import's screen");
        finish();
    }

    @Override
    protected void onDestroy() {
        boolean importing = mImport != null;
        super.onDestroy();
        if (importing) {
            // SDL_main never ran. Without this the process would stay, and
            // SDL's next onCreate in it refuses to make the activity again
            // (SDLActivity: mActivityCreated, nativeAllowRecreateActivity).
            // A copy that runs ends with it; the next start deletes it.
            Log.i(Bof3xImport.TAG, "the activity ends on the import's screen: the process ends");
            System.exit(0);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == Bof3xImport.PICK_REQUEST && mImport != null) {
            mImport.picked(resultCode, data);
        }
    }

    @Override
    public void onBackPressed() {
        if (mImport != null) {
            mImport.back();
            return;
        }
        super.onBackPressed();
    }

    // A pad on the import's screen: A presses the button that has the focus
    // (the screen's main button when none has it) and B goes back, while the
    // d-pad moves the focus. Android's own fallback
    // keys do the same for many pads; this does not rest on a device's key map.
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (mImport != null) {
            int code = event.getKeyCode();
            if (event.getAction() == KeyEvent.ACTION_DOWN && (code == KeyEvent.KEYCODE_BUTTON_A
                    || code == KeyEvent.KEYCODE_DPAD_CENTER || code == KeyEvent.KEYCODE_ENTER)) {
                mImport.focusDefault();
            }
            int as = code == KeyEvent.KEYCODE_BUTTON_A ? KeyEvent.KEYCODE_DPAD_CENTER
                    : code == KeyEvent.KEYCODE_BUTTON_B ? KeyEvent.KEYCODE_BACK : code;
            if (as != code) {
                event = new KeyEvent(event.getDownTime(), event.getEventTime(), event.getAction(), as,
                        event.getRepeatCount(), event.getMetaState(), event.getDeviceId(), event.getScanCode(),
                        event.getFlags(), event.getSource());
            }
        }
        return super.dispatchKeyEvent(event);
    }

    // --- The system bars -----------------------------------------------------

    private void hideSystemBars() {
        Window window = getWindow();
        if (window == null) return;
        if (Build.VERSION.SDK_INT >= 30 /* Android 11 */) {
            window.setDecorFitsSystemWindows(false);
            WindowManager.LayoutParams lp = window.getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
            window.setAttributes(lp);
            WindowInsetsController c = window.getInsetsController();
            if (c != null) {
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                c.hide(WindowInsets.Type.systemBars());
            }
        } else {
            if (Build.VERSION.SDK_INT >= 28 /* Android 9 */) {
                WindowManager.LayoutParams lp = window.getAttributes();
                lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
                window.setAttributes(lp);
            }
            window.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
            window.clearFlags(WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN);
            window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
        // SDL's own re-hide (SDLActivity.onSystemUiVisibilityChange) acts on this.
        mFullscreenModeActive = true;
    }

    @Override
    protected boolean sendCommand(int command, Object data) {
        if (command == COMMAND_CHANGE_WINDOW_STYLE) {
            // SDL's window style is replaced by the hidden bars. SDL's own
            // wait for the resize its style change would make is not needed:
            // a change of the surface's size still reaches SDL through
            // SDLSurface.surfaceChanged.
            runOnUiThread(this::hideSystemBars);
            return true;
        }
        return super.sendCommand(command, data);
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideSystemBars();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
    }
}
