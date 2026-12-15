// The disc the player picks, made into files the importer can open by path
// (docs/android-install-round.md, seams 3 and 4; wave I0's finding 8.4: the
// picked file's descriptor cannot be opened as a path on API 26 and 35, nor
// any other app's document on any level, so the file is copied into the home
// first). No screen and no text of its own: each refusal is an id (Why), and
// the screen that uses this class (the import screen's second road) writes
// the sentences.
//
// The road, each step on a worker thread but the intent:
//   1. pickIntent(): Android's file picker for one or more files
//      (ACTION_OPEN_DOCUMENT, CATEGORY_OPENABLE, type */*, no MIME filter,
//      EXTRA_ALLOW_MULTIPLE so that a .cue can come with its .bin). No
//      permission in the manifest, and no grant is persisted: the copy is
//      deleted after the setup and the disc asked for again (call 4).
//   2. picked(): the picker's answer, each URI with its display name and size
//      (OpenableColumns; a null name and an unknown size are kept as such).
//   3. plan(): what was picked, by the names and by the .cue's text, before
//      any byte of a disc is read: one disc, or a refusal by id.
//   4. checkSpace(): the home's usable space against the picked sizes plus
//      the setup's need, which the caller passes.
//   5. copy(): every file's first bytes read through its descriptor first
//      (sequentially, so a pipe serves), checked, and only then each copied
//      into SCRATCH under its display name as NAME.part, synced, its length
//      checked, renamed. The path to give the importer comes back.
//   6. delete(): after the setup; cleanAtStart() at the next start when the
//      process ended with the folder there.
//
// The kind of a file is decided as the importer decides it, and this class is
// only a cheap first refusal before a copy: tools/player_sources.py identify
// (a CHD by the extension or the magic "MComprHD", tools/chd.py is_chd; a
// .zip by the extension or "PK\3\4"; then .cue, .bin, .iso, .chd as a disc),
// tools/psx_disc.py Disc (a .cue's first FILE "..." BINARY line, the file it
// names beside it; raw 2,352-byte sectors when sector 16 starts with the CD
// sync, else 2,048-byte sectors; "CD001" at byte 1 of sector 16's user data).
// The importer's own identify on the copied file stays the judge of which
// disc it is.
package org.bof3x.app;

