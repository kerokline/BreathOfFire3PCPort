// The first-start screen that copies an install into the app's own folder
// (the owner's call of 2026-12-08, docs/android-round.md section 6, call 3
// changed: "option 1"). The install is still made on a computer, with the
// launcher or the importer; the player copies its folder to the device, and on
// a start whose home holds no install this screen asks for that folder with
// Android's own folder picker (ACTION_OPEN_DOCUMENT_TREE: no permission in the
// manifest, no "All files access") and copies it into the home.
//
// Where it lives: inside the game's activity (Bof3xActivity), after SDL's
// onCreate has loaded the libraries and before SDL_main runs. SDL starts
// SDL_main only when its surface exists (SDLActivity.handleNativeState), and
// its surface exists only while SDL's layout is the activity's content: this
// screen is the content until the copy is done, and then SDL's layout is put
// back, its surface is made, and SDL_main starts in the same launch, as a
// start with an install does.
//
// The steps, each whole or stopped with a sentence that names what failed:
//   1. A copy that an earlier start left (the folder .bof3x-import in the
//      home: the process ended during a copy) is deleted first.
//   2. The folder the player picks is checked by the start's own rule
//      (common/home.cpp AndroidNoInstall, which SDL_main's start asks again:
//      game/DAT is a folder and cache/manifest.toml a file; noInstall below
//      is its one statement in Java). A folder one level up from an install
//      is named as such.
//   3. Its size against the home's usable space.
//   4. The copy, file by file through the ContentResolver (the picker gives a
//      tree URI, not a path), on a thread of its own, into .bof3x-import in
//      the home; each file synced, and its length checked against the size
//      the folder gives. The screen is kept on.
//   5. The copy asked again by the rule (noInstall, on the files now on the
//      device), then moved into the home entry by entry with game/ last: the home holds
//      game/DAT, and so an install, only after every other entry is in place.
//      A copy cut anywhere before that is never taken for an install. Nothing
//      of the home's is deleted: an entry the copy replaces is moved, whole,
//      into before-import-<date>-<time> in the home, and the player's save and
//      settings files in the old game/ are copied into the new one where the
//      install has none of that name (moveIntoPlace, playersFile).
//   6. The sentence that the player can delete the source folder (and, when
//      the home's entries were moved aside, where they are), and the button
//      that starts the game.
// The source folder is read and never written or deleted. While no thread
// works, the Settings button opens the settings screen (Bof3xSettings), whose
// Back button comes back here.
//
// The second road (docs/android-install-round.md, unit I1-u): the Select disc
// file button. Android's file picker (Bof3xDisc.pickIntent), then the work of
// Bof3xDiscRoad on a thread of its own: the free space, the copy of the disc
// file into the home, the importer's answer, the setup in the setup process,
// the copy deleted. This screen shows each step's sentence and a bar (the
// copy's bytes; the setup's progress lines, and the time since its start
// each second, since its first step holds for most of its time). A Cancel
// button, pressed twice, stops the work and the home is put back as it was. A
// foreground service (Bof3xWork) keeps the two processes while the player
// uses another app; its notification shows the step. On a start after a cut
// the screen first puts the home back and says that the install did not
// finish (Bof3xDiscRoad.recover).
//
// What happens when the copy is cut: the copy runs on while the app is in the
// background (Home, another app) and on a rotation (the activity handles its
// own configuration changes, so it is not made again). If the system ends the
// process, or the player ends it, the next start deletes the partial copy and
// asks again (step 1). Back during a copy does nothing but say that it
// continues.
package org.bof3x.app;

import android.Manifest;
import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.text.format.Formatter;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.FileVisitResult;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.Path;
import java.nio.file.SimpleFileVisitor;
import java.nio.file.StandardCopyOption;
import java.nio.file.attribute.BasicFileAttributes;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import org.bof3x.tmp.R;

final class Bof3xImport {
    static final String TAG = "bof3x-import";
    /** The copy's folder in the home until it is moved into place. */
    static final String PARTIAL = ".bof3x-import";
    /** startActivityForResult's code for the folder picker (16 bits). */
    static final int PICK_REQUEST = 0x4233;
    /** Room kept free beyond the install's own size: the game writes its log and saves in the home. */
    static final long SPACE_MARGIN = 64L << 20;

    private final Bof3xActivity activity;
    private final File home;
    private final File partial;

