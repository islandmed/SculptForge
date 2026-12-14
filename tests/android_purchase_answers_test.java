// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
package org.sculptforge.app;

// The orders Google Play's answers can arrive in (PurchaseAnswers.java; run by tests/android_purchase_answers_test.sh).
public final class PurchaseAnswersTest {
    private static int failures;

    private static void check(boolean ok, String what) {
        if (ok) return;
        System.out.println("FAIL: " + what);
        ++failures;
    }

    private static boolean is(PurchaseAnswers.Whole<String> w, String subs, String inapp) {
        return w != null && subs.equals(w.subs) && (inapp == null ? w.inapp == null : inapp.equals(w.inapp));
    }

    public static void main(String[] args) {
        PurchaseAnswers<String> a = new PurchaseAnswers<>(true);
        int r1 = a.next();
        check(a.add(r1, true, "subs1") == null, "one of two is not whole");
        check(is(a.add(r1, false, "inapp1"), "subs1", "inapp1"), "both of a refresh are whole");
        r1 = a.next();
        check(a.add(r1, false, "inapp1") == null, "one-time answer first: not whole yet");
        check(is(a.add(r1, true, "subs1"), "subs1", "inapp1"), "either order");

        // A purchase: the old refresh's one-time answer (no unlock) is in, then a newer refresh's subscriptions answer.
        r1 = a.next();
        check(a.add(r1, false, "no unlock") == null, "old one-time answer waits");
        int r2 = a.next();
        check(a.add(r2, true, "subs2") == null, "the new subscriptions answer doesn't pair with the old one-time one");
        check(is(a.add(r2, false, "unlock"), "subs2", "unlock"), "the new pair says what was paid");

        // The older refresh answering late, around the newer one.
        r1 = a.next();
        r2 = a.next();
        check(a.add(r1, false, "no unlock") == null, "late old one-time answer ignored");
        check(a.add(r2, true, "subs2") == null, "still waiting for the new one-time answer");
        check(a.add(r1, true, "subs1") == null, "late old subscriptions answer ignored");
        check(is(a.add(r2, false, "unlock"), "subs2", "unlock"), "the newer pair is whole");
        check(a.add(r1, false, "no unlock") == null, "old answer after the whole one changes nothing");
        check(a.add(r1, true, "subs1") == null, "old pair after the whole one changes nothing");

        // One query only (STORE_OWN off): each answer is whole, whichever refresh asked, as before.
        PurchaseAnswers<String> one = new PurchaseAnswers<>(false);
        r1 = one.next();
        r2 = one.next();
        check(is(one.add(r2, true, "subs2"), "subs2", null), "one query: whole at once");
        check(is(one.add(r1, true, "subs1"), "subs1", null), "one query: an older refresh's answer still counts");

        if (failures > 0) System.exit(1);
        System.out.println("purchase answers: all orders pass");
    }
}
