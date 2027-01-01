// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
package org.sculptforge.app;

import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.view.WindowInsets;

import org.libsdl.app.SDLActivity;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

// SDL's activity runs the app (libmain.so's SDL_main, the same main() as on the desktop).
public class SculptForgeActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }

    // The on-screen keyboard's height in the window's pixels, 0 while it is hidden (src/app/SoftKeyboard.cpp reads it so a
    // screen can keep its text field above it).
    private static volatile int keyboardHeight = 0;

    public static int keyboardHeight() {
        return keyboardHeight;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        keyboardHeight = 0;
        if (Build.VERSION.SDK_INT < 30) return; // (older: only Android's own panning keeps the field in view)
        // On the window's root view: SDL takes its surface's insets listener back at every resume.
        getWindow().getDecorView().setOnApplyWindowInsetsListener((v, insets) -> {
            keyboardHeight = insets.isVisible(WindowInsets.Type.ime()) ? insets.getInsets(WindowInsets.Type.ime()).bottom : 0;
            return v.onApplyWindowInsets(insets);
        });
    }

    // Closed from inside the app: main() has returned and saved everything. SDL leaves the process alive and ends the next start in it
    // with System.exit(0), whose cleanup can hang under our worker threads (a black window). So the process goes with the activity.
    // (Closed by Android while main() runs: App::endBySystem saves and ends the process itself.)
    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (mSDLMainFinished) android.os.Process.killProcess(android.os.Process.myPid());
    }

    // The name another app shows for a file the person picked (src/app/NativeDialog.cpp calls it), in UTF-8; null when it gives none.
    public static byte[] pickedName(String uri) {
        final Context context = getContext();
        if (context == null || !uri.startsWith("content://")) return null;
        try (Cursor c = context.getContentResolver().query(Uri.parse(uri), new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c == null || !c.moveToFirst() || c.isNull(0)) return null;
            return c.getString(0).getBytes(StandardCharsets.UTF_8);
        } catch (Exception e) {
            return null; // (any app can be behind the address: whatever it does wrong, the file's bytes tell the kind)
        }
    }

    // The update check's one request (src/app/AndroidHttp.cpp calls it): an https GET of the website's latest.json
    // or its GitHub copy, nothing else. No redirects, no cookies, no query, the same fixed user agent as the desktop
    // app (Android's own would name the phone). The system's TLS and certificate store check the server. Returns
    // "<status>\n<error>\n<body>": status 0 when the request never got an answer.
    public static String updateFeedGet(String url, int timeoutMs) {
        HttpURLConnection c = null;
        try {
            URL u = new URL(url);
            final String host = u.getHost();
            if (!"https".equals(u.getProtocol()) || u.getPort() != -1 || u.getQuery() != null || u.getUserInfo() != null
                    || !("sculptforge.app".equals(host) || "islandmed.github.io".equals(host)))
                return "0\nrefused: not the update feed\n";
            c = (HttpURLConnection) u.openConnection();
            c.setRequestMethod("GET");
            c.setInstanceFollowRedirects(false);
            c.setUseCaches(false);
            c.setConnectTimeout(timeoutMs);
            c.setReadTimeout(timeoutMs);
            c.setRequestProperty("User-Agent", "SculptForge/0.1");
            c.setRequestProperty("Accept", "application/json");
            final int status = c.getResponseCode();
            if (status != 200) return status + "\n\n";
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            try (InputStream in = c.getInputStream()) {
                byte[] buf = new byte[8192];
                int n;
                while ((n = in.read(buf)) > 0) {
                    out.write(buf, 0, n);
                    if (out.size() > 1024 * 1024) return "0\nthe answer is too long\n"; // (latest.json is a few KB)
                }
            }
            return status + "\n\n" + new String(out.toByteArray(), StandardCharsets.UTF_8);
        } catch (Exception e) {
            return "0\n" + String.valueOf(e.getMessage()).replace('\n', ' ') + "\n";
        } finally {
            if (c != null) c.disconnect();
        }
    }
}