    private TextView message;
    private TextView progressText;
    private ProgressBar progress;
    private Button choose;
    private Button exit;
    private Button start;
    private Button settings;
    private Button disc;
    private Button cancel;
    /** A sentence under the buttons: the Cancel button's second press. */
    private TextView note;
    /** The second road's work while it runs; null otherwise. UI thread. */
    private Bof3xDiscRoad road;
    /** Cancel was pressed once. UI thread. */
    private boolean cancelArmed;
    /** The setup's start (elapsedRealtime) while the setup step runs, else 0; its step and steps. UI thread. */
    private long setupStart;
    private int setupStep, setupSteps;
    private final Handler tick = new Handler(Looper.getMainLooper());
    private final Runnable ticker = this::showSetupTime;
    /** The screen's view, put back after the settings screen. */
    private View root;
    /** A thread works (cleaning or copying): the buttons wait. Read and written on the UI thread. */
    private boolean busy;

    /** A refusal with the sentence the player reads. */
    private static final class Stop extends Exception {
        Stop(String sentence) {
            super(sentence);
        }
    }

    /** A file or folder of the picked tree. */
    private static final class Doc {
        final String id;
        final String name;
        final boolean dir;
        final long size;   // -1 when the provider does not give it
        String path;       // relative to the picked folder, '/' between names

        Doc(String id, String name, boolean dir, long size) {
            this.id = id;
            this.name = name;
            this.dir = dir;
            this.size = size;
        }
    }

    Bof3xImport(Bof3xActivity activity, File home) {
        this.activity = activity;
        this.home = home;
        this.partial = new File(home, PARTIAL);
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

    private Button button(int label, View.OnClickListener click) {
        Button b = new Button(activity);
        b.setText(label);
        b.setAllCaps(false);
        b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        b.setFocusable(true);
        b.setOnClickListener(click);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.setMargins(0, 0, dp(16), 0);
        b.setLayoutParams(lp);
        return b;
    }

    /**
     * Puts the screen in the activity. With leftover set, a partial copy of an
     * earlier start is deleted first; with interrupted set (the second road's
     * mark is in the home and no install), the home is put back first and the
     * screen says that the last install did not finish.
     */
    void show(boolean leftover, boolean interrupted) {
        LinearLayout col = new LinearLayout(activity);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(dp(32), dp(24), dp(32), dp(24));

        TextView title = text(24);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setText(R.string.import_title);
        col.addView(title);
        TextView need = text(17);
        need.setText(R.string.import_need);
        col.addView(need);
        TextView discHow = text(17);
        discHow.setText(R.string.disc_how);
        col.addView(discHow);
        TextView how = text(17);
        how.setText(R.string.import_how);
        col.addView(how);

        LinearLayout row = new LinearLayout(activity);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, dp(12), 0, dp(4));
        disc = button(R.string.disc_choose, v -> discPick());
        choose = button(R.string.import_choose, v -> pick());
        start = button(R.string.import_start, v -> activity.importFinished());
        cancel = button(R.string.disc_cancel, v -> cancelPressed());
        row.addView(disc);
        row.addView(choose);
        row.addView(start);
        row.addView(cancel);
        col.addView(row);
        LinearLayout row2 = new LinearLayout(activity);
        row2.setOrientation(LinearLayout.HORIZONTAL);
        row2.setGravity(Gravity.CENTER_VERTICAL);
        row2.setPadding(0, dp(4), 0, dp(12));
        settings = button(R.string.settings_open, v -> activity.settingsFromImport());
        exit = button(R.string.import_exit, v -> activity.importExit());
        row2.addView(settings);
        row2.addView(exit);
        col.addView(row2);
        note = text(17);
        note.setVisibility(View.GONE);
        col.addView(note);

        message = text(17);
        col.addView(message);
        progress = new ProgressBar(activity, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        col.addView(progress, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));
        progressText = text(15);
        col.addView(progressText);

        ScrollView scroll = new ScrollView(activity);
        scroll.setFillViewport(true);
        // The buttons take the focus, not the page (whose focus frame would
        // be drawn round the whole screen).
        scroll.setFocusable(false);
        scroll.setDefaultFocusHighlightEnabled(false);
        scroll.addView(col);
        root = scroll;
        activity.setContentView(scroll);

        if (interrupted) {
            recover(leftover);
        } else if (leftover) {
            clean();
        } else {
            ready(null);
        }
    }

    /** The first screen: Select folder and Exit, with a sentence when one is given. UI thread. */
    private void ready(String sentence) {
        busy = false;
        road = null;
        stopSetupTime();
        activity.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        message.setText(sentence == null ? "" : sentence);
        progress.setVisibility(View.GONE);
        progressText.setVisibility(View.GONE);
        note.setVisibility(View.GONE);
        disc.setVisibility(View.VISIBLE);
        disc.setEnabled(true);
        choose.setVisibility(View.VISIBLE);
        choose.setEnabled(true);
        exit.setVisibility(View.VISIBLE);
        exit.setEnabled(true);
        settings.setVisibility(View.VISIBLE);
        start.setVisibility(View.GONE);
        cancel.setVisibility(View.GONE);
        disc.requestFocus();
    }

