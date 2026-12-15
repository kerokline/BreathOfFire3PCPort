// A provider that hands out a real file's descriptor (ParcelFileDescriptor.open):
// real.bin in the app's files folder, made by Tool (op=make).
package org.bof3x.discprov;

import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.util.Log;

import java.io.File;
import java.io.FileNotFoundException;

public class RealProvider extends Base {
    @Override
    String title() {
        return "discprobe real";
    }

    @Override
    String[] names() {
        return new String[] {"real.bin"};
    }

    @Override
    long size(String n) {
        return new File(getContext().getFilesDir(), n).length();
    }

    @Override
    public ParcelFileDescriptor openDocument(String id, String mode, CancellationSignal s) throws FileNotFoundException {
        Log.i("DPROV", "real open " + id + " mode=" + mode + " caller=" + getCallingPackage());
        if (!id.equals("real.bin")) throw new FileNotFoundException(id);
        return ParcelFileDescriptor.open(new File(getContext().getFilesDir(), id), ParcelFileDescriptor.MODE_READ_ONLY);
    }
}