import android.content.ClipData;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.util.Log;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.FileVisitResult;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.Path;
import java.nio.file.SimpleFileVisitor;
import java.nio.file.attribute.BasicFileAttributes;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public final class Bof3xDisc {
    static final String TAG = "bof3x-disc";
    /**
     * The copy's folder in the home, beside the folder import's .bof3x-import
     * (Bof3xImport.PARTIAL). It holds the picked disc from the copy to the
     * end of the setup and nothing else; a start that finds it deletes it.
     */
    public static final String SCRATCH = ".bof3x-disc";
    /** The suffix of a file while it is copied; renamed off when its copy is whole. */
    public static final String PART = ".part";
    /** startActivityForResult's code for the file picker (16 bits; the folder picker's is 0x4233). */
    public static final int PICK_REQUEST = 0x4234;

    /** What the copy reads of every file before it writes any (enough for sector 16 of a raw image). */
    static final int HEAD = 64 << 10;
    /** The largest .cue read: a .cue is a few lines of text. */
    static final int CUE_MAX = 64 << 10;
    /** How often, in bytes, a copy of a file of unknown size asks the space again. */
    static final long SPACE_STEP = 64L << 20;

    // tools/psx_disc.py: RAW, USER, USER_OFF, SYNC; tools/chd.py MAGIC.
    static final int RAW = 2352, USER = 2048, USER_OFF = 24;
    static final byte[] SYNC = {0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0};
    static final byte[] CHD_MAGIC = "MComprHD".getBytes(StandardCharsets.US_ASCII);
    static final byte[] ZIP_MAGIC = {'P', 'K', 3, 4};
    static final byte[] CD001 = "CD001".getBytes(StandardCharsets.US_ASCII);
    /** tools/psx_disc.py and player_sources.py identify_disc: the data track a .cue names. */
    static final Pattern CUE_DATA = Pattern.compile("FILE\\s+\"([^\"]+)\"\\s+BINARY", Pattern.CASE_INSENSITIVE);
    /** tools/loc_build.py scan_discs: every file a .cue names (its other tracks too). */
    static final Pattern CUE_ANY = Pattern.compile("FILE\\s+\"([^\"]+)\"", Pattern.CASE_INSENSITIVE);

    private Bof3xDisc() {
    }

    // --- The ids ---------------------------------------------------------------

    /** Why a pick is refused or a copy stopped. The screen writes one sentence for each. */
    public enum Why {
        /** The picker gave no file. */
        NOTHING_PICKED,
        /** Two picked files have one name (letter case not counted), or one is another's name with ".part". */
        SAME_NAME,
        /** A file of a pick of more than one file has no name, so it cannot be put with the others. */
        NO_NAME,
        /** More than one disc in the pick: two .cue files, a .chd and a .bin, two images. */
        TWO_DISCS,
        /** One disc and a file that is not part of it (a text file, a .bin the .cue does not name with another disc's). */
        EXTRA_FILE,
        /** A .cue with no line FILE "name" BINARY: the importer finds no data track in it. */
        CUE_NO_TRACK,
        /** The .cue names its data track by a path the device cannot follow: absolute, with "\" or "..". */
        CUE_PATH,
        /** A .cue whose data track (the first FILE line) is not among the picked files. */
        CUE_ALONE,
        /** A file of the pick holds no bytes. */
        EMPTY,
        /** A file is no disc image the importer reads: no CHD or .zip magic, no CD file system at sector 16. */
        NOT_A_DISC,
        /** Not enough free space in the home for the copy and the setup. Stop.need and Stop.free hold the numbers. */
        NO_SPACE,
        /** The system gave no access to a picked file, or took it away during the copy. */
        ACCESS_LOST,
        /** A picked file could not be opened or read. */
        READ_FAILED,
        /** The copy could not be written into the home (not for a full disk: DISK_FULL). */
        WRITE_FAILED,
        /** The device's storage became full during the copy. */
        DISK_FULL,
        /** A file's copy holds another number of bytes than the size the system gave for it. */
        LENGTH_DIFFERS,
        /** The caller's cancel flag was set. */
        CANCELLED,
        /** The scratch folder of an earlier copy could not be deleted. */
        CLEAN_FAILED,
    }

    /** A refusal or a stop, with its id. The message is for the log, never for the player. */
    public static final class Stop extends Exception {
        private static final long serialVersionUID = 1L;
        public final Why why;
        /** The display name of the file it is about, or null. */
        public final String file;
        /** For NO_SPACE: the bytes needed and the bytes usable; -1 otherwise. */
        public final long need, free;

        Stop(Why why, String file, String detail) {
            this(why, file, detail, -1, -1);
        }

        Stop(Why why, String file, String detail, long need, long free) {
            super(why + (file != null ? " [" + file + "]" : "") + (detail != null ? ": " + detail : ""));
            this.why = why;
            this.file = file;
            this.need = need;
            this.free = free;
        }
    }

    // --- 1. The pick -------------------------------------------------------------

    /** The file picker's intent; start it with startActivityForResult (PICK_REQUEST). UI thread. */
    public static Intent pickIntent() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        // No EXTRA_MIME_TYPES: Android gives .cue, .chd and .bin the type
        // application/octet-stream, and a filter greys them (I0, 8.4).
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        return i;
    }

    /** One picked file. */
    public static final class Picked {
        public final Uri uri;
        /** OpenableColumns.DISPLAY_NAME, or null when the system gives none. */
        public final String name;
        /** OpenableColumns.SIZE in bytes, or -1 when the system gives none. */
        public final long size;

        Picked(Uri uri, String name, long size) {
            this.uri = uri;
            this.name = name;
            this.size = size;
        }

        @Override
        public String toString() {
            return name + " (" + size + " bytes, " + uri + ")";
        }
    }

    /**
     * The picker's answer as a list (empty when the player picked nothing or
     * backed out): each URI once, in the picker's order, with its name and size
     * as the system gives them. Worker thread (a provider is asked).
     */
    public static List<Picked> picked(ContentResolver cr, int resultCode, Intent data) {
        List<Picked> out = new ArrayList<>();
        if (resultCode != android.app.Activity.RESULT_OK || data == null) return out;
        Set<Uri> uris = new LinkedHashSet<>();
        ClipData clip = data.getClipData();
        if (clip != null) {
            for (int i = 0; i < clip.getItemCount(); ++i) {
                Uri u = clip.getItemAt(i).getUri();
                if (u != null) uris.add(u);
            }
        }
        if (data.getData() != null) uris.add(data.getData());
        for (Uri u : uris) out.add(describe(cr, u));
        return out;
    }

    /** One URI's name and size (OpenableColumns), each null or -1 when the system gives none. Worker thread. */
    public static Picked describe(ContentResolver cr, Uri u) {
        String name = null;
        long size = -1;
        try (Cursor c = cr.query(u, new String[] {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE},
                null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int n = c.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                int s = c.getColumnIndex(OpenableColumns.SIZE);
                if (n >= 0 && !c.isNull(n)) name = c.getString(n);
                if (s >= 0 && !c.isNull(s)) size = c.getLong(s);
            }
        } catch (RuntimeException e) {   // a provider's failure: SecurityException, IllegalArgumentException
            Log.w(TAG, "no name or size for " + u + ": " + e);
        }
        if (size < -1) size = -1;
        return new Picked(u, safeName(name), size);
    }

    /**
     * The name a picked file is copied under: the display name with '/', '\'
     * and control characters made '_' (a display name is one name; the system
     * should give none of them). Null for no name, "." or "..".
     */
    static String safeName(String name) {
        if (name == null) return null;
        StringBuilder b = new StringBuilder(name.length());
        for (int i = 0; i < name.length(); ++i) {
            char ch = name.charAt(i);
            b.append(ch == '/' || ch == '\\' || ch < 0x20 || ch == 0x7f ? '_' : ch);
        }
        String s = b.toString();
        if (s.isEmpty() || s.equals(".") || s.equals("..")) return null;
        // A name the file system takes: at most 255 bytes of UTF-8 with ".part" on it.
        while (s.getBytes(StandardCharsets.UTF_8).length > 255 - PART.length()) {
            s = s.substring(0, s.length() - 1);
        }
        return s;
    }

    // --- 2. What was picked --------------------------------------------------------

    /** What a file is to the importer. */
    public enum Kind {
        /** A CHD (tools/chd.py). */
        CHD,
        /** A .zip of a disc (player_sources.py unpack_zip). */
        ZIP,
        /** A .cue: the disc is its data track. */
        CUE,
        /** A disc image of raw 2,352-byte sectors (.bin; an .iso of that layout too). */
        RAW,
        /** A disc image of 2,048-byte sectors (.iso). */
        COOKED,
        /** Not known before its first bytes are read: a .bin or .iso, or a name with another extension. */
        UNREAD,
    }

    /** One file to copy. */
    public static final class Entry {
        public final Picked picked;
        /** The path in SCRATCH it is copied to, '/' between names; null until the first bytes name it (no name). */
        String target;
        /** By the name; RAW or COOKED (or CHD, ZIP) once the first bytes are read. */
        Kind kind;
        /** The .cue's bytes, read in plan(): written from memory, so it is read once. */
        byte[] cueBytes;
        /** The disc's own file (the one the importer is given, or the data track a .cue names). */
        final boolean data;

        Entry(Picked p, String target, Kind kind, boolean data) {
            this.picked = p;
            this.target = target;
            this.kind = kind;
            this.data = data;
        }

        public String target() {
            return target;
        }

        public Kind kind() {
            return kind;
        }
    }

    /** One disc: what is copied, what is left (a .cue's other tracks), and which file the importer is given. */
    public static final class Plan {
        /** Copied, in this order. The .cue, when there is one, is last. */
        public final List<Entry> copy = new ArrayList<>();
        /** Picked and not copied: a .cue's other tracks, which the build does not read. */
        public final List<Picked> skipped = new ArrayList<>();
        /** The entry whose path is given to the importer: the .cue, or the one image. */
        Entry source;
        /** The sum of the known sizes of the files copied. */
        public long bytes;
        /** True when a file copied has no size from the system: its bytes are not in `bytes`. */
        public boolean sizeUnknown;

        public Entry source() {
            return source;
        }
    }

    private static String ext(String name) {
        if (name == null) return "";
        int dot = name.lastIndexOf('.');
        return dot < 0 ? "" : name.substring(dot).toLowerCase(Locale.ROOT);
    }

    /**
     * What was picked, from the names and the .cue's text alone: one disc, as
     * the plan of its copy, or a Stop with the refusal's id. The .cue is read
     * here (it is small) and its bytes kept for the copy; no other file is
     * opened. Worker thread.
     *
     * The rule: a .cue's data track is its first FILE "name" BINARY line (the
     * importer's), and it must be among the picked files, by name with letter
     * case and all, or else by the one picked name that differs only in case;
     * it is copied under the .cue's spelling, so the importer, which joins the
     * .cue's folder and that name, finds it on any file system. A name with
     * '/' is a folder below the .cue's and is made in the copy; an absolute
     * path, a '\' or a ".." is refused (CUE_PATH). Files the .cue names on its
     * other FILE lines (a PAL disc's audio tracks) may be picked too and are
     * not copied. Each of .cue, .chd, .zip and a .bin or .iso that no .cue
     * names is one disc; any other name is one disc when it is alone (its
     * first bytes decide) and an extra file beside a disc.
     */
    public static Plan plan(ContentResolver cr, List<Picked> picks) throws Stop {
        if (picks == null || picks.isEmpty()) throw new Stop(Why.NOTHING_PICKED, null, null);
        if (picks.size() > 1) {
            Map<String, String> seen = new HashMap<>();
            for (Picked p : picks) {
                if (p.name == null) throw new Stop(Why.NO_NAME, null, p.uri.toString());
                String low = p.name.toLowerCase(Locale.ROOT);
                if (seen.put(low, p.name) != null) throw new Stop(Why.SAME_NAME, p.name, "picked twice");
            }
            for (String low : seen.keySet()) {
                if (seen.containsKey(low + PART)) throw new Stop(Why.SAME_NAME, seen.get(low + PART), "a .part name");
            }
        }
        List<Picked> cues = new ArrayList<>(), discs = new ArrayList<>(), images = new ArrayList<>(),
                other = new ArrayList<>();
        for (Picked p : picks) {
            String e = ext(p.name);
            if (e.equals(".cue")) cues.add(p);
            else if (e.equals(".chd") || e.equals(".zip")) discs.add(p);
            else if (e.equals(".bin") || e.equals(".iso")) images.add(p);
            else other.add(p);
        }
        Plan plan = new Plan();
        Set<Picked> claimed = new HashSet<>();
        if (!cues.isEmpty()) {
            if (cues.size() > 1) throw new Stop(Why.TWO_DISCS, cues.get(1).name, cues.size() + " .cue files");
            Picked cue = cues.get(0);
            byte[] text = readCue(cr, cue);
            String s = new String(text, StandardCharsets.UTF_8);   // the device's Python reads it as UTF-8
            Matcher m = CUE_DATA.matcher(s);
            if (!m.find()) throw new Stop(Why.CUE_NO_TRACK, cue.name, null);
            String named = m.group(1);
            String[] parts = cuePath(cue.name, named);
            String base = parts[parts.length - 1];
            Picked track = byName(picks, base);
            if (track == null || track == cue) {
                throw new Stop(Why.CUE_ALONE, cue.name, "it names \"" + named + "\", which is not picked");
            }
            claimed.add(cue);
            claimed.add(track);
            if (track.size == 0) throw new Stop(Why.EMPTY, track.name, null);
            Entry t = new Entry(track, named, Kind.UNREAD, true);
            if (!track.name.equals(base)) {
                Log.i(TAG, "the .cue names \"" + base + "\"; the picked \"" + track.name
                        + "\" differs in letter case alone and is copied under the .cue's name");
            }
            plan.copy.add(t);
            // The other tracks: picked or not, never copied.
            Matcher all = CUE_ANY.matcher(s);
            while (all.find()) {
                String n = all.group(1);
                String b = n.substring(Math.max(n.lastIndexOf('/'), n.lastIndexOf('\\')) + 1);
                Picked p = byName(picks, b);
                if (p != null && !claimed.contains(p)) {
                    claimed.add(p);
                    plan.skipped.add(p);
                }
            }
            Entry c = new Entry(cue, cue.name, Kind.CUE, false);
            c.cueBytes = text;
            plan.copy.add(c);
            plan.source = c;
        }
        // Every picked file now is claimed by the .cue, or a disc, or extra.
        List<Picked> rest = new ArrayList<>();
        for (Picked p : picks) if (!claimed.contains(p)) rest.add(p);
        int discCount = (plan.source != null ? 1 : 0);
        for (Picked p : rest) if (discs.contains(p) || images.contains(p)) ++discCount;
        if (discCount > 1) {
            Picked second = null;
            for (Picked p : rest) if (discs.contains(p) || images.contains(p)) second = p;
            throw new Stop(Why.TWO_DISCS, second == null ? null : second.name, discCount + " discs");
        }
        if (discCount == 1) {
            for (Picked p : rest) {
                if (other.contains(p)) throw new Stop(Why.EXTRA_FILE, p.name, null);
            }
        } else if (rest.size() > 1) {
            throw new Stop(Why.EXTRA_FILE, rest.get(1).name, rest.size() + " files of no disc's name");
        }
        if (plan.source == null) {
            Picked p = rest.get(0);
            if (p.size == 0) throw new Stop(Why.EMPTY, p.name, null);
            String e = ext(p.name);
            Kind k = e.equals(".chd") ? Kind.CHD : e.equals(".zip") ? Kind.ZIP : Kind.UNREAD;
            Entry d = new Entry(p, p.name, k, true);   // a null name is named by its first bytes
            plan.copy.add(d);
            plan.source = d;
        }
        for (Entry e : plan.copy) {
            if (e.picked.size < 0) plan.sizeUnknown = true;
            else plan.bytes += e.picked.size;
        }
        return plan;
    }

    /** The picked file of this name with case and all, else the one whose name differs in case alone, else null. */
    private static Picked byName(List<Picked> picks, String name) {
        Picked fold = null;
        int folds = 0;
        for (Picked p : picks) {
            if (p.name == null) continue;
            if (p.name.equals(name)) return p;
            if (p.name.equalsIgnoreCase(name)) {
                fold = p;
                ++folds;
            }
        }
        return folds == 1 ? fold : null;
    }

    /** The names of the path a .cue gives its data track, each one checked; CUE_PATH when the device cannot follow it. */
    private static String[] cuePath(String cueName, String named) throws Stop {
        if (named.indexOf('\\') >= 0 || named.startsWith("/") || named.matches("^[A-Za-z]:.*")) {
            throw new Stop(Why.CUE_PATH, cueName, "\"" + named + "\"");
        }
        String[] parts = named.split("/", -1);
        for (String p : parts) {
            if (p.isEmpty() || p.equals(".") || p.equals("..") || !p.equals(safeName(p))) {
                throw new Stop(Why.CUE_PATH, cueName, "\"" + named + "\"");
            }
        }
        return parts;
    }

    /** A .cue's bytes, read whole (at most CUE_MAX). */
    private static byte[] readCue(ContentResolver cr, Picked cue) throws Stop {
        if (cue.size == 0) throw new Stop(Why.EMPTY, cue.name, null);
        if (cue.size > CUE_MAX) throw new Stop(Why.NOT_A_DISC, cue.name, "a .cue of " + cue.size + " bytes");
        try (ParcelFileDescriptor pfd = open(cr, cue);
             InputStream in = new FileInputStream(pfd.getFileDescriptor())) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) >= 0) {
                out.write(buf, 0, n);
                if (out.size() > CUE_MAX) throw new Stop(Why.NOT_A_DISC, cue.name, "a .cue of more than " + CUE_MAX + " bytes");
            }
            checkPipe(pfd, cue);
            if (out.size() == 0) throw new Stop(Why.EMPTY, cue.name, null);
            if (cue.size >= 0 && out.size() != cue.size) {
                throw new Stop(Why.LENGTH_DIFFERS, cue.name, out.size() + " bytes read, the system gave " + cue.size);
            }
            return out.toByteArray();
        } catch (IOException e) {
            throw new Stop(Why.READ_FAILED, cue.name, e.toString());
        } catch (SecurityException e) {
            throw new Stop(Why.ACCESS_LOST, cue.name, e.toString());
        }
    }

    private static ParcelFileDescriptor open(ContentResolver cr, Picked p) throws Stop {
        ParcelFileDescriptor pfd;
        try {
            pfd = cr.openFileDescriptor(p.uri, "r");
        } catch (FileNotFoundException e) {
            throw new Stop(Why.READ_FAILED, p.name, e.toString());
        } catch (SecurityException e) {
            throw new Stop(Why.ACCESS_LOST, p.name, e.toString());
        }
        if (pfd == null) throw new Stop(Why.READ_FAILED, p.name, "the system gave no descriptor");
        return pfd;
    }

    /** A pipe's writer may end with an error (ParcelFileDescriptor.closeWithError): the end of the bytes is then no end. */
    private static void checkPipe(ParcelFileDescriptor pfd, Picked p) throws Stop {
        try {
            pfd.checkError();
        } catch (IOException e) {
            throw new Stop(Why.READ_FAILED, p.name, "the provider ended with an error: " + e);
        }
    }

    /** The kind the first bytes give, as the importer would take the file; NOT_A_DISC (null) when none. */
    static Kind sniff(byte[] head, int len, String name) {
        String e = ext(name);
        boolean chd = startsWith(head, len, 0, CHD_MAGIC);
        if (e.equals(".chd") || chd) return chd ? Kind.CHD : null;           // identify: a CHD first
        if (e.equals(".zip") || startsWith(head, len, 0, ZIP_MAGIC)) {        // then a .zip
            return startsWith(head, len, 0, ZIP_MAGIC) ? Kind.ZIP : null;
        }
        if (name != null && !e.equals(".bin") && !e.equals(".iso") && !e.equals(".cue")) return null;  // identify_file
        return image(head, len);
    }

    /** psx_disc.Disc: sector 16 raw when it starts with the sync, else cooked; "CD001" at byte 1 of its user data. */
    static Kind image(byte[] head, int len) {
        boolean raw = startsWith(head, len, 16 * RAW, SYNC);
        int at = raw ? 16 * RAW + USER_OFF : 16 * USER;
        if (startsWith(head, len, at + 1, CD001)) return raw ? Kind.RAW : Kind.COOKED;
        return null;
    }

    private static boolean startsWith(byte[] b, int len, int at, byte[] want) {
        if (at + want.length > len) return false;
        for (int i = 0; i < want.length; ++i) if (b[at + i] != want[i]) return false;
        return true;
    }

    // --- 4. Free space -------------------------------------------------------------

    /**
     * The home's usable space against the plan's known bytes plus setupNeed
     * (what the setup itself will write; the caller decides it). A file of
     * unknown size adds nothing here: copy() then asks the space again every
     * SPACE_STEP bytes of it and stops with NO_SPACE when what is left is
     * less than setupNeed. Returns the usable bytes. Worker thread.
     */
    public static long checkSpace(File home, Plan plan, long setupNeed) throws Stop {
        long free = home.getUsableSpace();
        long need = plan.bytes + Math.max(setupNeed, 0);
        Log.i(TAG, "space: need " + need + " (the copy " + plan.bytes + (plan.sizeUnknown ? " and a file of unknown size" : "")
                + ", the setup " + setupNeed + "), usable " + free);
        if (need > free) throw new Stop(Why.NO_SPACE, null, "need " + need + ", usable " + free, need, free);
        return free;
    }

    // --- 5. The copy ---------------------------------------------------------------

    /** The copy's progress. Called on the copy's thread after each read; the caller limits its own redraws. */
    public interface Listener {
        /** Bytes copied so far of all files, the total (-1 when a size is unknown), and the file being copied. */
        void progress(long done, long total, String file);
    }

    /** What copy() made. */
    public static final class Copied {
        /** The path to give the importer (sources add): the .cue, or the one image. */
        public final File source;
        /** The disc's kind from its first bytes: CHD, ZIP, RAW or COOKED (a .cue's data track's). */
        public final Kind kind;
        /** The bytes written. */
        public final long bytes;

        Copied(File source, Kind kind, long bytes) {
            this.source = source;
            this.kind = kind;
            this.bytes = bytes;
        }
    }

    /** Set from the start of a copy until delete(): the scratch folder is this process's and not a leftover. */
    private static final AtomicBoolean held = new AtomicBoolean();

    /** The scratch folder of a home. */
    public static File scratch(File home) {
        return new File(home, SCRATCH);
    }

    /**
     * The plan's files into SCRATCH in the home, and the path for the importer.
     * Every file is opened and its first HEAD bytes read before any byte is
     * written (a refusal by those bytes writes nothing); then each is written
     * as NAME.part, synced, its length checked against the size the system
     * gave, and renamed to NAME. A Stop deletes the whole folder. The cancel
     * flag is read after each read. Worker thread; one copy at a time in a
     * process.
     */
    public static Copied copy(ContentResolver cr, File home, Plan plan, long setupNeed, AtomicBoolean cancel,
            Listener listener) throws Stop {
        if (!held.compareAndSet(false, true)) {
            throw new IllegalStateException("a copy or a setup holds " + SCRATCH + " already");
        }
        File dir = scratch(home);
        List<ParcelFileDescriptor> open = new ArrayList<>();
        boolean ok = false;
        try {
            // The heads, before anything is written.
            int n = plan.copy.size();
            ParcelFileDescriptor[] pfd = new ParcelFileDescriptor[n];
            InputStream[] in = new InputStream[n];
            byte[][] head = new byte[n][];
            int[] headLen = new int[n];
            Kind sourceKind = null;
            for (int i = 0; i < n; ++i) {
                Entry e = plan.copy.get(i);
                if (e.cueBytes != null) continue;
                pfd[i] = open(cr, e.picked);
                open.add(pfd[i]);
                in[i] = new FileInputStream(pfd[i].getFileDescriptor());
                head[i] = new byte[HEAD];
                try {
                    headLen[i] = fill(in[i], head[i]);
                } catch (IOException x) {
                    throw new Stop(Why.READ_FAILED, e.picked.name, x.toString());
                }
                if (headLen[i] == 0) {
                    checkPipe(pfd[i], e.picked);
                    throw new Stop(Why.EMPTY, e.picked.name, null);
                }
                // A .cue's track is read by psx_disc.Disc whatever its name: a CHD or an image.
                Kind k = e.kind == Kind.UNREAD && plan.source != e
                        ? (startsWith(head[i], headLen[i], 0, CHD_MAGIC) ? Kind.CHD : image(head[i], headLen[i]))
                        : sniff(head[i], headLen[i], e.picked.name);
                if (k == null) throw new Stop(Why.NOT_A_DISC, e.picked.name, "first " + headLen[i] + " bytes");
                e.kind = k;
                if (e.target == null) {    // no name: one named by its kind, as the importer reads the extension
                    e.target = "disc" + (k == Kind.CHD ? ".chd" : k == Kind.ZIP ? ".zip" : k == Kind.RAW ? ".bin" : ".iso");
                }
                if (e.data) sourceKind = k;
                Log.i(TAG, "head of " + e.picked.name + ": " + k + " (" + headLen[i] + " bytes read)");
            }

            // The folder.
            try {
                deleteTree(dir.toPath());
            } catch (IOException x) {
                throw new Stop(Why.CLEAN_FAILED, null, x.toString());
            }
            if (!dir.mkdirs() && !dir.isDirectory()) throw new Stop(Why.WRITE_FAILED, null, "no folder " + dir);

            long total = plan.sizeUnknown ? -1 : plan.bytes;
            long done = 0;
            byte[] buf = new byte[1 << 20];
            long t0 = System.nanoTime();
            for (int i = 0; i < n; ++i) {
                Entry e = plan.copy.get(i);
                File out = new File(dir, e.target);
                File part = new File(out.getPath() + PART);
                File parent = part.getParentFile();
                if (parent != null && !parent.isDirectory() && !parent.mkdirs()) {
                    throw new Stop(Why.WRITE_FAILED, e.picked.name, "no folder " + parent);
                }
                long copied = 0, nextSpace = SPACE_STEP;
                try (FileOutputStream os = new FileOutputStream(part)) {
                    if (e.cueBytes != null) {
                        write(os, e.cueBytes, e.cueBytes.length, e);
                        copied = e.cueBytes.length;
                        done += copied;
                        if (listener != null) listener.progress(done, total, e.picked.name);
                    } else {
                        write(os, head[i], headLen[i], e);
                        copied = headLen[i];
                        done += copied;
                        if (listener != null) listener.progress(done, total, e.picked.name);
                        while (true) {
                            if (cancel != null && cancel.get()) throw new Stop(Why.CANCELLED, e.picked.name, copied + " bytes in");
                            int r;
                            try {
                                r = in[i].read(buf);
                            } catch (IOException x) {
                                throw new Stop(Why.READ_FAILED, e.picked.name, x.toString());
                            }
                            if (r < 0) break;
                            write(os, buf, r, e);
                            copied += r;
                            done += r;
                            if (listener != null) listener.progress(done, total, e.picked.name);
                            if (e.picked.size < 0 && copied >= nextSpace) {
                                nextSpace += SPACE_STEP;
                                long free = home.getUsableSpace();
                                if (free < setupNeed) {
                                    throw new Stop(Why.NO_SPACE, e.picked.name, copied + " bytes in, usable " + free
                                            + ", the setup needs " + setupNeed, copied + setupNeed, free + copied);
                                }
                            }
                        }
                        checkPipe(pfd[i], e.picked);
                        if (cancel != null && cancel.get()) throw new Stop(Why.CANCELLED, e.picked.name, copied + " bytes in");
                    }
                    try {
                        os.getFD().sync();
                    } catch (IOException x) {
                        throw writeStop(e, x);
                    }
                } catch (IOException x) {   // the open or the close of the output
                    throw writeStop(e, x);
                }
                if (in[i] != null) {
                    closeQuietly(pfd[i]);
                }
                if (e.picked.size >= 0 && copied != e.picked.size) {
                    throw new Stop(Why.LENGTH_DIFFERS, e.picked.name, copied + " bytes read, the system gave " + e.picked.size);
                }
                if (part.length() != copied) {
                    throw new Stop(Why.WRITE_FAILED, e.picked.name, part.length() + " bytes on the disk, " + copied + " written");
                }
                if (!part.renameTo(out)) throw new Stop(Why.WRITE_FAILED, e.picked.name, "the rename of " + part + " failed");
                Log.i(TAG, "copied " + e.picked.name + " to " + out + ": " + copied + " bytes");
            }
            if (plan.sizeUnknown) {
                long free = home.getUsableSpace();
                if (free < setupNeed) {
                    throw new Stop(Why.NO_SPACE, null, "after the copy usable " + free + ", the setup needs " + setupNeed,
                            done + setupNeed, free + done);
                }
            }
            Log.i(TAG, "the copy: " + n + " files, " + done + " bytes, " + (System.nanoTime() - t0) / 1_000_000L + " ms");
            ok = true;
            return new Copied(new File(dir, plan.source.target), sourceKind, done);
        } catch (SecurityException x) {
            throw new Stop(Why.ACCESS_LOST, null, x.toString());
        } finally {
            for (ParcelFileDescriptor p : open) closeQuietly(p);
            if (!ok) {
                try {
                    deleteTree(dir.toPath());
                } catch (IOException x) {
                    Log.e(TAG, "after the stop, " + dir + " cannot be deleted", x);
                }
                held.set(false);
            }
        }
    }

    private static int fill(InputStream in, byte[] b) throws IOException {
        int len = 0;
        while (len < b.length) {
            int r = in.read(b, len, b.length - len);
            if (r < 0) break;
            len += r;
        }
        return len;
    }

    private static void write(FileOutputStream os, byte[] b, int n, Entry e) throws Stop {
        try {
            os.write(b, 0, n);
        } catch (IOException x) {
            throw writeStop(e, x);
        }
    }

    private static Stop writeStop(Entry e, IOException x) {
        String m = String.valueOf(x.getMessage());
        boolean full = m.contains("ENOSPC") || m.contains("No space left");
        return new Stop(full ? Why.DISK_FULL : Why.WRITE_FAILED, e.picked.name, x.toString());
    }

    private static void closeQuietly(ParcelFileDescriptor p) {
        if (p == null) return;
        try {
            p.close();
        } catch (IOException e) {
            Log.w(TAG, "closing a picked file's descriptor failed", e);
        }
    }

    // --- 6. The delete -------------------------------------------------------------

    /** Deletes the copy, after the setup (call 4: the disc is asked for again when needed). Worker thread. */
    public static void delete(File home) throws Stop {
        try {
            deleteTree(scratch(home).toPath());
        } catch (IOException e) {
            throw new Stop(Why.CLEAN_FAILED, null, e.toString());
        } finally {
            held.set(false);
        }
        Log.i(TAG, "deleted " + scratch(home));
    }

    /**
     * At a start: deletes SCRATCH when it is there and no copy or setup of
     * this process holds it (the process ended during a copy or a setup).
     * Returns whether a leftover was deleted. Worker thread.
     */
    public static boolean cleanAtStart(File home) throws Stop {
        File dir = scratch(home);
        if (held.get() || !Files.exists(dir.toPath(), LinkOption.NOFOLLOW_LINKS)) return false;
        Log.i(TAG, "deleting " + dir + ", which an earlier start left");
        try {
            deleteTree(dir.toPath());
        } catch (IOException e) {
            throw new Stop(Why.CLEAN_FAILED, null, e.toString());
        }
        return true;
    }

    /** A file or a folder and all in it, links not followed; nothing there is not an error. */
    static void deleteTree(Path p) throws IOException {
        if (!Files.exists(p, LinkOption.NOFOLLOW_LINKS)) return;
        Files.walkFileTree(p, new SimpleFileVisitor<Path>() {
            @Override
            public FileVisitResult visitFile(Path f, BasicFileAttributes a) throws IOException {
                Files.delete(f);
                return FileVisitResult.CONTINUE;
            }

            @Override
            public FileVisitResult postVisitDirectory(Path d, IOException e) throws IOException {
                if (e != null) throw e;
                Files.delete(d);
                return FileVisitResult.CONTINUE;
            }
        });
    }
}
