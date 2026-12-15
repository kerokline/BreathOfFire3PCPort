// The game's activity (docs/android-round.md section 8.4, the harness's road
// H2; unit N1-so): SDL's own activity, with five changes.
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
// 2. The import (Bof3xImport; the owner's call of 2026-12-08), and its
//    second road, the install made here from a disc file (Bof3xDiscRoad;
//    docs/android-install-round.md, unit I1-u). In the game's
//    flavour (the resource bof3x_import, android/app/build.gradle), a start
//    with no run whose home holds no install shows the import's screen in
//    place of SDL's surface, so SDL_main waits; after the copy SDL's layout is
//    put back and the game starts in the same launch. A start with a run
//    never shows it: a harness start with no install goes on to SDL_main,
//    which stops with the start's own sentence (AndroidNoInstall) and writes
//    the exit file, as before, so an unattended run never waits on a screen.
//    The probe flavours never show it.
//
// 3. The system bars are hidden over the game and the screens (immersive: a
//    swipe from the edge shows them for a moment), or shown, with the game
//    fitted between them, when the player's setting says so (android_bars=1
//    in bof3x.ini; Bof3xSettings). Set at the start, on each resume and on
//    each focus gain. The setting is read here at the start, before SDL's
//    surface is made, and the start in SDL_main gives the last word after the
//    launcher's steps, where BOF3X_ANDROID_BARS wins over the ini
//    (nativeSetBars; src/hook/android_start.cpp). SDL's own road for the bars
//    is a fullscreen window (SDL_SetWindowFullscreen sends
//    COMMAND_CHANGE_WINDOW_STYLE); the game's window is windowed by default
//    (DIV-0032's Cfg_Fullscreen), and SDL's onCreate asks for the windowed
//    style, which shows the bars. On a handheld the app is the screen
//    whatever the game's window mode is, so the style SDL asks for is
//    replaced here by the setting, in Java, and no code of the game changes.
//
// 4. The settings screen (Bof3xSettings), in the game's flavour: from the
//    import's screen, and from the app's shortcut on its icon (the extra
//    bof3x.settings; res/xml/shortcuts.xml of src/gameDebug and
//    src/gameRelease), which shows it before SDL_main runs, as the import's
//    screen does. Never on a start with a run.
//
// 5. The save door's word that the game may be running (onStart, onStop;
//    Bof3xSaveDoor, DIV-0259).
package org.bof3x.app;