    /** A thread works: the buttons are hidden, so that a press does nothing. UI thread. */
    private void working(String sentence) {
        busy = true;
        message.setText(sentence);
        disc.setVisibility(View.GONE);
        cancel.setVisibility(View.GONE);
        note.setVisibility(View.GONE);
        choose.setVisibility(View.GONE);
        exit.setVisibility(View.GONE);
        start.setVisibility(View.GONE);
        settings.setVisibility(View.GONE);
        progress.setVisibility(View.GONE);
        progressText.setVisibility(View.GONE);
    }

    private void post(Runnable r) {
        activity.runOnUiThread(() -> {
            if (!activity.isDestroyed()) r.run();
        });
    }

    /**
     * A pad's press with no button in focus (the screen was touched last, so
     * Android is in touch mode and no button holds the focus): the screen's
     * main button takes it, so that the press presses it and is not used up
     * to show the focus. UI thread.
     */
    void focusDefault() {
        View focus = activity.getCurrentFocus();
        if (focus instanceof Button && focus.isFocused() && focus.isShown()) return;
        // Never Cancel: a press with no focus must not stop the work.
        Button b = start.getVisibility() == View.VISIBLE ? start : disc.getVisibility() == View.VISIBLE ? disc : null;
        if (b != null) b.requestFocusFromTouch();
    }

    /** Back from the settings screen: this screen again, as it was. UI thread. */
    void reshow() {
        activity.setContentView(root);
        settings.requestFocus();
    }

    /** Back: ends the app on the first screen; during a copy it says that the copy continues. UI thread. */
    void back() {
        Log.i(TAG, busy ? "back during the copy: it continues" : "back on the screen: the app ends");
        if (busy && road != null) {
            note.setText(R.string.disc_busy);
            note.setVisibility(View.VISIBLE);
        } else if (busy) {
            message.setText(R.string.import_copy_busy);
        } else {
            activity.importExit();
        }
    }

    // --- 1. A partial copy of an earlier start ---------------------------------

    private void clean() {
        working(activity.getString(R.string.import_cleaning));
        new Thread(() -> {
            String failed = null;
            try {
                Log.i(TAG, "deleting the partial copy " + partial + " that an earlier start left");
                long t0 = System.nanoTime();
                deleteTree(partial.toPath());
                Log.i(TAG, "deleted it in " + (System.nanoTime() - t0) / 1_000_000L + " ms");
            } catch (IOException e) {
                failed = activity.getString(R.string.import_clean_failed, partial.getPath(), e.toString());
                Log.e(TAG, failed, e);
            }
            final String sentence = failed;
            post(() -> {
                ready(sentence);
                if (sentence != null) {
                    choose.setEnabled(false);
                    disc.setEnabled(false);
                }
            });
        }, "bof3x-import-clean").start();
    }

    // --- The second road: a disc file ----------------------------------------------

    /** The start after a cut of the second road: the home put back (and a partial folder copy deleted), then the sentence. */
    private void recover(boolean leftover) {
        working(activity.getString(R.string.disc_recovering));
        progress.setIndeterminate(true);
        progress.setVisibility(View.VISIBLE);
        new Thread(() -> {
            String sentence;
            try {
                if (leftover) deleteTree(partial.toPath());
                sentence = Bof3xDiscRoad.recover(activity, home)
                        ? activity.getString(R.string.disc_interrupted) : null;
            } catch (IOException | Bof3xDisc.Stop e) {
                Log.e(TAG, "the home cannot be put back after the cut", e);
                sentence = activity.getString(R.string.import_clean_failed, home.getPath(), e.toString());
                final String s = sentence;
                post(() -> {
                    ready(s);
                    choose.setEnabled(false);
                    disc.setEnabled(false);
                });
                return;
            }
            final String s = sentence;
            post(() -> {
                if (Bof3xImport.noInstall(home) == null) {
                    // The cut came after the setup made the install: the game, as after a finished install.
                    activity.importFinished();
                } else {
                    ready(s);
                }
            });
        }, "bof3x-disc-recover").start();
    }

    private void discPick() {
        if (busy) return;
        try {
            activity.startActivityForResult(Bof3xDisc.pickIntent(), Bof3xDisc.PICK_REQUEST);
        } catch (ActivityNotFoundException e) {
            Log.e(TAG, "no activity takes ACTION_OPEN_DOCUMENT", e);
            ready(activity.getString(R.string.disc_no_picker));
        }
    }

