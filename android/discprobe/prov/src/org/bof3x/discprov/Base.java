// The disc probe's two test providers (android/discprobe): the shared part.
// After wave I0-f's providers (D:\bof3x-runs\i0\f\prov, 2026-12-14). One
// root of one folder, its documents named by their ids; every document is
// application/octet-stream, as Android types a .bin or a .chd.
package org.bof3x.discprov;

import android.database.Cursor;
import android.database.MatrixCursor;
import android.provider.DocumentsContract.Document;
import android.provider.DocumentsContract.Root;
import android.provider.DocumentsProvider;

import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.OutputStream;

public abstract class Base extends DocumentsProvider {
    static final String[] ROOT_COLS = {Root.COLUMN_ROOT_ID, Root.COLUMN_FLAGS, Root.COLUMN_TITLE,
            Root.COLUMN_DOCUMENT_ID, Root.COLUMN_ICON};
    static final String[] DOC_COLS = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
            Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE, Document.COLUMN_FLAGS, Document.COLUMN_LAST_MODIFIED};

    abstract String title();

    abstract String[] names();

    /** The size the provider gives, or -1 for none (the column left null). */
    abstract long size(String name);

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Cursor queryRoots(String[] p) {
        MatrixCursor c = new MatrixCursor(p != null ? p : ROOT_COLS);
        c.newRow().add(Root.COLUMN_ROOT_ID, "r").add(Root.COLUMN_FLAGS, Root.FLAG_LOCAL_ONLY)
                .add(Root.COLUMN_TITLE, title()).add(Root.COLUMN_DOCUMENT_ID, "dir")
                .add(Root.COLUMN_ICON, android.R.drawable.ic_menu_save);
        return c;
    }

    void row(MatrixCursor c, String id) {
        if (id.equals("dir")) {
            c.newRow().add(Document.COLUMN_DOCUMENT_ID, "dir").add(Document.COLUMN_DISPLAY_NAME, title())
                    .add(Document.COLUMN_MIME_TYPE, Document.MIME_TYPE_DIR).add(Document.COLUMN_FLAGS, 0)
                    .add(Document.COLUMN_LAST_MODIFIED, System.currentTimeMillis());
        } else {
            long size = size(id);
            c.newRow().add(Document.COLUMN_DOCUMENT_ID, id).add(Document.COLUMN_DISPLAY_NAME, id)
                    .add(Document.COLUMN_MIME_TYPE, "application/octet-stream")
                    .add(Document.COLUMN_SIZE, size < 0 ? null : size)
                    .add(Document.COLUMN_FLAGS, 0).add(Document.COLUMN_LAST_MODIFIED, System.currentTimeMillis());
        }
    }

    @Override
    public Cursor queryDocument(String id, String[] p) throws FileNotFoundException {
        MatrixCursor c = new MatrixCursor(p != null ? p : DOC_COLS);
        row(c, id);
        return c;
    }

    @Override
    public Cursor queryChildDocuments(String parent, String[] p, String sort) {
        MatrixCursor c = new MatrixCursor(p != null ? p : DOC_COLS);
        for (String n : names()) row(c, n);
        return c;
    }

    @Override
    public boolean isChildDocument(String parent, String id) {
        return parent.equals("dir");
    }

    /**
     * The test disc's bytes, as android/discprobe/drive.py makes them: a
     * counter (the little-endian 32-bit word offset/4 at each offset), with
     * sector 16 of a raw image marked as one (the CD sync at 37,632 and
     * "\1CD001" at 37,656), so that the probe's first-bytes check takes it.
     * No game data. Writes `size` bytes.
     */
    static void disc(OutputStream o, long size) throws IOException {
        byte[] b = new byte[1 << 20];
        long off = 0;
        while (off < size) {
            int n = (int) Math.min(b.length, size - off);
            fill(b, off, n);
            o.write(b, 0, n);
            off += n;
        }
    }

    static final long SYNC_AT = 16L * 2352, CD_AT = 16L * 2352 + 24;
    static final byte[] SYNC = {0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0};
    static final byte[] CD = {1, 'C', 'D', '0', '0', '1'};

    static void fill(byte[] b, long off, int n) {
        for (int i = 0; i < n; i += 4) {
            long w = (off + i) / 4;
            b[i] = (byte) w;
            if (i + 1 < n) b[i + 1] = (byte) (w >> 8);
            if (i + 2 < n) b[i + 2] = (byte) (w >> 16);
            if (i + 3 < n) b[i + 3] = (byte) (w >> 24);
        }
        mark(b, off, n, SYNC_AT, SYNC);
        mark(b, off, n, CD_AT, CD);
    }

    private static void mark(byte[] b, long off, int n, long at, byte[] m) {
        for (int k = 0; k < m.length; ++k) {
            long p = at + k - off;
            if (p >= 0 && p < n) b[(int) p] = m[k];
        }
    }
}