import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;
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
    /** The settings screen while it is the content; null otherwise. UI thread. */
    private Bof3xSettings mSettings;
    /** The game's home (the external files folder), in the game's flavour. */
    private File mHome;
    /** The bars shown (android_bars=1) or hidden (the default). UI thread. */
    private boolean mBarsShown;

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
        tempDir();
        boolean game = getResources().getBoolean(R.bool.bof3x_import);   // the game's flavour
        mHome = game ? getExternalFilesDir(null) : null;
        if (mHome != null) mBarsShown = Bof3xSettings.readBars(mHome);
        barsPadding();
        applyBars();
        // No focus frame over the game. Once a key has come (a pad's button),
        // Android leaves touch mode and draws its default focus highlight on
        // the focused view, and SDL's surface holds the focus: a frame round
        // the whole screen over the game (seen on the emulator and the Switch
        // after the import was driven by keys; API 26+).
        mSurface.setDefaultFocusHighlightEnabled(false);
        if (!game || runName() != null) {
            return;
        }
        File home = mHome;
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
        if (why == null && Bof3xDiscRoad.marked(home)) {
            // The second road was cut after the setup made the install: its
            // copy of the disc and its mark are deleted; the game starts.
            new Thread(() -> {
                try {
                    Bof3xDiscRoad.recover(this, home);
                } catch (IOException | Bof3xDisc.Stop e) {
                    Log.e(Bof3xImport.TAG, "the second road's leftovers cannot be deleted", e);
                }
            }, "bof3x-disc-recover").start();
        } else if (!Bof3xDiscRoad.marked(home)) {
            // A copy of a disc with no mark (none is made so; a copy of an
            // older build): deleted.
            new Thread(() -> {
                try {
                    Bof3xDisc.cleanAtStart(home);
                } catch (Bof3xDisc.Stop e) {
                    Log.e(Bof3xImport.TAG, "the disc copy cannot be deleted", e);
                }
            }, "bof3x-disc-clean").start();
        }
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
        }
        if (getIntent() != null && getIntent().getBooleanExtra(Bof3xSettings.SETTINGS_EXTRA, false)) {
            Log.i(Bof3xSettings.TAG, "started by the settings shortcut");
            mSettings = new Bof3xSettings(this, home, R.string.settings_start, this::settingsToGame);
            mSettings.show();
            return;
        }
        if (why != null) showImport(why);
    }

    /**
     * The process's temporary folder for native code (TMPDIR), which
     * std::filesystem::temp_directory_path reads (the snapshot's self-test,
     * hook/snapshot.cpp; the quick menu's). Without TMPDIR, the NDK's libc++
     * gives /data/local/tmp, which an app cannot write. Android 8.0 starts an
     * app with no TMPDIR (measured on the emulator, API 26: the self-test
     * stopped with "cannot create /data/local/tmp/bof3x-snapshot-<pid> (error
     * 13)"); later versions set it to the app's cache folder. Set here, before
     * SDL_main, only when the system did not.
     */
    private void tempDir() {
        try {
            String had = Os.getenv("TMPDIR");
            if (had != null && !had.isEmpty()) {
                Log.i(TAG, "TMPDIR is " + had + " (the system's)");
                return;
            }
            String dir = getCacheDir().getAbsolutePath();
            Os.setenv("TMPDIR", dir, true);
            Log.i(TAG, "TMPDIR was not set; set to the app's cache folder " + dir);
        } catch (ErrnoException e) {
            Log.e(TAG, "TMPDIR cannot be set", e);
        }
    }

    private void showImport(String why) {
        Log.i(Bof3xImport.TAG, "no install in the home: " + why);
        mImport = new Bof3xImport(this, mHome);
        mImport.show(new File(mHome, Bof3xImport.PARTIAL).exists(), Bof3xDiscRoad.marked(mHome));
    }

    /** The settings screen of the shortcut ends: the game, or the import's screen when the home has no install. */
    private void settingsToGame() {
        mSettings = null;
        String why = Bof3xImport.noInstall(mHome);
        if (why != null) {
            showImport(why);
        } else {
            startGame();
        }
    }

    /** The import's Settings button. */
    void settingsFromImport() {
        if (mImport == null || mSettings != null) return;
        mSettings = new Bof3xSettings(this, mHome, R.string.settings_back, () -> {
            mSettings = null;
            if (mImport != null) mImport.reshow();
        });
        mSettings.show();
    }

    /** The import is done: SDL's layout back, its surface made, and SDL_main starts. */
    void importFinished() {
        if (mImport == null) return;
        mImport = null;
        startGame();
    }

    private void startGame() {
        Log.i(Bof3xImport.TAG, "the game starts");
        setContentView(mLayout);
        mSurface.requestFocus();
        applyBars();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        // singleInstance: a start while the app runs comes here. The settings
        // screen shows only before SDL_main runs; a shortcut's start now
        // brings the running app to the front, and nothing else.
        if (intent != null && intent.getBooleanExtra(Bof3xSettings.SETTINGS_EXTRA, false)) {
            Log.i(Bof3xSettings.TAG, "the settings shortcut while the app runs: the app comes to the front, no screen");
        }
    }

    /** Exit on the import's screen: the activity ends, and with it the process (onDestroy). */
    void importExit() {
        Log.i(Bof3xImport.TAG, "exit from the import's screen");
        finish();
    }

    @Override
    protected void onDestroy() {
        boolean importing = mImport != null || mSettings != null;
        super.onDestroy();
        if (importing) {
            // SDL_main never ran. Without this the process would stay, and
            // SDL's next onCreate in it refuses to make the activity again
            // (SDLActivity: mActivityCreated, nativeAllowRecreateActivity).
            // A copy that runs ends with it; the next start deletes it.
            Log.i(Bof3xImport.TAG, "the activity ends on the import's or the settings screen: the process ends");
            System.exit(0);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == Bof3xImport.PICK_REQUEST && mImport != null) {
            mImport.picked(resultCode, data);
        } else if (requestCode == Bof3xDisc.PICK_REQUEST && mImport != null) {
            mImport.discPicked(resultCode, data);
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        if (requestCode == Bof3xImport.NOTIFY_REQUEST) {
            // The import's own question (the notification permission): not SDL's, so not passed on.
            boolean granted = grantResults.length > 0 && grantResults[0] == android.content.pm.PackageManager.PERMISSION_GRANTED;
            Log.i(Bof3xImport.TAG, "the notification permission is " + (granted ? "granted" : "refused"));
            return;
        }
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
    }

    @Override
    public void onBackPressed() {
        if (mSettings != null) {
            mSettings.back();
            return;
        }
        if (mImport != null) {
            mImport.back();
            return;
        }
        super.onBackPressed();
    }

    // A pad on the import's or the settings screen: A presses the button that has the focus
    // (the screen's main button when none has it) and B goes back, while the
    // d-pad moves the focus. Android's own fallback
    // keys do the same for many pads; this does not rest on a device's key map.
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (mImport != null || mSettings != null) {
            int code = event.getKeyCode();
            if (event.getAction() == KeyEvent.ACTION_DOWN && (code == KeyEvent.KEYCODE_BUTTON_A
                    || code == KeyEvent.KEYCODE_DPAD_CENTER || code == KeyEvent.KEYCODE_ENTER)) {
                if (mSettings != null) mSettings.focusDefault();
                else mImport.focusDefault();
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

    boolean barsShown() {
        return mBarsShown;
    }

    /** The setting changed (the settings screen, or the start's word): applied now. UI thread. */
    void setBarsShown(boolean shown) {
        if (shown != mBarsShown) Log.i(TAG, "the system bars: " + (shown ? "shown" : "hidden"));
        mBarsShown = shown;
        applyBars();
    }

    /**
     * The start's word on the bars (src/hook/android_start.cpp, after the
     * launcher's steps: BOF3X_ANDROID_BARS, else the ini's android_bars=).
     * Called by JNI on SDL_main's thread.
     */
    public void nativeSetBars(boolean shown) {
        Log.i(TAG, "the start says the system bars are " + (shown ? "shown" : "hidden"));
        runOnUiThread(() -> setBarsShown(shown));
    }

    private void applyBars() {
        if (mBarsShown) {
            showSystemBars();
        } else {
            hideSystemBars();
        }
        View content = findViewById(android.R.id.content);
        if (content != null) content.requestApplyInsets();
    }

    /**
     * The room the bars take, kept clear of the content (Android 11 and later):
     * the activity's content view (SDL's layout, or a screen) is padded by the
     * bars' insets while they are shown, and not while they are hidden.
     * Android 15 lays an app that targets it (targetSdk 35) out edge to edge
     * whatever setDecorFitsSystemWindows says, so the window alone does not
     * keep the picture out from under the bars (measured on the emulator,
     * API 35: the screen's first line was under the status bar). Before
     * Android 11 the window keeps the content clear of shown bars itself.
     */
    private void barsPadding() {
        if (Build.VERSION.SDK_INT < 30 /* Android 11 */) return;
        View content = findViewById(android.R.id.content);
        if (content == null) return;
        // The padding is black, as the game's own border is, not the theme's
        // grey (seen at the title with the bars shown, emulator API 35).
        content.setBackgroundColor(android.graphics.Color.BLACK);
        content.setOnApplyWindowInsetsListener((v, insets) -> {
            android.graphics.Insets i = mBarsShown
                    ? insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout())
                    : android.graphics.Insets.NONE;
            if (v.getPaddingLeft() != i.left || v.getPaddingTop() != i.top || v.getPaddingRight() != i.right
                    || v.getPaddingBottom() != i.bottom) {
                Log.i(TAG, "the content's padding for the bars: left " + i.left + ", top " + i.top + ", right "
                        + i.right + ", bottom " + i.bottom);
                v.setPadding(i.left, i.top, i.right, i.bottom);
            }
            return insets;
        });
    }

    private void hideSystemBars() {
        Window window = getWindow();
        if (window == null) return;
        // The theme's (Theme.NoTitleBar.Fullscreen) own flag, put back after showSystemBars.
        window.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        window.clearFlags(WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN);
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
            window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
        // SDL's own re-hide (SDLActivity.onSystemUiVisibilityChange) acts on this.
        mFullscreenModeActive = true;
    }

    // The bars shown, and the content (SDL's surface, or a screen) laid out
    // between them: no part of the picture under a bar.
    private void showSystemBars() {
        Window window = getWindow();
        if (window == null) return;
        window.clearFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        window.addFlags(WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN);
        if (Build.VERSION.SDK_INT >= 28 /* Android 9 */) {
            WindowManager.LayoutParams lp = window.getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT;
            window.setAttributes(lp);
        }
        if (Build.VERSION.SDK_INT >= 30 /* Android 11 */) {
            // The content is kept clear of the bars by barsPadding, the same
            // on every version from 11: on 15 the window is edge to edge
            // whatever this says.
            window.setDecorFitsSystemWindows(false);
            WindowInsetsController c = window.getInsetsController();
            if (c != null) c.show(WindowInsets.Type.systemBars());
        } else {
            window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_VISIBLE);
        }
        // SDL's re-hide stays off.
        mFullscreenModeActive = false;
    }

    @Override
    protected boolean sendCommand(int command, Object data) {
        if (command == COMMAND_CHANGE_WINDOW_STYLE) {
            // SDL's window style is replaced by the setting's bars. SDL's own
            // wait for the resize its style change would make is not needed:
            // a change of the surface's size still reaches SDL through
            // SDLSurface.surfaceChanged.
            runOnUiThread(this::applyBars);
            return true;
        }
        return super.sendCommand(command, data);
    }

    // The save door (Bof3xSaveDoor) refuses changes while the activity is
    // started. On Android 7 and later SDL resumes the game's thread in
    // onStart and pauses it in onStop (SDLActivity, mHasMultiWindow), and a
    // paused thread runs no tick (DIV-0254). So the flag is set before SDL's
    // onStart and cleared after SDL's onStop: it covers every tick.
    @Override
    protected void onStart() {
        Bof3xSaveDoor.activityStarted(true);
        super.onStart();
    }

    @Override
    protected void onStop() {
        super.onStop();
        Bof3xSaveDoor.activityStarted(false);
    }

    @Override
    protected void onResume() {
        super.onResume();
        applyBars();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) applyBars();
    }
}