    /**
     * The notification permission (Android 13 and later), asked once, when
     * the first work starts. The answer is not waited for and not needed: the
     * work runs the same, and without the permission Android shows no
     * notification.
     */
    private void askNotifications() {
        if (Build.VERSION.SDK_INT < 33) return;
        if (activity.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED) return;
        SharedPreferences p = activity.getSharedPreferences("bof3x", android.content.Context.MODE_PRIVATE);
        if (p.getBoolean("notifications_asked", false)) return;
        p.edit().putBoolean("notifications_asked", true).apply();
        Log.i(TAG, "asking for the notification permission (once)");
        activity.requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, NOTIFY_REQUEST);
    }

    /** requestPermissions' code for the notification permission. */
    static final int NOTIFY_REQUEST = 0x4236;

    /** The file picker's answer (Bof3xActivity.onActivityResult). UI thread. */
    void discPicked(int result, Intent data) {
        if (busy) return;
        if (result != Activity.RESULT_OK || data == null) {
            Log.i(TAG, "the file picker gave no file (result " + result + ")");
            ready(null);
            return;
        }
        working("");
        cancelArmed = false;
        activity.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        final Bof3xDiscRoad r = new Bof3xDiscRoad(activity, home, new DiscScreen());
        road = r;
        askNotifications();
        new Thread(() -> r.run(result, data), "bof3x-disc-road").start();
    }

    private void cancelPressed() {
        Bof3xDiscRoad r = road;
        if (r == null) return;
        if (!cancelArmed) {
            cancelArmed = true;
            note.setText(R.string.disc_cancel_again);
            note.setVisibility(View.VISIBLE);
            Log.i(TAG, "Cancel pressed once");
            return;
        }
        Log.i(TAG, "Cancel pressed again: the work stops");
        cancel.setEnabled(false);
        note.setVisibility(View.GONE);
        r.cancel();
    }

    /** m:ss, or h:mm:ss. */
    private static String clock(long ms) {
        long sec = ms / 1000;
        return sec >= 3600 ? String.format(java.util.Locale.ROOT, "%d:%02d:%02d", sec / 3600, sec / 60 % 60, sec % 60)
                : String.format(java.util.Locale.ROOT, "%d:%02d", sec / 60, sec % 60);
    }

    private void showSetupTime() {
        if (setupStart == 0) return;
        String t = clock(android.os.SystemClock.elapsedRealtime() - setupStart);
        progressText.setText(setupSteps > 0
                ? activity.getString(R.string.disc_setup_progress, setupStep, setupSteps, t)
                : activity.getString(R.string.disc_setup_time, t));
        progressText.setVisibility(View.VISIBLE);
        tick.postDelayed(ticker, 1000);
    }

    private void stopSetupTime() {
        setupStart = 0;
        tick.removeCallbacks(ticker);
    }

    /** What the road shows, posted to the UI thread. */
    private final class DiscScreen implements Bof3xDiscRoad.Screen {
        @Override
        public void phase(Bof3xDiscRoad.Phase phase, String sentence) {
            post(() -> {
                if (road == null) return;
                message.setText(sentence);
                boolean bar = phase == Bof3xDiscRoad.Phase.COPY || phase == Bof3xDiscRoad.Phase.SETUP;
                progress.setIndeterminate(!bar);
                progress.setProgress(0);
                progress.setVisibility(View.VISIBLE);
                progressText.setVisibility(View.GONE);
                boolean stoppable = phase == Bof3xDiscRoad.Phase.COPY || phase == Bof3xDiscRoad.Phase.IDENTIFY
                        || phase == Bof3xDiscRoad.Phase.SETUP;
                cancel.setVisibility(stoppable ? View.VISIBLE : View.GONE);
                if (!stoppable) note.setVisibility(View.GONE);
                stopSetupTime();
                if (phase == Bof3xDiscRoad.Phase.SETUP) {
                    setupStart = android.os.SystemClock.elapsedRealtime();
                    setupStep = setupSteps = 0;
                    showSetupTime();
                }
            });
        }

        @Override
        public void copied(long done, long total) {
            post(() -> {
                if (road == null) return;
                progress.setProgress(total > 0 ? (int) (done * 1000 / total) : 0);
                progressText.setText(total > 0 ? activity.getString(R.string.disc_copy_progress, size(done), size(total))
                        : activity.getString(R.string.disc_copy_progress_unknown, size(done)));
                progressText.setVisibility(View.VISIBLE);
            });
        }

        @Override
        public void setupProgress(int perThousand, int step, int steps) {
            post(() -> {
                if (road == null) return;
                if (perThousand > progress.getProgress()) progress.setProgress(perThousand);
                if (steps > 0) {
                    setupStep = step;
                    setupSteps = steps;
                }
            });
        }

        @Override
        public void finished(String sentence) {
            post(() -> {
                Log.i(TAG, "the second road's install is complete");
                busy = false;
                road = null;
                stopSetupTime();
                activity.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                message.setText(sentence);
                progress.setIndeterminate(false);
                progress.setProgress(1000);
                cancel.setVisibility(View.GONE);
                note.setVisibility(View.GONE);
                start.setVisibility(View.VISIBLE);
                settings.setVisibility(View.VISIBLE);
                exit.setVisibility(View.GONE);
                choose.setVisibility(View.GONE);
                disc.setVisibility(View.GONE);
                start.requestFocus();
            });
        }

        @Override
        public void stopped(String sentence) {
            post(() -> {
                Log.i(TAG, "the second road stopped: " + sentence);
                ready(sentence);
            });
        }
    }

    // --- 2 to 6. The pick and the copy -----------------------------------------

    private void pick() {
        if (busy) return;
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        try {
            activity.startActivityForResult(intent, PICK_REQUEST);
        } catch (ActivityNotFoundException e) {
            Log.e(TAG, "no activity takes ACTION_OPEN_DOCUMENT_TREE", e);
            ready(activity.getString(R.string.import_no_picker));
        }
    }

    /** The picker's answer (Bof3xActivity.onActivityResult). UI thread. */
    void picked(int result, Intent data) {
        Uri tree = data == null ? null : data.getData();
        if (result != Activity.RESULT_OK || tree == null) {
            Log.i(TAG, "the picker gave no folder (result " + result + ")");
            ready(null);
            return;
        }
        Log.i(TAG, "picked " + tree);
        working("");
        new Thread(() -> run(tree), "bof3x-import-copy").start();
    }

    /** The worker: steps 2 to 6. Every end posts a screen. */
    private void run(Uri tree) {
        ContentResolver cr = activity.getContentResolver();
        String name = tree.toString();
        try {
            final String rootId = DocumentsContract.getTreeDocumentId(tree);
            name = displayName(cr, tree, rootId);
            final String shown = name;
            post(() -> message.setText(activity.getString(R.string.import_reading, shown)));

            // 2. The check.
            List<Doc> top = children(cr, tree, rootId, name);
            String wrong = notInstall(cr, tree, top, name);
            if (wrong != null) {
                Log.i(TAG, "refused: " + wrong);
                post(() -> ready(wrong));
                return;
            }

            // 3. The size against the space.
            List<Doc> files = new ArrayList<>();
            List<Doc> dirs = new ArrayList<>();
            walk(cr, tree, top, "", files, dirs);
            long total = 0;
            for (Doc f : files) total += Math.max(f.size, 0);
            final long need = total + SPACE_MARGIN;
            final long free = home.getUsableSpace();
            Log.i(TAG, "the folder " + name + " holds " + files.size() + " files and " + dirs.size()
                    + " folders, " + total + " bytes; usable in the home " + free + " bytes");
            if (need > free) {
                String s = activity.getString(R.string.import_space, size(need), size(free));
                Log.i(TAG, "refused: " + s);
                post(() -> ready(s));
                return;
            }

            // 4. The copy.
            copy(cr, tree, files, dirs, total);

            // 5. The rule on the copy, then the move into place.
            String why = noInstall(partial);
            if (why != null) {
                Log.e(TAG, "the copy is not an install: " + why);
                throw new Stop(activity.getString(R.string.import_not_install));
            }
            final Moved moved = moveIntoPlace();
            why = noInstall(home);
            if (why != null) {
                Log.e(TAG, "the home holds no install after the move: " + why);
                throw new Stop(activity.getString(R.string.import_move_failed, why));
            }

            // 6. Done.
            String doneText = activity.getString(R.string.import_done, name);
            if (moved.aside != null) {
                doneText += " " + activity.getString(R.string.import_moved_aside, moved.aside);
            }
            if (!moved.carried.isEmpty()) {
                doneText += " " + activity.getString(R.string.import_carried, moved.aside + "/game",
                        String.join(", ", moved.carried));
            }
            final String done = doneText;
            Log.i(TAG, "the install is in the home " + home);
            post(() -> {
                busy = false;
                activity.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                message.setText(done);
                start.setVisibility(View.VISIBLE);
                settings.setVisibility(View.VISIBLE);
                exit.setVisibility(View.GONE);
                choose.setVisibility(View.GONE);
                disc.setVisibility(View.GONE);
                start.requestFocus();
            });
        } catch (Stop e) {
            Log.e(TAG, "stopped: " + e.getMessage());
            final String s = discardPartial(e.getMessage());
            post(() -> ready(s));
        } catch (SecurityException e) {
            Log.e(TAG, "access to " + tree + " refused", e);
            final String s = discardPartial(activity.getString(R.string.import_access_lost, name));
            post(() -> ready(s));
        }
    }

    /** Deletes the partial copy after a stop; the sentence is the stop's, or the deletion's own failure after it. */
    private String discardPartial(String sentence) {
        try {
            deleteTree(partial.toPath());
            return sentence;
        } catch (IOException e) {
            Log.e(TAG, "the partial copy cannot be deleted", e);
            return sentence + " " + activity.getString(R.string.import_clean_failed, partial.getPath(), e.toString());
        }
    }

    // --- Reading the tree --------------------------------------------------------

    private String displayName(ContentResolver cr, Uri tree, String id) throws Stop {
        Uri doc = DocumentsContract.buildDocumentUriUsingTree(tree, id);
        try (Cursor c = cr.query(doc, new String[] {Document.COLUMN_DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) return c.getString(0);
        }
        throw new Stop(activity.getString(R.string.import_read_failed, tree.toString(), "the system gave no name for the folder"));
    }

    private List<Doc> children(ContentResolver cr, Uri tree, String parentId, String shownPath) throws Stop {
        Uri uri = DocumentsContract.buildChildDocumentsUriUsingTree(tree, parentId);
        List<Doc> out = new ArrayList<>();
        try (Cursor c = cr.query(uri, new String[] {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
                Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE}, null, null, null)) {
            if (c == null) {
                throw new Stop(activity.getString(R.string.import_read_failed, shownPath, "the system gave no list of the folder"));
            }
            while (c.moveToNext()) {
                String id = c.getString(0), name = c.getString(1), mime = c.getString(2);
                if (id == null || name == null || name.isEmpty() || name.equals(".") || name.equals("..")
                        || name.contains("/")) {
                    throw new Stop(activity.getString(R.string.import_read_failed, shownPath,
                            "the system gave an entry with the name \"" + name + "\""));
                }
                boolean dir = Document.MIME_TYPE_DIR.equals(mime);
                long size = c.isNull(3) ? -1 : c.getLong(3);
                out.add(new Doc(id, name, dir, size));
            }
        }
        return out;
    }

    private static Doc find(List<Doc> docs, String name, boolean dir) {
        for (Doc d : docs) {
            if (d.name.equals(name) && d.dir == dir) return d;
        }
        return null;
    }

    // The start's rule (common/home.cpp AndroidNoInstall; the one statement
    // of it here is INSTALL_DIR and INSTALL_FILE): game/DAT is a folder and
    // cache/manifest.toml is a file. The native function cannot be asked from
    // here: before SDL_main the start has not set the environment, and the
    // file test it calls reads a setting (os::IsDirectory, BOF3X_CASECHECK),
    // which the environment's guard stops by name (measured: the process
    // ended with that Fatal when it was tried).
    static final String[] INSTALL_DIR = {"game", "DAT"};
    static final String[] INSTALL_FILE = {"cache", "manifest.toml"};

    /** Null when the folder on the device holds an install by the start's rule, else what is missing, for the log. */
    static String noInstall(File folder) {
        File dir = new File(new File(folder, INSTALL_DIR[0]), INSTALL_DIR[1]);
        File file = new File(new File(folder, INSTALL_FILE[0]), INSTALL_FILE[1]);
        if (!dir.isDirectory()) return "no folder " + dir;
        if (!file.isFile()) return "no file " + file;
        return null;
    }

    private boolean[] marks(ContentResolver cr, Uri tree, List<Doc> top, String shownPath) throws Stop {
        Doc game = find(top, INSTALL_DIR[0], true);
        Doc cache = find(top, INSTALL_FILE[0], true);
        boolean dat = game != null
                && find(children(cr, tree, game.id, shownPath + "/" + game.name), INSTALL_DIR[1], true) != null;
        boolean manifest = cache != null
                && find(children(cr, tree, cache.id, shownPath + "/" + cache.name), INSTALL_FILE[1], false) != null;
        return new boolean[] {dat, manifest};
    }

    /** Null when the picked folder is an install, else the sentence that says what is missing. */
    private String notInstall(ContentResolver cr, Uri tree, List<Doc> top, String name) throws Stop {
        boolean[] m = marks(cr, tree, top, name);
        if (m[0] && m[1]) return null;
        for (Doc d : top) {
            if (!d.dir) continue;
            boolean[] below = marks(cr, tree, children(cr, tree, d.id, name + "/" + d.name), name + "/" + d.name);
            if (below[0] && below[1]) return activity.getString(R.string.import_one_down, name, d.name);
        }
        return activity.getString(m[0] ? R.string.import_no_cache : R.string.import_no_game, name);
    }

    private void walk(ContentResolver cr, Uri tree, List<Doc> level, String prefix, List<Doc> files, List<Doc> dirs)
            throws Stop {
        for (Doc d : level) {
            if (prefix.isEmpty() && d.name.equals(PARTIAL)) continue;   // never the import's own folder
            d.path = prefix + d.name;
            if (d.dir) {
                dirs.add(d);
                walk(cr, tree, children(cr, tree, d.id, d.path), d.path + "/", files, dirs);
            } else {
                files.add(d);
            }
        }
    }

    // --- 4. The copy -------------------------------------------------------------

    private String size(long bytes) {
        return Formatter.formatShortFileSize(activity, bytes);
    }

    private void copy(ContentResolver cr, Uri tree, List<Doc> files, List<Doc> dirs, long total) throws Stop {
        final int count = files.size();
        post(() -> {
            activity.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            message.setText(R.string.import_copying);
            progress.setIndeterminate(false);
            progress.setProgress(0);
            progress.setVisibility(View.VISIBLE);
            progressText.setText(activity.getString(R.string.import_progress, 0, count, size(0), size(total)));
            progressText.setVisibility(View.VISIBLE);
        });
        try {
            deleteTree(partial.toPath());
        } catch (IOException e) {
            throw new Stop(activity.getString(R.string.import_clean_failed, partial.getPath(), e.toString()));
        }
        if (!partial.mkdirs()) {
            throw new Stop(activity.getString(R.string.import_write_failed, partial.getPath(), "the folder was not made"));
        }
        for (Doc d : dirs) {
            File f = new File(partial, d.path);
            if (!f.isDirectory() && !f.mkdirs()) {
                throw new Stop(activity.getString(R.string.import_write_failed, d.path, "the folder was not made"));
            }
        }
        final long t0 = System.nanoTime();
        long done = 0, shownAt = 0;
        byte[] buf = new byte[1 << 20];
        for (int i = 0; i < count; ++i) {
            done += copyOne(cr, tree, files.get(i), buf);
            long now = System.nanoTime();
            if (now - shownAt > 200_000_000L || i + 1 == count) {
                shownAt = now;
                final int n = i + 1;
                final long d = done;
                post(() -> {
                    progress.setProgress(total > 0 ? (int) (d * 1000 / total) : 1000);
                    progressText.setText(activity.getString(R.string.import_progress, n, count, size(d), size(total)));
                });
            }
        }
        Log.i(TAG, "copied " + count + " files, " + done + " bytes, in "
                + (System.nanoTime() - t0) / 1_000_000L + " ms");
    }

    private static boolean full(IOException e) {
        String m = String.valueOf(e.getMessage());
        return m.contains("ENOSPC") || m.contains("No space left");
    }

    /** One file: read through the provider, written and synced, its length checked. Returns its bytes. */
    private long copyOne(ContentResolver cr, Uri tree, Doc d, byte[] buf) throws Stop {
        Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, d.id);
        File out = new File(partial, d.path);
        InputStream in = null;
        FileOutputStream os = null;
        try {
            try {
                in = cr.openInputStream(uri);
            } catch (IOException e) {
                throw new Stop(activity.getString(R.string.import_read_failed, d.path, e.toString()));
            }
            if (in == null) {
                throw new Stop(activity.getString(R.string.import_read_failed, d.path, "the system gave no stream"));
            }
            try {
                os = new FileOutputStream(out);
            } catch (IOException e) {
                throw new Stop(activity.getString(R.string.import_write_failed, d.path, e.toString()));
            }
            long copied = 0;
            while (true) {
                int n;
                try {
                    n = in.read(buf);
                } catch (IOException e) {
                    throw new Stop(activity.getString(R.string.import_read_failed, d.path, e.toString()));
                }
                if (n < 0) break;
                try {
                    os.write(buf, 0, n);
                } catch (IOException e) {
                    throw writeStop(d, e);
                }
                copied += n;
            }
            try {
                os.getFD().sync();
                FileOutputStream closing = os;
                os = null;
                closing.close();
            } catch (IOException e) {
                throw writeStop(d, e);
            }
            try {
                InputStream closing = in;
                in = null;
                closing.close();
            } catch (IOException e) {
                throw new Stop(activity.getString(R.string.import_read_failed, d.path, e.toString()));
            }
            if (d.size >= 0 && copied != d.size) {
                throw new Stop(activity.getString(R.string.import_short_read, d.path, size(copied), size(d.size)));
            }
            return copied;
        } finally {
            // Only after a stop, which is the error the player reads: a close
            // that fails then is logged, not raised over it.
            closeAfterStop(os, d.path);
            closeAfterStop(in, d.path);
        }
    }

    private Stop writeStop(Doc d, IOException e) {
        if (full(e)) return new Stop(activity.getString(R.string.import_full, d.path));
        return new Stop(activity.getString(R.string.import_write_failed, d.path, e.toString()));
    }

    private static void closeAfterStop(java.io.Closeable c, String path) {
        if (c == null) return;
        try {
            c.close();
        } catch (IOException e) {
            Log.w(TAG, "after the stop, closing " + path + " failed too", e);
        }
    }

    // --- 5. Into place -----------------------------------------------------------

    /** What the move did beside the move itself, for the finished sentence. */
    private static final class Moved {
        String aside;                              // the folder the home's old entries went to, or null
        final List<String> carried = new ArrayList<>();   // the player's files copied into the new game/
    }

    /**
     * The player's own files in a game folder, which no install brings: the
     * save slots BISLPS00.DAT..BISLPS0F.DAT and the quicksaves
     * BISLPS10.DAT..BISLPS1F.DAT (docs/save-files.md 1, docs/quicksave-round.md;
     * the names as the game makes them, "BISLPS%02X.DAT", hook/snapshot.cpp),
     * and BOF3.CFG, the game's settings file (launcher/config.cpp
     * ConfigApplyGameCfg; its lines past the second are the game's own).
     */
    static boolean playersFile(String name) {
        return name.matches("BISLPS[01][0-9A-F][.]DAT") || name.equals("BOF3.CFG");
    }

    /**
     * The copy's entries moved into the home, game/ last, and nothing of the
     * home's deleted: an entry of the home with the name of one of the copy's
     * is first moved, whole, into before-import-<date>-<time> in the home. The
     * home's game/ goes there first of all: a home with no install may hold a
     * game/ with a DAT folder (and no cache), and that one must not meet a
     * cache/ moved in before the new game/. Then the player's files in the old
     * game/ (playersFile) that the new game/ has no file of that name for are
     * copied into it; a file of the picked install is never replaced, and the
     * old folder keeps its own.
     */
    private Moved moveIntoPlace() throws Stop {
        Path from = partial.toPath(), to = home.toPath();
        String[] names = partial.list();
        if (names == null) {
            throw new Stop(activity.getString(R.string.import_move_failed, "the copy's folder cannot be listed"));
        }
        Arrays.sort(names, (a, b) -> Boolean.compare(a.equals("game"), b.equals("game")));
        Moved moved = new Moved();
        Path aside = null;
        try {
            List<String> order = new ArrayList<>();
            order.add("game");
            for (String n : names) if (!n.equals("game")) order.add(n);
            for (String n : order) {
                Path old = to.resolve(n);
                if (!Files.exists(old, LinkOption.NOFOLLOW_LINKS)) continue;
                if (aside == null) {
                    String stamp = new java.text.SimpleDateFormat("yyyyMMdd-HHmmss", java.util.Locale.ROOT)
                            .format(new java.util.Date());
                    aside = to.resolve("before-import-" + stamp);
                    for (int i = 2; Files.exists(aside, LinkOption.NOFOLLOW_LINKS); ++i) {
                        aside = to.resolve("before-import-" + stamp + "-" + i);
                    }
                    Files.createDirectory(aside);
                    moved.aside = aside.getFileName().toString();
                }
                Files.move(old, aside.resolve(n), StandardCopyOption.ATOMIC_MOVE);
                Log.i(TAG, "moved the home's " + n + " aside to " + moved.aside);
            }
            for (String n : names) {
                Files.move(from.resolve(n), to.resolve(n), StandardCopyOption.ATOMIC_MOVE);
                Log.i(TAG, "moved " + n + " into the home");
            }
            Files.delete(from);
        } catch (IOException e) {
            Log.e(TAG, "the move into the home failed", e);
            throw new Stop(activity.getString(R.string.import_move_failed, e.toString()));
        }
        if (aside != null) {
            File oldGame = aside.resolve("game").toFile();
            String[] own = oldGame.list();
            if (own != null) {
                Arrays.sort(own);
                for (String n : own) {
                    File src = new File(oldGame, n);
                    File dst = new File(new File(home, "game"), n);
                    if (!playersFile(n) || !src.isFile() || dst.exists()) continue;
                    try {
                        Files.copy(src.toPath(), dst.toPath(), StandardCopyOption.COPY_ATTRIBUTES);
                    } catch (IOException e) {
                        Log.e(TAG, "copying the player's " + n + " into the new game folder failed", e);
                        throw new Stop(activity.getString(R.string.import_write_failed, "game/" + n, e.toString()));
                    }
                    moved.carried.add(n);
                    Log.i(TAG, "copied the player's " + n + " from " + moved.aside + "/game into the new game folder");
                }
            }
        }
        return moved;
    }

    /** Deletes a file or a folder and all in it, links not followed. Nothing there is not an error. */
    static void deleteTree(Path p) throws IOException {
        if (!Files.exists(p, LinkOption.NOFOLLOW_LINKS)) return;
        Files.walkFileTree(p, new SimpleFileVisitor<Path>() {
            @Override
            public FileVisitResult visitFile(Path f, BasicFileAttributes a) throws IOException {
                Files.delete(f);
                return FileVisitResult.CONTINUE;
            }

            @Override
            public FileVisitResult postVisitDirectory(Path dir, IOException e) throws IOException {
                if (e != null) throw e;
                Files.delete(dir);
                return FileVisitResult.CONTINUE;
            }
        });
    }
}
