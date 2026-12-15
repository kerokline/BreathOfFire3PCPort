// The foreground service while the install is made from a disc file
// (docs/android-install-round.md, seam 7; unit I1-u). It does no work of its
// own: the copy and the importer's commands run on the import screen's
// worker thread (Bof3xDiscRoad) and in the setup process (Bof3xSetup). It is
// there so that Android keeps the two processes while the player uses another
// app or the screen is off:
//
//   - The game's process runs a foreground service, so it is not a cached
//     process: it is not frozen (the cached apps freezer, Android 11 and
//     later) and it is among the last that the system ends for memory.
//   - The setup process is bound by it (Bof3xSetup, BIND_AUTO_CREATE), and a
//     bound service gets the importance of its client.
//   - A partial wake lock keeps the processor on while the screen is off.
//
// The type is dataSync (Android 14 and later need a declared type; the work
// is a copy and a build of files on the device, which is dataSync's kind of
// work). Its notification shows the step and the progress. The notification
// permission (Android 13 and later, POST_NOTIFICATIONS) is asked once and is
// not needed: without it the service runs the same and Android shows no
// notification (the app is still in the system's list of active apps).
//
// Started by begin() when the work starts and stopped by end() when it ends.
// The process can end with it running (the player or the system ends the
// app): then the service ends with the process, and the next start says that
// the install did not finish (Bof3xDiscRoad.recover).
package org.bof3x.app;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;
import android.util.Log;

import org.bof3x.tmp.R;

public final class Bof3xWork extends Service {
    static final String TAG = "bof3x-work";
    static final String CHANNEL = "install";
    static final int NOTIFICATION = 0x4235;
    /** The wake lock's limit: longer than any setup measured (about 2 to 4 minutes in the emulator). */
    static final long WAKE_LIMIT_MS = 60L * 60 * 1000;

    /** The text and the progress shown; read by onStartCommand and update(). Guarded by the class. */
    private static String sText = "";
    private static int sProgress = -1;   // per thousand; -1: no bar, -2: a bar that moves with no value
    private static boolean sRunning;
    private static PowerManager.WakeLock sWake;

    /** Starts the service with its first text. UI thread or worker. */
    static void begin(Context c, String text) {
        synchronized (Bof3xWork.class) {
            sText = text;
            sProgress = -2;
            sRunning = true;
        }
        Context app = c.getApplicationContext();
        Intent i = new Intent(app, Bof3xWork.class);
        try {
            if (Build.VERSION.SDK_INT >= 26) app.startForegroundService(i);
            else app.startService(i);
        } catch (RuntimeException e) {
            // Android 12 and later refuse a start from the background; the work
            // starts from the screen, so this is a failure to log, not to stop on.
            Log.e(TAG, "the foreground service did not start", e);
        }
    }

    /** The text and the progress (per thousand; -1 none, -2 a bar with no value). Any thread. */
    static void update(Context c, String text, int progress) {
        synchronized (Bof3xWork.class) {
            if (!sRunning) return;
            sText = text;
            sProgress = progress;
        }
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        if (nm != null) {
            try {
                nm.notify(NOTIFICATION, build(c.getApplicationContext()));
            } catch (RuntimeException e) {
                Log.w(TAG, "the notification was not updated", e);
            }
        }
    }

    /** Stops the service and removes its notification. Any thread. */
    static void end(Context c) {
        synchronized (Bof3xWork.class) {
            if (!sRunning) return;
            sRunning = false;
        }
        Context app = c.getApplicationContext();
        app.stopService(new Intent(app, Bof3xWork.class));
    }

    private static void channel(Context c) {
        if (Build.VERSION.SDK_INT < 26) return;
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        if (nm == null || nm.getNotificationChannel(CHANNEL) != null) return;
        NotificationChannel ch = new NotificationChannel(CHANNEL, c.getString(R.string.work_channel),
                NotificationManager.IMPORTANCE_LOW);
        ch.setShowBadge(false);
        nm.createNotificationChannel(ch);
    }

    private static Notification build(Context c) {
        String text;
        int progress;
        synchronized (Bof3xWork.class) {
            text = sText;
            progress = sProgress;
        }
        channel(c);
        Intent open = new Intent(c, Bof3xActivity.class);
        open.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        PendingIntent pi = PendingIntent.getActivity(c, 0, open,
                PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(c, CHANNEL)
                : new Notification.Builder(c);
        b.setSmallIcon(android.R.drawable.stat_sys_download)
                .setContentTitle(c.getString(R.string.work_title))
                .setContentText(text)
                .setStyle(new Notification.BigTextStyle().bigText(text))
                .setContentIntent(pi)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .setShowWhen(false);
        if (progress >= 0) b.setProgress(1000, progress, false);
        else if (progress == -2) b.setProgress(0, 0, true);
        if (Build.VERSION.SDK_INT >= 31) b.setForegroundServiceBehavior(Notification.FOREGROUND_SERVICE_IMMEDIATE);
        return b.build();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        boolean running;
        synchronized (Bof3xWork.class) {
            running = sRunning;
        }
        if (!running) {
            // Started again by the system after the process ended (it is not
            // sticky, so this is a start that came after end()): nothing to show.
            stopSelf();
            return START_NOT_STICKY;
        }
        Notification n = build(this);
        try {
            if (Build.VERSION.SDK_INT >= 29) {
                startForeground(NOTIFICATION, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
            } else {
                startForeground(NOTIFICATION, n);
            }
        } catch (RuntimeException e) {
            // Android 12 and later: ForegroundServiceStartNotAllowedException;
            // Android 15: a dataSync service past its time limit. The work goes
            // on as a process in the background, as with no service.
            Log.e(TAG, "startForeground was refused", e);
        }
        synchronized (Bof3xWork.class) {
            if (sWake == null) {
                PowerManager pm = getSystemService(PowerManager.class);
                if (pm != null) {
                    sWake = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "bof3x:install");
                    sWake.setReferenceCounted(false);
                    sWake.acquire(WAKE_LIMIT_MS);
                }
            }
        }
        Log.i(TAG, "the foreground service runs (" + text() + ")");
        return START_NOT_STICKY;
    }

    private static String text() {
        synchronized (Bof3xWork.class) {
            return sText;
        }
    }

    /** Android 15: a dataSync service's daily time is used up. The work goes on without the service. */
    @Override
    public void onTimeout(int startId, int fgsType) {
        Log.w(TAG, "the system ended the foreground service's time (type " + fgsType + ")");
        stopSelf();
    }

    @Override
    public void onDestroy() {
        synchronized (Bof3xWork.class) {
            if (sWake != null) {
                if (sWake.isHeld()) sWake.release();
                sWake = null;
            }
        }
        Log.i(TAG, "the foreground service ends");
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
