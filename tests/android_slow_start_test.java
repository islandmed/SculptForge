// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
package org.sculptforge.app;

// When the slow-start question may come (SlowStart.java; run by tests/android_slow_start_test.sh).
public final class SlowStartTest {
    private static int failures;

    private static void check(boolean ok, String what) {
        if (ok) return;
        System.out.println("FAIL: " + what);
        ++failures;
    }

    public static void main(String[] args) {
        SlowStart s = new SlowStart();
        check(!s.mayAsk(), "not before the app is in front");
        check(s.toFront() == SlowStart.ASK_MS && s.mayAsk(), "in front: asks after the wait");
        check(s.keepWaiting() == SlowStart.AGAIN_MS, "Keep waiting: asks again later");
        check(s.toBack() == SlowStart.NEVER && !s.mayAsk(), "in the background: never");
        check(s.toFront() == SlowStart.ASK_MS, "in front again: starts over");

        // The start failed: its box says why, and the question must not lie on top of it, not even after a trip to the background.
        check(s.boxOpened() == SlowStart.NEVER && !s.mayAsk(), "a box is up: the timer ends and a question on the screen goes");
        check(s.keepWaiting() == SlowStart.NEVER, "a late Keep waiting starts no timer under a box");
        s.toBack();
        check(s.toFront() == SlowStart.NEVER && !s.mayAsk(), "back in front with the box still up: never");
        s.boxOpened();
        check(s.boxClosed() == SlowStart.NEVER, "one of two boxes answered: the other is still up");
        check(s.boxClosed() == SlowStart.ASK_MS && s.mayAsk(), "all answered: the start goes on and may still hang");
        s.toBack();
        s.boxOpened();
        check(s.boxClosed() == SlowStart.NEVER, "a box answered in the background: no timer there");

        s.toFront();
        check(s.firstFrame() == SlowStart.NEVER && !s.mayAsk(), "the first frame ends it");
        s.toBack();
        check(s.toFront() == SlowStart.NEVER, "for good: also after a trip to the background");
        s.boxOpened();
        check(s.boxClosed() == SlowStart.NEVER, "and after a box in the running app");
        if (failures != 0) System.exit(1);
        System.out.println("ok");
    }
}
