// The save door (docs/android-save-door.md, "Our door, as built"; IDEAS I78;
// unit L2-s of docs/recomplauncher-round.md, seam 10 and call 7): the content
// provider through which RecompLauncher on Android backs up and restores the
// game's saves. Written from our own description of the protocol
// (docs/android-save-door.md sections 1, 2 and 5) and Android's API alone.
// Registered in the game's flavour only (src/game/AndroidManifest.xml), with
// the authority <application id>.recompsaves.
//
// What it serves: the sixteen save files of the game folder, <home>/game/
// BISLPS00.DAT .. BISLPS0F.DAT (upper-case hex, as the game writes them),
// and nothing else. Every path a caller gives is compared, whole, with the
// paths doorPath() makes; the file is then named from the slot's number, never
// from the caller's text. So "..", an absolute path, another folder, DAT/,
// BOF3.CFG, the quicksaves BISLPS10..1F, a .TMP file and a 17th name are never
// listed, read, written, moved or deleted.
//
// The protocol (description 1.3): call() with "info", "list", "move",
// "delete" on content://<authority>; openFile() with "r" for a save and "wt"
// (or "w") for its temporary name <path>.rl-part. A move renames the temporary
// file over the save in the same folder (rename(2): atomic, and it replaces).
//
// Who is answered: RecompLauncher alone, by the calling uid's packages and the
// package's signing certificate (Bof3xDoorCallers, one per build type: the
// release build holds RecompLauncher's pair only). Every entry point checks
// first and throws SecurityException to anyone else, adb's shell included.
//
// While the game's activity is started, writes, moves and deletes are refused
// and reads are allowed (DIV-NEW-l2s): SDL runs the game's thread only between
// the activity's onStart and onStop on Android 7 and later, and the game then
// may open or list its saves at any tick. Stopped, SDL holds the thread
// (DIV-0254), so no tick reads a save while the door changes one.
//
// Threads: every call comes on a binder thread of this process; none waits on
// the game. Changes to the folder are made one at a time (sChange).
package org.bof3x.app;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.content.pm.SigningInfo;
import android.database.Cursor;
import android.net.Uri;
import android.os.Binder;
import android.os.Build;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;

import java.io.File;
import java.io.FileNotFoundException;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Locale;

public final class Bof3xSaveDoor extends ContentProvider {
    static final String TAG = "bof3x-door";

    /** The temporary name's suffix (description 1.2). */
    static final String PART = ".rl-part";
    /** The game's save slots: BISLPS00.DAT .. BISLPS0F.DAT. */
    static final int SLOTS = 16;

    /** Set by Bof3xActivity: true from its onStart to its onStop. */
    private static volatile boolean sActivityStarted;
    /** One change of the folder at a time (a temporary file's open, a move, a delete). */
    private static final Object sChange = new Object();

    /** Bof3xActivity's onStart (true, before SDL resumes the game) and onStop (false, after SDL pauses it). */
    static void activityStarted(boolean started) {
        sActivityStarted = started;
        Log.i(TAG, "the game's activity is " + (started ? "started: the door refuses changes" : "stopped: the door takes changes"));
    }

    // --- The layout -----------------------------------------------------------

    /** The save file of a slot (0..15) in the game folder: the name the game writes. */
    static String saveName(int slot) {
        return String.format(Locale.ROOT, "BISLPS0%X.DAT", slot);
    }

    /**
     * The layout: a slot's path in the protocol, "<folder>/<name>". This is
     * the one function that decides it; the number of places, the list, and
     * the check of every path a caller gives all follow from it.
     *
     * Layout A (built): one place, folder 0, which lists the save files that
     * exist. Layout B (description section 3, for one copy shared with the
     * PC; not built): sixteen places of one file each, which is this line
     * alone made {@code return slot + "/" + saveName(slot);}.
     */
    static String doorPath(int slot) {
        return "0/" + saveName(slot);
    }

    /** The number of places: the highest folder number doorPath gives, plus one. */
    static int places() {
        int most = -1;
        for (int slot = 0; slot < SLOTS; slot++) {
            String p = doorPath(slot);
            most = Math.max(most, Integer.parseInt(p.substring(0, p.indexOf('/'))));
        }
        return most + 1;
    }

    /** The slot whose path is exactly this, or -1. */
    static int slotOf(String path) {
        if (path == null) return -1;
        for (int slot = 0; slot < SLOTS; slot++) {
            if (doorPath(slot).equals(path)) return slot;
        }
        return -1;
    }

    /** The slot whose temporary path is exactly this ("<path>.rl-part"), or -1. */
    static int slotOfPart(String path) {
        if (path == null || !path.endsWith(PART)) return -1;
        return slotOf(path.substring(0, path.length() - PART.length()));
    }

