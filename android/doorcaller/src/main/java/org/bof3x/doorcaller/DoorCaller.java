// The save door's test caller (android/doorcaller/build.gradle): one step of
// docs/android-save-door.md section 5.2 per run, with the Android calls the
// description says RecompLauncher makes (its 1.1 and 1.3), and the answer
// printed as the instrumentation's result. Run it as
//
//   adb shell am instrument -w -e auth <authority> -e op <step> [args]
//       org.bof3x.tmp.doorcaller/org.bof3x.doorcaller.DoorCaller
//
// Steps (each prints "threw" with the exception's class and text when one
// comes back):
//   resolve                    PackageManager.resolveContentProvider: package, exported
//   info | list                ContentResolver.call on content://<authority>
//   move   -e arg A -e to T    call "move", arg A, extra string "to" = T
//   delete -e arg A            call "delete", arg A
//   call   -e method M [-e arg A]   any other method
//   read   -e path P | -e raw URI   openInputStream: size and SHA-256 of the bytes
//   write  -e path P | -e raw URI  -e len N -e seed S [-e mode M]
//                              openOutputStream (mode "wt" unless given): writes N
//                              bytes made from S, prints their size and SHA-256
//   query  -e path P | -e raw URI   ContentResolver.query
//   type   -e path P | -e raw URI   ContentResolver.getType
// A path P is made into a URI as the description says the launcher makes it:
// each '/'-separated part appended as one path segment. A raw URI is parsed
// as it is, for the attacks the launcher's own checks would never send.
package org.bof3x.doorcaller;

import android.app.Instrumentation;
import android.content.ContentResolver;
import android.content.pm.PackageManager;
import android.content.pm.ProviderInfo;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.Locale;
import java.util.Random;

public class DoorCaller extends Instrumentation {
    private Bundle mArgs;

    @Override
    public void onCreate(Bundle arguments) {
        super.onCreate(arguments);
        mArgs = arguments == null ? new Bundle() : arguments;
        start();
    }

    @Override
    public void onStart() {
        super.onStart();
        Bundle out = new Bundle();
        int code = 0;
        try {
            step(out);
        } catch (Throwable t) {
            out.putString("threw", t.getClass().getName() + ": " + t.getMessage());
            code = 1;
        }
        finish(code, out);
    }

    private String arg(String name) {
        return mArgs.getString(name);
    }

    private String need(String name) {
        String v = arg(name);
        if (v == null) throw new IllegalArgumentException("the step wants -e " + name);
        return v;
    }

    private Uri base() {
        return Uri.parse("content://" + need("auth"));
    }

    private Uri fileUri() {
        String raw = arg("raw");
        if (raw != null) return Uri.parse(raw);
        Uri.Builder b = base().buildUpon();
        for (String part : need("path").split("/", -1)) b.appendPath(part);
        return b.build();
    }

    private static String sha256(byte[] bytes) throws Exception {
        StringBuilder hex = new StringBuilder();
        for (byte b : MessageDigest.getInstance("SHA-256").digest(bytes)) {
            hex.append(String.format(Locale.ROOT, "%02x", b & 0xFF));
        }
        return hex.toString();
    }

    private static void show(Bundle answer, Bundle out) {
        if (answer == null) {
            out.putString("answer", "null");
            return;
        }
        for (String key : answer.keySet()) {
            Object v = answer.get(key);
            String text;
            if (v instanceof String[]) text = Arrays.toString((String[]) v);
            else if (v instanceof long[]) text = Arrays.toString((long[]) v);
            else text = String.valueOf(v);
            out.putString("answer." + key, text);
        }
    }

    private void step(Bundle out) throws Exception {
        ContentResolver cr = getContext().getContentResolver();
        String op = need("op");
        out.putString("op", op);
        switch (op) {
            case "resolve": {
                ProviderInfo pi = getContext().getPackageManager().resolveContentProvider(need("auth"), 0);
                out.putString("provider", pi == null ? "none" : pi.packageName + " exported=" + pi.exported);
                return;
            }
            case "info":
            case "list":
                show(cr.call(base(), op, null, null), out);
                return;
            case "move": {
                Bundle extras = new Bundle();
                extras.putString("to", need("to"));
                show(cr.call(base(), "move", need("arg"), extras), out);
                return;
            }
            case "delete":
                show(cr.call(base(), "delete", need("arg"), null), out);
                return;
            case "call":
                show(cr.call(base(), need("method"), arg("arg"), null), out);
                return;
            case "read": {
                Uri uri = fileUri();
                out.putString("uri", uri.toString());
                try (InputStream in = cr.openInputStream(uri)) {
                    if (in == null) {
                        out.putString("stream", "null");
                        return;
                    }
                    ByteArrayOutputStream all = new ByteArrayOutputStream();
                    byte[] buf = new byte[65536];
                    for (int n; (n = in.read(buf)) > 0; ) all.write(buf, 0, n);
                    byte[] bytes = all.toByteArray();
                    out.putString("size", Integer.toString(bytes.length));
                    out.putString("sha256", sha256(bytes));
                }
                return;
            }
            case "write": {
                Uri uri = fileUri();
                out.putString("uri", uri.toString());
                byte[] bytes = new byte[Integer.parseInt(need("len"))];
                new Random(Long.parseLong(need("seed"))).nextBytes(bytes);
                String mode = arg("mode") == null ? "wt" : arg("mode");
                try (OutputStream o = cr.openOutputStream(uri, mode)) {
                    if (o == null) {
                        out.putString("stream", "null");
                        return;
                    }
                    o.write(bytes);
                }
                out.putString("size", Integer.toString(bytes.length));
                out.putString("sha256", sha256(bytes));
                return;
            }
            case "query": {
                Uri uri = fileUri();
                try (Cursor c = cr.query(uri, null, null, null, null)) {
                    out.putString("rows", c == null ? "null cursor" : Integer.toString(c.getCount()));
                }
                return;
            }
            case "type":
                out.putString("type", String.valueOf(cr.getType(fileUri())));
                return;
            default:
                throw new IllegalArgumentException("no step " + op);
        }
    }
}
