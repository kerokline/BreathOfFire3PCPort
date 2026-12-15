// A provider that streams, as a provider that unpacks or downloads does: each
// document is a reliable pipe (ParcelFileDescriptor.createReliablePipe) fed by
// a writer thread with the test disc's bytes (Base.disc); no file behind it.
//   pipe.bin    700 MiB, its size given
//   nosize.bin  700 MiB, no size given (the column null)
//   short.bin   gives 64 MiB as its size and writes 32 MiB, then ends cleanly
//   fail.bin    gives 64 MiB, writes 32 MiB, then ends with an error (closeWithError)
package org.bof3x.discprov;

import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.util.Log;

import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;

public class PipeProvider extends Base {
    static final long BIG = 700L << 20, SMALL = 64L << 20;

    @Override
    String title() {
        return "discprobe pipe";
    }

    @Override
    String[] names() {
        return new String[] {"pipe.bin", "nosize.bin", "short.bin", "fail.bin"};
    }

    @Override
    long size(String n) {
        switch (n) {
            case "pipe.bin": return BIG;
            case "nosize.bin": return -1;
            default: return SMALL;
        }
    }

    @Override
    public ParcelFileDescriptor openDocument(final String id, String mode, CancellationSignal s) throws FileNotFoundException {
        Log.i("DPROV", "pipe open " + id + " mode=" + mode + " caller=" + getCallingPackage());
        final long write;
        switch (id) {
            case "pipe.bin": case "nosize.bin": write = BIG; break;
            case "short.bin": case "fail.bin": write = SMALL / 2; break;
            default: throw new FileNotFoundException(id);
        }
        final ParcelFileDescriptor[] p;
        try {
            p = ParcelFileDescriptor.createReliablePipe();
        } catch (IOException e) {
            throw new FileNotFoundException(e.toString());
        }
        new Thread(() -> {
            try {
                // Not closed itself: the descriptor is p[1]'s, closed (or closed with an error) below.
                FileOutputStream o = new FileOutputStream(p[1].getFileDescriptor());
                disc(o, write);
                if (id.equals("fail.bin")) {
                    p[1].closeWithError("the test provider's error after " + write + " bytes");
                } else {
                    p[1].close();
                }
                Log.i("DPROV", "pipe " + id + " wrote " + write);
            } catch (IOException e) {
                Log.i("DPROV", "pipe " + id + " writer ended: " + e);
                try {
                    p[1].close();
                } catch (IOException ignored) {
                    // the reader has gone already
                }
            }
        }, "dprov-" + id).start();
        return p[0];
    }
}