    /**
     * A file URI's path in the protocol, or null. The URI must be
     * content://<our authority>/<path> with no query and no fragment, and its
     * path must be written plainly: every character of a served path is one
     * Uri.encode leaves as it is (letters, digits, '.', '-', '/'), so the
     * encoded path of a served URI is the path itself. Anything encoded, a
     * doubled '/', or a trailing '/' then matches no served path.
     */
    private String pathOf(Uri uri) {
        if (uri == null || !"content".equals(uri.getScheme())) return null;
        String authority = getContext().getPackageName() + ".recompsaves";
        if (!authority.equals(uri.getEncodedAuthority())) return null;
        if (uri.getEncodedQuery() != null || uri.getEncodedFragment() != null) return null;
        String path = uri.getEncodedPath();
        if (path == null || !path.startsWith("/")) return null;
        return path.substring(1);
    }

    // --- The game folder --------------------------------------------------------

    /**
     * The game folder: <home>/game, the home being the app's external files
     * folder (src/common/home.cpp AndroidHome; the start runs the game there,
     * src/hook/android_start.cpp step 7). Null when the system gives no
     * external files folder (the storage is not available).
     */
    private File gameDir() {
        File home = getContext().getExternalFilesDir(null);
        return home == null ? null : new File(home, "game");
    }

    // --- The caller -------------------------------------------------------------

    /** Throws SecurityException unless the binder's caller is an accepted package with its certificate. */
    private void admit() {
        int uid = Binder.getCallingUid();
        PackageManager pm = getContext().getPackageManager();
        String[] packages = pm.getPackagesForUid(uid);
        if (packages != null) {
            for (String pkg : packages) {
                for (String[] pair : Bof3xDoorCallers.PAIRS) {
                    if (pair[0].equals(pkg) && signedBy(pm, pkg, pair[1])) return;
                }
            }
        }
        Log.w(TAG, "refused: uid " + uid + " is not RecompLauncher");
        throw new SecurityException("This save door answers RecompLauncher only.");
    }

    /**
     * Whether the package is signed now by exactly one certificate whose
     * SHA-256 is the digest (lower-case hex). API 28 and later: the signers of
     * the APK's contents (SigningInfo.getApkContentsSigners), which are the
     * current signers whatever the rotation history. API 26 and 27:
     * PackageInfo.signatures, the only road there.
     */
    @SuppressWarnings("deprecation")
    private static boolean signedBy(PackageManager pm, String pkg, String digest) {
        Signature[] signers;
        try {
            if (Build.VERSION.SDK_INT >= 28 /* Android 9 */) {
                PackageInfo info = pm.getPackageInfo(pkg, PackageManager.GET_SIGNING_CERTIFICATES);
                SigningInfo si = info.signingInfo;
                signers = si == null ? null : si.getApkContentsSigners();
            } else {
                // The signatures of every signer of the APK. The old flaw of
                // this road (a certificate chain not checked, "Fake ID") was
                // closed in Android 4.4; this branch runs on 8.0 and 8.1 only.
                PackageInfo info = pm.getPackageInfo(pkg, PackageManager.GET_SIGNATURES);
                signers = info.signatures;
            }
        } catch (PackageManager.NameNotFoundException e) {
            return false;
        }
        return signers != null && signers.length == 1 && digest.equals(sha256(signers[0].toByteArray()));
    }

    static String sha256(byte[] bytes) {
        MessageDigest md;
        try {
            md = MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException e) {
            throw new IllegalStateException("the system has no SHA-256", e);
        }
        StringBuilder hex = new StringBuilder(64);
        for (byte b : md.digest(bytes)) hex.append(String.format(Locale.ROOT, "%02x", b & 0xFF));
        return hex.toString();
    }

    // --- The calls ----------------------------------------------------------------

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Bundle call(String method, String arg, Bundle extras) {
        admit();
        if (method == null) throw new IllegalArgumentException("The save door has no method of no name.");
        switch (method) {
            case "info": {
                Bundle out = new Bundle();
                out.putInt("places", places());
                return out;
            }
            case "list":
                return list();
            case "move":
                return move(arg, extras == null ? null : extras.getString("to"));
            case "delete":
                return delete(arg);
            default:
                throw new IllegalArgumentException("The save door has no method " + method + ".");
        }
    }

    /**
     * Every save file that exists, in slot order, as three arrays of one
     * length (description 1.3). No game folder (no install yet): three empty
     * arrays. A folder that cannot be listed, or no storage: "error", never an
     * empty list, so that an empty copy is never taken for the saves.
     */
    private Bundle list() {
        Bundle out = new Bundle();
        File game = gameDir();
        if (game == null) {
            out.putString("error", "The device storage is not available, so the game's saves cannot be read.");
            return out;
        }
        ArrayList<String> files = new ArrayList<>();
        ArrayList<Long> sizes = new ArrayList<>();
        ArrayList<Long> times = new ArrayList<>();
        if (game.exists()) {
            if (!game.isDirectory() || game.list() == null) {
                out.putString("error", "The game's folder cannot be read, so the game's saves cannot be read.");
                return out;
            }
            for (int slot = 0; slot < SLOTS; slot++) {
                File f = new File(game, saveName(slot));
                if (!f.isFile()) continue;
                files.add(doorPath(slot));
                sizes.add(f.length());
                times.add(f.lastModified());
            }
        }
        long[] s = new long[sizes.size()];
        long[] t = new long[times.size()];
        for (int i = 0; i < s.length; i++) {
            s[i] = sizes.get(i);
            t[i] = times.get(i);
        }
        out.putStringArray("files", files.toArray(new String[0]));
        out.putLongArray("sizes", s);
        out.putLongArray("times", t);
        return out;
    }

