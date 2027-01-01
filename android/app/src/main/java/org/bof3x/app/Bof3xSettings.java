// The app's settings screen. Its settings: the system bars shown or hidden
// over the game (android_bars= in <home>/bof3x.ini; the default 0, hidden),
// and fast transparency (fast_transparency=, the default 1 on Android;
// DIV-0279), which the launcher's steps alone read. The notes below are on
// the bars, the first setting; the file is written the same way for both.
// The screen is the game's flavour's alone, as the import's is, and
// shows in place of SDL's surface before SDL_main runs: from the import's
// screen (its Settings button), and from the app's shortcut on its icon
// (the extra bof3x.settings; res/xml/shortcuts.xml of src/gameDebug and
// src/gameRelease). Its button
// goes on: to the game, or back to the import's screen.
//
// Who reads the setting:
//   - this file, in Java, at the activity's start (readBars), so the bars are
//     as the ini says before SDL's surface is made and the game's window
//     never changes size for them on a player's start;
//   - the start in SDL_main (src/hook/android_start.cpp), after the
//     launcher's steps: the ini's android_bars= becomes BOF3X_ANDROID_BARS
//     (launcher/config.cpp, the Android build's alone), the environment wins
//     over the ini as it does on a computer (a run file can set it), and the
//     start gives the result to the activity (Bof3xActivity.nativeSetBars).
//
// How the file is written (writeBars): the line android_bars= is put in
// place of the file's first one, or added at its end with its comment; a
// later one is dropped (the launcher's reader takes the last). Every other
// line stays as it was, byte for byte, keys this build does not know too.
// The launcher's own save (config.cpp ConfigSave) writes the whole file again
// from what it read and drops a key it does not know; it cannot run here
// before SDL_main (the environment's guard, os/android.h). The new text goes
// to bof3x.ini.new, synced, and is renamed over bof3x.ini, so a cut leaves the
// old file or the new one and never half of one. With no file, the file made
// holds the one line and its comment: the launcher then reads an ini with
// every other setting at its default, as it does with no file, except that
// it no longer takes the display mode and the renderer from the game's
// BOF3.CFG (ConfigSeedFromGameCfg, which runs only when there is no ini):
// display= is then the default, fullscreen, and the start writes 1 in
// BOF3.CFG's first line. Measured on the emulator (API 35), with an install
// whose BOF3.CFG says 0 (windowed): "window windowed" became "window
// borderless" in the log, and the client (2400 x 1080), the scale (4) and the
// target (1280 x 960) did not change.
package org.bof3x.app;

import android.graphics.Typeface;
import android.util.Log;
import android.util.TypedValue;
import android.view.ContextThemeWrapper;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

import org.bof3x.tmp.R;

final class Bof3xSettings {
    static final String TAG = "bof3x-settings";
    /** The intent's extra that opens this screen first (a boolean; the shortcut's). */
    static final String SETTINGS_EXTRA = "bof3x.settings";
    static final String INI = "bof3x.ini";
    static final String KEY = "android_bars";
    /** The comment the launcher writes above the key (launcher/config.cpp ConfigText). */
    static final String COMMENT = "# Android: 1 shows the status bar and the navigation bar, and the game fits between them; 0 hides them (the default)";

    private final Bof3xActivity activity;
    private final File ini;
    /** What the button does: to the game, or back to the import's screen. */
    private final Runnable onDone;
    private final int doneLabel;

    /** Transparent effects in fewer render passes (launcher/config.cpp fast_transparency=): on with no line. */
    static final String FAST_KEY = "fast_transparency";
    static final String FAST_COMMENT = "# 1 transparent effects with less work for the graphics chip | 0 the exact colors (DIV-0279)";

    private Switch bars;
    private Switch fast;
    private Button done;
    private TextView message;

    Bof3xSettings(Bof3xActivity activity, File home, int doneLabel, Runnable onDone) {
        this.activity = activity;
        this.ini = new File(home, INI);
        this.doneLabel = doneLabel;
        this.onDone = onDone;
    }

