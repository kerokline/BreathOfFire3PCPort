// The provider app's helper, started by run_tests.sh:
//   --es op make --ei mb N    write files/real.bin, N MiB of the test disc (Base.disc)
//   --es op del               delete files/real.bin
//   --es op send --es auth A --es docs ID[,ID...] and the probe's own extras:
//                             start the probe (op=uri) with a read grant of each document
package org.bof3x.discprov;

import android.app.Activity;
import android.content.ClipData;
import android.content.ComponentName;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;

public class Tool extends Activity {
    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        Bundle x = getIntent().getExtras() != null ? getIntent().getExtras() : new Bundle();
        String op = x.getString("op", "");
        File f = new File(getFilesDir(), "real.bin");
        try {
            if (op.equals("make")) {
                long t0 = System.nanoTime();
                try (FileOutputStream o = new FileOutputStream(f)) {
                    Base.disc(o, (long) x.getInt("mb", 700) << 20);
                    o.getFD().sync();
                }
                Log.i("DPROV", "make ok " + f + " bytes=" + f.length() + " ms=" + (System.nanoTime() - t0) / 1000000);
            } else if (op.equals("del")) {
                Log.i("DPROV", "del " + f.delete());
            } else if (op.equals("send")) {
                String auth = x.getString("auth");
                String[] docs = x.getString("docs", "").split(",");
                Intent i = new Intent();
                i.setComponent(new ComponentName("org.bof3x.tmp.discprobe", "org.bof3x.discprobe.Probe"));
                i.putExtras(x);
                i.putExtra("op", "uri");
                ClipData clip = null;
                for (String d : docs) {
                    Uri u = DocumentsContract.buildDocumentUri(auth, d);
                    if (clip == null) clip = new ClipData("docs", new String[] {"application/octet-stream"}, new ClipData.Item(u));
                    else clip.addItem(new ClipData.Item(u));
                    Log.i("DPROV", "send " + u);
                }
                i.setClipData(clip);
                i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
                startActivity(i);
            }
        } catch (Throwable t) {
            Log.i("DPROV", op + " FAIL " + t);
        }
        finish();
    }
}