    private static Bundle answer(boolean ok, String why) {
        Bundle out = new Bundle();
        out.putBoolean("ok", ok);
        if (why != null) {
            out.putString("why", why);   // ours: the launcher reads "ok" alone (description 1.1, "No version")
            Log.w(TAG, why);
        }
        return out;
    }

    /** The game folder for a change, or the reason there is none. */
    private String changeRefused(File game) {
        if (sActivityStarted) return "The game is open. Close the game, then try again.";
        if (game == null) return "The device storage is not available.";
        if (!game.isDirectory()) return "The game is not installed in the app yet.";
        return null;
    }

    /** The temporary file of a save renamed over the save. */
    private Bundle move(String from, String to) {
        int slot = slotOfPart(from);
        if (slot < 0 || slotOf(to) != slot) return answer(false, "move refused: the paths are not a save's temporary name and its save");
        synchronized (sChange) {
            File game = gameDir();
            String why = changeRefused(game);
            if (why != null) return answer(false, "move refused: " + why);
            File part = new File(game, saveName(slot) + PART);
            File save = new File(game, saveName(slot));
            if (!part.isFile()) return answer(false, "move refused: no temporary file for " + saveName(slot));
            try {
                Os.rename(part.getPath(), save.getPath());
            } catch (ErrnoException e) {
                return answer(false, "move failed: " + saveName(slot) + ": " + e.getMessage());
            }
            Log.i(TAG, "moved the restored " + saveName(slot) + " into place (" + save.length() + " bytes)");
            return answer(true, null);
        }
    }

    /** A save deleted. */
    private Bundle delete(String path) {
        int slot = slotOf(path);
        if (slot < 0) return answer(false, "delete refused: the path is not a save");
        synchronized (sChange) {
            File game = gameDir();
            String why = changeRefused(game);
            if (why != null) return answer(false, "delete refused: " + why);
            File save = new File(game, saveName(slot));
            if (!save.isFile()) return answer(false, "delete refused: there is no " + saveName(slot));
            if (!save.delete()) return answer(false, "delete failed: " + saveName(slot));
            Log.i(TAG, "deleted " + saveName(slot));
            return answer(true, null);
        }
    }

    /**
     * A save's bytes ("r"), or its temporary file to write ("wt", or "w": the
     * file is always made new and empty). ContentResolver.openInputStream and
     * openOutputStream reach this through ContentProvider's default
     * openTypedAssetFile and openAssetFile.
     */
    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        admit();
        String path = pathOf(uri);
        if ("r".equals(mode)) {
            int slot = slotOf(path);
            if (slot < 0) throw new FileNotFoundException("The save door does not serve " + uri + ".");
            File game = gameDir();
            if (game == null) throw new FileNotFoundException("The device storage is not available.");
            File save = new File(game, saveName(slot));
            if (!save.isFile()) throw new FileNotFoundException("There is no " + saveName(slot) + ".");
            return ParcelFileDescriptor.open(save, ParcelFileDescriptor.MODE_READ_ONLY);
        }
        if ("wt".equals(mode) || "w".equals(mode)) {
            int slot = slotOfPart(path);
            if (slot < 0) throw new FileNotFoundException("The save door does not take " + uri + ".");
            synchronized (sChange) {
                File game = gameDir();
                String why = changeRefused(game);
                if (why != null) {
                    Log.w(TAG, "write refused: " + why);
                    throw new FileNotFoundException(why);
                }
                File part = new File(game, saveName(slot) + PART);
                return ParcelFileDescriptor.open(part, ParcelFileDescriptor.MODE_WRITE_ONLY
                        | ParcelFileDescriptor.MODE_CREATE | ParcelFileDescriptor.MODE_TRUNCATE);
            }
        }
        throw new FileNotFoundException("The save door does not open a file in mode " + mode + ".");
    }

    // --- What the protocol never calls (description 1.3): refused ------------------

    private static UnsupportedOperationException notServed(String what) {
        return new UnsupportedOperationException("The save door answers call and openFile only, not " + what + ".");
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) {
        admit();
        throw notServed("query");
    }

    @Override
    public String getType(Uri uri) {
        admit();
        throw notServed("getType");
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        admit();
        throw notServed("insert");
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        admit();
        throw notServed("delete");
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        admit();
        throw notServed("update");
    }
}
