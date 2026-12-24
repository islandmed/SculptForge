// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
package org.sculptforge.app;

// When SculptForgeActivity may ask "taking longer than usual to start": only in front, before the first frame, and never while a
// box of the app is on the screen (the start failed and says why, or asks something): the question would lie on top of it and hide it.
// Each call answers how long to wait before asking, or NEVER: no timer, and a question on the screen goes. No Android classes here:
// tests/android_slow_start_test.sh runs it on the desktop's JDK. All calls come on the UI thread.
final class SlowStart {
    static final int ASK_MS = 10000, AGAIN_MS = 20000, NEVER = -1;
    private boolean front = false, drawn = false;
    private int boxes = 0;

    private int in(int ms) {
        return mayAsk() ? ms : NEVER;
    }

    boolean mayAsk() {
        return front && !drawn && boxes == 0;
    }

    int toFront() { // (only time in front counts: it starts over)
        front = true;
        return in(ASK_MS);
    }

    int toBack() {
        front = false;
        return NEVER;
    }

    int firstFrame() {
        drawn = true;
        return NEVER;
    }

    int boxOpened() {
        ++boxes;
        return NEVER;
    }

    int boxClosed() { // (answered: the start goes on, and may still hang)
        if (boxes > 0) --boxes;
        return in(ASK_MS);
    }

    int keepWaiting() {
        return in(AGAIN_MS);
    }
}