    // --- The file --------------------------------------------------------------

    /** A line's key as the launcher's reader takes it (config.cpp ConfigLoad), or null for a line it skips. */
    private static String keyOf(String raw) {
        String line = raw.trim();
        if (line.isEmpty() || line.charAt(0) == '#' || line.charAt(0) == ';' || line.charAt(0) == '[') return null;
        int eq = line.indexOf('=');
        return eq < 0 ? null : line.substring(0, eq).trim();
    }

    /** The ini's android_bars=: the last line with 0 or 1, as the launcher reads it; false (hidden) with none. */
    static boolean readBars(File home) {
        File f = new File(home, INI);
        if (!f.isFile()) return false;
        boolean shown = false;
        try {
            String text = new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8);
            for (String raw : text.split("\r\n|\n|\r", -1)) {
                if (!KEY.equals(keyOf(raw))) continue;
                String value = raw.substring(raw.indexOf('=') + 1).trim();
                if (value.equals("0")) shown = false;
                else if (value.equals("1")) shown = true;
            }
        } catch (IOException e) {
            Log.e(TAG, f + " cannot be read; the bars are hidden", e);
            return false;
        }
        return shown;
    }

    /** The ini's fast_transparency=: the last line with 0 or 1, as the launcher reads it; true (on) with none. */
    static boolean readFast(File home) {
        File f = new File(home, INI);
        if (!f.isFile()) return true;
        boolean on = true;
        try {
            String text = new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8);
            for (String raw : text.split("\r\n|\n|\r", -1)) {
                if (!FAST_KEY.equals(keyOf(raw))) continue;
                String value = raw.substring(raw.indexOf('=') + 1).trim();
                if (value.equals("1")) on = true;
                else if (value.equals("0")) on = false;
            }
        } catch (IOException e) {
            Log.e(TAG, f + " cannot be read; fast transparency is shown as on", e);
            return true;
        }
        return on;
    }

    static void writeBars(File home, boolean shown) throws IOException {
        writeKey(home, KEY, shown ? "1" : "0", COMMENT);
    }

    /** Puts key=value in the ini, every other line kept (see the top). */
    static void writeKey(File home, String key, String value, String comment) throws IOException {
        File f = new File(home, INI);
        String text = f.isFile() ? new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8) : "";
        String eol = text.contains("\r\n") ? "\r\n" : text.contains("\n") ? "\n" : "\r\n";
        String line = key + "=" + value;
        StringBuilder out = new StringBuilder(text.length() + 160);
        boolean put = false;
        int at = 0;
        while (at < text.length()) {
            int nl = text.indexOf('\n', at);
            int end = nl < 0 ? text.length() : nl + 1;
            String whole = text.substring(at, end);
            String body = whole.endsWith("\n") ? whole.substring(0, whole.length() - 1) : whole;
            if (body.endsWith("\r")) body = body.substring(0, body.length() - 1);
            if (key.equals(keyOf(body))) {
                if (!put) {
                    out.append(line).append(whole.substring(body.length()));
                    put = true;
                }
            } else {
                out.append(whole);
            }
            at = end;
        }
        if (!put) {
            if (out.length() > 0 && out.charAt(out.length() - 1) != '\n') out.append(eol);
            out.append(comment).append(eol).append(line).append(eol);
        }
        File next = new File(home, INI + ".new");
        try (FileOutputStream o = new FileOutputStream(next)) {
            o.write(out.toString().getBytes(StandardCharsets.UTF_8));
            o.getFD().sync();
        }
        Files.move(next.toPath(), f.toPath(), StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE);
        Log.i(TAG, "wrote " + line + " in " + f + (put ? "" : " (a new line)"));
    }

    // --- The screen ------------------------------------------------------------

    private int dp(float v) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v,
                activity.getResources().getDisplayMetrics()));
    }

    private TextView text(float sp) {
        TextView t = new TextView(activity);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        t.setPadding(0, dp(6), 0, dp(6));
        return t;
    }

    void show() {
        LinearLayout col = new LinearLayout(activity);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(dp(32), dp(24), dp(32), dp(24));

        TextView title = text(24);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setText(R.string.settings_title);
        col.addView(title);

        // The activity's theme (SDL's, Theme.NoTitleBar.Fullscreen) gives a
        // Switch no thumb and no track: the control was not drawn at all
        // (captures on the emulator, API 26, and the Switch, API 35). The
        // device's own theme draws it.
        bars = new Switch(new ContextThemeWrapper(activity, android.R.style.Theme_DeviceDefault));
        bars.setText(R.string.settings_bars);
        bars.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        bars.setPadding(0, dp(12), 0, dp(6));
        bars.setChecked(activity.barsShown());
        bars.setFocusable(true);
        bars.setOnCheckedChangeListener((view, on) -> changed(on));
        col.addView(bars, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));
        TextView help = text(17);
        help.setText(R.string.settings_bars_help);
        col.addView(help);

        fast = new Switch(new ContextThemeWrapper(activity, android.R.style.Theme_DeviceDefault));
        fast.setText(R.string.settings_fast);
        fast.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        fast.setPadding(0, dp(12), 0, dp(6));
        fast.setChecked(readFast(ini.getParentFile()));
        fast.setFocusable(true);
        fast.setOnCheckedChangeListener((view, on) -> fastChanged(on));
        col.addView(fast, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));
        TextView fastHelp = text(17);
        fastHelp.setText(R.string.settings_fast_help);
        col.addView(fastHelp);

        LinearLayout row = new LinearLayout(activity);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, dp(12), 0, dp(12));
        done = new Button(activity);
        done.setText(doneLabel);
        done.setAllCaps(false);
        done.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        done.setFocusable(true);
        done.setOnClickListener(v -> finish());
        row.addView(done);
        col.addView(row);

        message = text(15);
        col.addView(message);

        ScrollView scroll = new ScrollView(activity);
        scroll.setFillViewport(true);
        scroll.setFocusable(false);
        scroll.setDefaultFocusHighlightEnabled(false);
        scroll.addView(col);
        activity.setContentView(scroll);
        bars.requestFocus();
        Log.i(TAG, "the settings screen; the bars are " + (activity.barsShown() ? "shown" : "hidden"));
    }

    /** The switch moved: the file written, and the bars changed now. UI thread. */
    private void changed(boolean on) {
        try {
            writeBars(ini.getParentFile(), on);
            message.setText(activity.getString(R.string.settings_saved, ini.getPath()));
        } catch (IOException e) {
            Log.e(TAG, ini + " cannot be written", e);
            message.setText(activity.getString(R.string.settings_write_failed, ini.getPath(), e.getMessage()));
            bars.setOnCheckedChangeListener(null);
            bars.setChecked(!on);
            bars.setOnCheckedChangeListener((view, v) -> changed(v));
            return;
        }
        activity.setBarsShown(on);
    }

    private void fastChanged(boolean on) {
        try {
            writeKey(ini.getParentFile(), FAST_KEY, on ? "1" : "0", FAST_COMMENT);
            message.setText(activity.getString(R.string.settings_saved, ini.getPath()));
        } catch (IOException e) {
            Log.e(TAG, ini + " cannot be written", e);
            message.setText(activity.getString(R.string.settings_write_failed, ini.getPath(), e.getMessage()));
            fast.setOnCheckedChangeListener(null);
            fast.setChecked(!on);
            fast.setOnCheckedChangeListener((view, v) -> fastChanged(v));
        }
    }

    private void finish() {
        Log.i(TAG, "the settings screen ends");
        onDone.run();
    }

    /** Back goes on, as the button does. UI thread. */
    void back() {
        finish();
    }

    /** A pad's press with no control in focus: the switch takes it (see Bof3xImport.focusDefault). UI thread. */
    void focusDefault() {
        View focus = activity.getCurrentFocus();
        if ((focus == bars || focus == fast || focus == done) && focus.isFocused()) return;
        bars.requestFocusFromTouch();
    }
}
