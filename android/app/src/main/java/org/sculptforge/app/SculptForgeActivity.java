// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
package org.sculptforge.app;

import android.app.AlertDialog;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;
import android.view.WindowInsets;
import android.view.WindowManager;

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

    // A start that shows no picture must not stay a black window for ever: 10 seconds in front without a first frame, and this asks
    // whether to wait (it asks again later) or to close; never on top of a box of the app (SlowStart.java has the rules). Close ends
    // the process and saves nothing: before the first frame there is no new work, and what the last session left is untouched until it
    // has been restored (tests/recovery, group "early").
    private static final SlowStart slowStart = new SlowStart(); // (per process, and a process has one start)
    private volatile long frontSince = 0;                       // (when this app last came to the front, for the two log lines)
    private final Handler slowTimer = new Handler(Looper.getMainLooper());
    private AlertDialog slowDialog;

    // The app's first frame is on the window (App::firstFrameShown, from SDL's thread).
    public void firstFrameShown() {
        Log.i("SculptForge", "first frame after " + (SystemClock.elapsedRealtime() - frontSince) + " ms in front");
        runOnUiThread(() -> slowStartIn(slowStart.firstFrame()));
    }

    // Every box of the app comes through here, on SDL's thread, and waits for its answer: the slow-start question goes first.
    @Override
    public int messageboxShowMessageBox(int flags, String title, String message, int[] buttonFlags, int[] buttonIds,
            String[] buttonTexts, int[] colors) {
        runOnUiThread(() -> slowStartIn(slowStart.boxOpened()));
        try {
            return super.messageboxShowMessageBox(flags, title, message, buttonFlags, buttonIds, buttonTexts, colors);
        } finally {
            runOnUiThread(() -> slowStartIn(slowStart.boxClosed()));
        }
    }

    // The timer starts over: the question in ms, or never. One on the screen goes.
    private void slowStartIn(int ms) {
        slowTimer.removeCallbacksAndMessages(null);
        if (slowDialog != null) slowDialog.dismiss();
        slowDialog = null;
        if (ms != SlowStart.NEVER) slowTimer.postDelayed(this::slowStartAsk, ms);
    }

    private void slowStartAsk() {
        if (!slowStart.mayAsk() || isFinishing() || isDestroyed() || slowDialog != null) return;
        slowDialog = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setMessage(R.string.slow_start)
                .setCancelable(false)
                .setPositiveButton(R.string.slow_start_wait, (d, which) -> slowStartIn(slowStart.keepWaiting()))
                .setNegativeButton(R.string.slow_start_close, (d, which) -> {
                    finishAndRemoveTask(); // (first, or Android could start it again by itself)
                    android.os.Process.killProcess(android.os.Process.myPid());
                })
                .create();
        // Never the focus: SDL pauses the app when its window loses it, and the first frame would wait for this answer.
        slowDialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE);
        slowDialog.show();
        Log.i("SculptForge", "slow start: asked after " + (SystemClock.elapsedRealtime() - frontSince) + " ms in front");
    }

    @Override
    protected void onResume() {
        super.onResume();
        frontSince = SystemClock.elapsedRealtime();
        if (!mBrokenLibraries) slowStartIn(slowStart.toFront()); // (broken: SDL's own message is up, and nothing will start)
    }

    @Override
    protected void onPause() {
        slowStartIn(slowStart.toBack());
        super.onPause();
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
