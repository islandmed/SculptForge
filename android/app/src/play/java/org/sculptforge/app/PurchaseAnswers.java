// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
package org.sculptforge.app;

// Google Play answers one product type per query, so a purchases answer is two callbacks: the subscriptions' and the one-time
// products'. Refreshes overlap (coming back to the front and the purchase window's own answer each start one), so each refresh
// is numbered and only the newest one's two answers make a whole: an older query's late answer never pairs with a newer one's
// (which reported a just-paid unlock as not bought, and lost the newer answer's partner). Not `paired` (BuildConfig.STORE_OWN
// off: there is no one-time query): every subscriptions answer is whole. No Android imports, so
// tests/android_purchase_answers_test.sh runs it on the desktop's JDK. Called under PlayBilling's lock.
final class PurchaseAnswers<A> {
    static final class Whole<A> {
        final A subs, inapp; // (inapp null: not asked)

        private Whole(A subs, A inapp) {
            this.subs = subs;
            this.inapp = inapp;
        }
    }

    private final boolean paired;
    private int newest;
    private A subs, inapp;

    PurchaseAnswers(boolean paired) { this.paired = paired; }

    // A refresh starts: the number its two queries answer with.
    int next() {
        subs = null;
        inapp = null;
        return ++newest;
    }

    // One query's answer. The whole purchases answer once both of the newest refresh are in, else null.
    Whole<A> add(int refresh, boolean isSubs, A answer) {
        if (!paired) return isSubs ? new Whole<A>(answer, null) : null;
        if (refresh != newest) return null;
        if (isSubs) subs = answer;
        else inapp = answer;
        if (subs == null || inapp == null) return null;
        final Whole<A> whole = new Whole<A>(subs, inapp);
        subs = null;
        inapp = null;
        return whole;
    }
}
