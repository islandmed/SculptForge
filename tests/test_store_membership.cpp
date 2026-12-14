// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Membership in a store build (core/StoreMembership.h): the billing snapshot parser (bounded, refuses as a whole),
// the remembered membership (offline grace, clock turned back), and the cut-over (off by default, notice before it).
#include "TestHarness.h"

#include "core/StoreMembership.h"

#include <string>

using namespace sf::store;

namespace {
constexpr int64_t kNow = 1800000000; // 2027-01-15
constexpr int64_t kDay = 86400;

std::string snap(const std::string& lines) { return "sfstore 1\n" + lines; }
Snapshot parsed(const std::string& text) {
    Snapshot s;
    CHECK(parseSnapshot(text, s).empty());
    return s;
}
} // namespace

TEST(store_snapshot_reads_a_member) {
    const Snapshot s = parsed(snap(std::string("billing=ready\npurchases=ok\nmember=1\nproduct=") + kProductMonthly +
                                   "\nrenewing=1\nprice.monthly=US$4.99\nprice.yearly=US$47.99\ntrial.yearly=P7D\nflow=done\n"));
    CHECK(s.billing == Billing::Ready && s.purchases == Query::Ok);
    CHECK(s.member && s.product == kProductMonthly && s.renewing && !s.pending);
    CHECK(s.priceMonthly == "US$4.99" && s.priceYearly == "US$47.99");
    CHECK(s.trialMonthly.empty() && s.trialYearly == "P7D");
    CHECK(s.flow == Flow::Done && !s.keyMissing);
}

TEST(store_snapshot_refuses_bad_text_as_a_whole) {
    Snapshot s;
    s.priceMonthly = "kept";
    CHECK(!parseSnapshot("", s).empty());
    CHECK(!parseSnapshot("sfstore 2\nmember=1\n", s).empty());
    CHECK(!parseSnapshot("member=1\n", s).empty());
    std::string big = snap("billing=ready\n");
    big += std::string(kSnapshotMax, 'x');
    CHECK(!parseSnapshot(big, s).empty()); // the 4 KB cap
    std::string atCap = snap("purchases=ok\n");
    atCap += std::string(kSnapshotMax - atCap.size(), '\n');
    CHECK(parseSnapshot(atCap, s).empty()); // exactly the cap is fine
    s.priceMonthly = "kept";
    CHECK(!parseSnapshot(big, s).empty());
    CHECK(s.priceMonthly == "kept"); // (a refused snapshot changes nothing)
}

TEST(store_snapshot_member_needs_our_product_and_an_answer) {
    // An unknown product id is no membership.
    CHECK(!parsed(snap("purchases=ok\nmember=1\nproduct=org.example.other\n")).member);
    CHECK(!parsed(snap("purchases=ok\nmember=1\n")).member); // missing product
    // No answer from the purchases query: never a member from the snapshot alone.
    CHECK(!parsed(snap(std::string("purchases=error\nmember=1\nproduct=") + kProductYearly + "\n")).member);
    CHECK(!parsed(snap(std::string("member=1\nproduct=") + kProductYearly + "\n")).member); // missing purchases
    // Duplicate keys: the last one counts.
    const Snapshot d = parsed(snap(std::string("purchases=ok\nproduct=") + kProductYearly + "\nmember=1\nmember=0\n"));
    CHECK(!d.member);
    // Only "1" is true; other values, missing "=", unknown keys and non-numeric junk are skipped.
    CHECK(!parsed(snap(std::string("purchases=ok\nproduct=") + kProductYearly + "\nmember=yes\n")).member);
    const Snapshot j = parsed(snap("checked=soon\nwhen=-1e999\nnoequals\n=\nbilling=\x01\npurchases=ok\n"));
    CHECK(j.billing == Billing::Starting && j.purchases == Query::Ok && !j.member);
}

TEST(store_snapshot_values_are_bounded_and_clean) {
    const Snapshot s = parsed(snap("price.monthly=" + std::string(500, '9') + "\nerror=a\x01\x7f" "b\n"));
    CHECK(s.priceMonthly.size() == kValueMax);
    CHECK(s.error == "ab");
    // A cut never splits a UTF-8 character: 47 ASCII bytes and a 3-byte euro sign stop at 47.
    const Snapshot e = parsed(snap("price.yearly=" + std::string(47, '1') + "\xE2\x82\xAC\n"));
    CHECK(e.priceYearly == std::string(47, '1'));
    CHECK(parsed(snap("key=missing\n")).keyMissing);
}

TEST(store_member_is_remembered_offline_for_two_weeks) {
    Cache c;
    Snapshot ok = parsed(snap(std::string("purchases=ok\nmember=1\nproduct=") + kProductYearly + "\n"));
    CHECK(observe(c, ok, kNow));
    CHECK(c.confirmedAt == kNow && c.product == kProductYearly);
    const Snapshot offline = parsed(snap("billing=unavailable\npurchases=error\n"));
    CHECK(!observe(c, offline, kNow + 60)); // (nothing worth saving)
    CHECK(isMember(c, offline, kNow + 6 * kDay));
    CHECK(isMember(c, offline, kNow + kOfflineGraceSeconds));
    CHECK(!isMember(c, offline, kNow + kOfflineGraceSeconds + 1));
    // The store's own answer always wins over the memory, both ways.
    CHECK(isMember(Cache{}, ok, kNow));
    const Snapshot gone = parsed(snap("purchases=ok\nmember=0\n"));
    CHECK(!isMember(c, gone, kNow + 60));
    CHECK(observe(c, gone, kNow + 60));
    CHECK(c.confirmedAt == 0 && c.product.empty());
    CHECK(!isMember(c, offline, kNow + 120)); // refunded or expired: not remembered either
}

TEST(store_member_memory_refuses_a_clock_turned_back) {
    Cache c;
    const Snapshot ok = parsed(snap(std::string("purchases=ok\nmember=1\nproduct=") + kProductMonthly + "\n"));
    const Snapshot offline = parsed(snap("purchases=error\n"));
    observe(c, ok, kNow);
    observe(c, offline, kNow + 5 * kDay); // the latest time seen moves on
    CHECK(c.highestSeen == kNow + 5 * kDay);
    // Turning the clock back to stretch the week: refused once it's over a day behind what was seen.
    CHECK(isMember(c, offline, kNow + 4 * kDay + 1));
    CHECK(clockBehind(c, kNow + 3 * kDay));
    CHECK(!isMember(c, offline, kNow + 3 * kDay));
    // A store answer while the clock is behind doesn't move the remembered time back either.
    observe(c, ok, kNow - 30 * kDay);
    CHECK(c.confirmedAt == kNow);
}

TEST(store_trial_length_reads_days_and_weeks) {
    CHECK(trialDays("P7D") == 7 && trialDays("P1W") == 7 && trialDays("P14D") == 14 && trialDays("P2W") == 14);
    for (const char* bad : {"", "P", "PD", "P1M", "P1Y", "7D", "P-1D", "P99999D", "P1W1D"}) CHECK(trialDays(bad) == 0);
}

// Every subscription state Play can be in, as the Play glue reports it (PlayBilling.java: queryPurchasesAsync(SUBS) lists only
// entitled subscriptions; a PURCHASED one with a valid signature is a member, PENDING is reported as pending), × the store
// answering or not × the clock.
TEST(store_every_subscription_state_decides_the_gate) {
    struct Case {
        const char* state;
        const char* lines; // what the glue reports for it
        bool member;
    };
    const std::string yearly = std::string("product=") + kProductYearly + "\n";
    const Case cases[] = {
        {"none", "purchases=ok\nmember=0\n", false},
        {"free trial", "purchases=ok\nmember=1\nrenewing=1\n", true},
        {"active", "purchases=ok\nmember=1\nrenewing=1\n", true},
        {"grace period (payment retry)", "purchases=ok\nmember=1\nrenewing=1\n", true},
        {"cancelled, inside the paid period", "purchases=ok\nmember=1\nrenewing=0\n", true},
        {"account hold (not listed)", "purchases=ok\nmember=0\n", false},
        {"paused (not listed)", "purchases=ok\nmember=0\n", false},
        {"expired (not listed)", "purchases=ok\nmember=0\n", false},
        {"refunded or revoked (not listed)", "purchases=ok\nmember=0\n", false},
        {"pending purchase", "purchases=ok\nmember=0\npending=1\n", false},
    };
    const Snapshot offline = parsed(snap("billing=unavailable\npurchases=error\ngen=2\n"));
    for (const Case& k : cases) {
        const Snapshot s = parsed(snap(std::string("billing=ready\ngen=1\n") + k.lines + (k.member ? yearly : "")));
        Cache c;
        observe(c, s, kNow);
        CHECK(isMember(c, s, kNow) == k.member);
        CHECK((gateNow(s, c, kNow, false) == Gate::Member) == k.member);
        if (!k.member) CHECK(gateNow(s, c, kNow, false) == Gate::Locked); // (the store answered: no waiting)
        // Then offline: a member stays one inside the 14 days, not after, and not with the clock turned back.
        CHECK(isMember(c, offline, kNow + 13 * kDay) == k.member);
        CHECK(!isMember(c, offline, kNow + kOfflineGraceSeconds + 1));
        Cache later = c;
        observe(later, offline, kNow + 3 * kDay);
        CHECK(!isMember(later, offline, kNow + kDay)); // 2 days back: refused
        if (k.member) CHECK(isMember(later, offline, kNow + 2 * kDay + 1)); // (inside the day of slack)
    }
}

TEST(store_membership_end_is_remembered_for_the_window) {
    Cache c;
    observe(c, parsed(snap(std::string("purchases=ok\nmember=1\nproduct=") + kProductMonthly + "\n")), kNow);
    CHECK(!c.ended);
    observe(c, parsed(snap("purchases=ok\nmember=0\n")), kNow + kDay); // expired, cancelled to the end, refunded
    CHECK(c.ended && c.product.empty() && c.confirmedAt == 0);
    observe(c, parsed(snap(std::string("purchases=ok\nmember=1\nproduct=") + kProductYearly + "\n")), kNow + 2 * kDay);
    CHECK(!c.ended); // resubscribed
    Cache fresh;
    observe(fresh, parsed(snap("purchases=ok\nmember=0\n")), kNow);
    CHECK(!fresh.ended); // never a member here: the first screen, not "ended"
}

TEST(store_snapshot_gen_is_a_bounded_count) {
    CHECK(parsed(snap("gen=7\n")).gen == 7);
    for (const char* bad : {"gen=\n", "gen=-1\n", "gen=1e3\n", "gen=12345678901\n", "gen=0x10\n", "gen= 3\n"})
        CHECK(parsed(snap(bad)).gen == 0);
}

TEST(store_gate_opens_at_once_and_closes_only_at_a_decision_point) {
    const std::string memberLines = std::string("billing=ready\npurchases=ok\nmember=1\nproduct=") + kProductMonthly + "\n";
    // Launch, nothing remembered, the store not answered yet: checking (the input waits), then its answer decides.
    GateLatch g;
    Cache c;
    Snapshot s = parsed(snap("billing=starting\n"));
    CHECK(!gateUpdate(g, s, c, kNow, false) && g.state == Gate::Checking);
    s = parsed(snap("billing=ready\npurchases=ok\ngen=1\nmember=0\n"));
    CHECK(gateUpdate(g, s, c, kNow, false) && g.state == Gate::Locked && !g.deciding);
    // Buying opens it at once, mid-session.
    s = parsed(snap(memberLines + "gen=2\n"));
    observe(c, s, kNow);
    CHECK(gateUpdate(g, s, c, kNow, false) && g.state == Gate::Member);
    // Mid-session, the store says the membership ended (a refresh every 6 hours): it stays open until a decision point.
    s = parsed(snap("billing=ready\npurchases=ok\ngen=3\nmember=0\n"));
    observe(c, s, kNow + 3600);
    CHECK(!gateUpdate(g, s, c, kNow + 3600, false) && g.state == Gate::Member);
    // Back to the front: the answer from before doesn't count, the next one does.
    gateResume(g, s.gen);
    CHECK(!gateUpdate(g, s, c, kNow + 3700, false) && g.state == Gate::Member);
    s.gen = 4;
    CHECK(gateUpdate(g, s, c, kNow + 3700, false) && g.state == Gate::Locked);
}

TEST(store_gate_offline_and_unavailable_never_lock_a_remembered_member) {
    Cache c;
    const Snapshot ok = parsed(snap(std::string("purchases=ok\nmember=1\nproduct=") + kProductYearly + "\ngen=1\n"));
    observe(c, ok, kNow);
    // A later launch with Play unavailable (offline, disabled, an old Play Store): the remembered membership opens it.
    GateLatch g;
    const Snapshot down = parsed(snap("billing=unavailable\npurchases=error\nerror=Play billing 3\ngen=1\n"));
    CHECK(gateUpdate(g, down, c, kNow + 5 * kDay, false) && g.state == Gate::Member);
    // The same after the 14 days: locked, with the reason to show (never silently).
    GateLatch late;
    CHECK(gateUpdate(late, down, c, kNow + 15 * kDay, false) && late.state == Gate::Locked);
    CHECK(!down.error.empty());
    // No answer at all within the wait: decides from memory.
    GateLatch quiet;
    const Snapshot starting = parsed(snap("billing=starting\n"));
    CHECK(!gateUpdate(quiet, starting, c, kNow + kDay, false) || quiet.state == Gate::Member);
    CHECK(quiet.state == Gate::Member);
    GateLatch stranger;
    CHECK(!gateUpdate(stranger, starting, Cache{}, kNow, false) && stranger.state == Gate::Checking);
    CHECK(gateUpdate(stranger, starting, Cache{}, kNow, true) && stranger.state == Gate::Locked);
    // A build without the verification key: nothing verifies, locked (fail closed), with the reason.
    GateLatch nokey;
    CHECK(gateUpdate(nokey, parsed(snap("billing=ready\nkey=missing\npurchases=ok\ngen=1\n")), Cache{}, kNow, false));
    CHECK(nokey.state == Gate::Locked);
}

TEST(store_gate_member_sign_in_opens_at_once_and_closes_only_at_a_decision_point) {
    // The Play build with a signed-in member: the store says no, the token says yes.
    Snapshot s = parsed(snap("billing=ready\npurchases=ok\ngen=1\n"));
    Cache c;
    GateLatch g;
    CHECK(gateUpdate(g, s, c, kNow, false, true) && g.state == Gate::Member);
    // The token runs out mid-session: nothing closes until the app comes back to the front and the store answers again.
    CHECK(!gateUpdate(g, s, c, kNow + kDay, false, false) && g.state == Gate::Member);
    gateResume(g, s.gen);
    CHECK(!gateUpdate(g, s, c, kNow + kDay, false, false) && g.state == Gate::Member);
    s.gen = 2;
    CHECK(gateUpdate(g, s, c, kNow + kDay, false, false) && g.state == Gate::Locked);
}

TEST(store_gate_sign_in_only_build_waits_for_an_answer) {
    // The members' APK: no store at all; each sign-in answer (offline too) counts as an answer.
    GateLatch g;
    Cache c;
    CHECK(!gateUpdate(g, signinOnlySnapshot(0), c, kNow, false, false) && g.state == Gate::Checking);
    CHECK(gateUpdate(g, signinOnlySnapshot(1), c, kNow, false, false) && g.state == Gate::Locked);
    CHECK(gateUpdate(g, signinOnlySnapshot(2), c, kNow, false, true) && g.state == Gate::Member);
    GateLatch slow; // no answer in time: decides from what it holds
    CHECK(gateUpdate(slow, signinOnlySnapshot(0), c, kNow, true, true) && slow.state == Gate::Member);
    GateLatch none;
    CHECK(gateUpdate(none, signinOnlySnapshot(0), c, kNow, true, false) && none.state == Gate::Locked);
    CHECK(!isMember(c, signinOnlySnapshot(5), kNow)); // (the store side never makes a member here)
}

// --- The App Store's side: raw StoreKit facts -> the snapshot (appleSnapshot) -> the gate ---
namespace {
std::string apple(const std::string& lines) { return "sfapple 1\n" + lines; }
std::string txn(const std::string& product, bool verified, int64_t expires, const char* state, bool renews = true,
                bool upgraded = false, bool own = true) {
    return "txn=" + product + "," + (verified ? "1" : "0") + "," + std::to_string(expires) + "," + state + "," +
           (renews ? "1" : "0") + "," + (upgraded ? "1" : "0") + "," + (own ? "1" : "0") + "\n";
}
Snapshot folded(const std::string& raw, int64_t now = kNow) {
    std::string out;
    CHECK(appleSnapshot(raw, now, out).empty());
    return parsed(out);
}
const std::string kAm = kAppleProductMonthly, kAy = kAppleProductYearly;
} // namespace

TEST(apple_fold_a_subscribed_verified_transaction_is_a_member) {
    const Snapshot s = folded(apple("billing=ready\npurchases=ok\ngen=2\nprice.monthly=$5.00\n" + txn(kAm, true, kNow + 10 * kDay, "subscribed")));
    CHECK(s.member && s.product == kAppleProductMonthly && s.renewing && s.priceMonthly == "$5.00" && s.gen == 2);
    CHECK(isYearlyProduct(kAppleProductYearly) && !isYearlyProduct(kAppleProductMonthly));
    Cache c;
    CHECK(isMember(c, s, kNow));
    const Snapshot cancelled = folded(apple("purchases=ok\n" + txn(kAy, true, kNow + kDay, "subscribed", false)));
    CHECK(cancelled.member && cancelled.product == kAppleProductYearly && !cancelled.renewing); // (paid to the end of the period)
}

TEST(apple_fold_lapsed_and_foreign_transactions_are_not) {
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, true, kNow - 1, "subscribed"))).member);        // expired by the clock
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, true, kNow + kDay, "expired"))).member);
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, true, kNow + kDay, "revoked"))).member);       // refunded
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, true, kNow - kDay, "retry"))).member);          // billing retry: locked
    CHECK(!folded(apple("purchases=ok\n" + txn("org.example.other", true, kNow + kDay, "subscribed"))).member); // not our plan
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, true, kNow + kDay, "subscribed", true, false, false))).member); // family-shared
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, false, kNow + kDay, "subscribed"))).member);   // unverified: fails closed
}

TEST(apple_fold_billing_grace_counts_for_a_while) {
    CHECK(folded(apple("purchases=ok\n" + txn(kAm, true, kNow - 2 * kDay, "grace"))).member);
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, true, kNow - (kAppleGraceMaxSeconds / kDay + 1) * kDay, "grace"))).member);
}

TEST(apple_fold_an_upgrade_leaves_the_superseded_one_out) {
    // Monthly -> yearly: the monthly transaction is marked upgraded and still lists; only the yearly one counts.
    const Snapshot s = folded(apple("purchases=ok\n" + txn(kAm, true, kNow + 20 * kDay, "subscribed", true, true) +
                                    txn(kAy, true, kNow + 300 * kDay, "subscribed")));
    CHECK(s.member && s.product == kAppleProductYearly);
    CHECK(!folded(apple("purchases=ok\n" + txn(kAm, true, kNow + 20 * kDay, "subscribed", true, true))).member);
    // Two live ones (a plan change at the period's end): the later expiry names the plan.
    const Snapshot two = folded(apple("purchases=ok\n" + txn(kAm, true, kNow + 5 * kDay, "subscribed") + txn(kAy, true, kNow + 90 * kDay, "subscribed")));
    CHECK(two.product == kAppleProductYearly);
}

TEST(apple_fold_ignores_what_the_glue_must_not_say_and_bad_text) {
    // The raw text can't claim a membership itself, only transactions can.
    CHECK(!folded(apple("purchases=ok\nmember=1\nproduct=" + kAm + "\nrenewing=1\n")).member);
    std::string out;
    CHECK(!appleSnapshot("sfstore 1\n", kNow, out).empty());
    CHECK(!appleSnapshot("", kNow, out).empty());
    CHECK(!appleSnapshot(std::string("sfapple 1\n") + std::string(kAppleRawMax, 'x'), kNow, out).empty());
    CHECK(!folded(apple("purchases=ok\ntxn=" + kAm + ",1,notanumber,subscribed,1,0,1\n")).member); // malformed line skipped
    CHECK(!folded(apple("purchases=ok\ntxn=" + kAm + ",1\n")).member);
    std::string many = "purchases=ok\n";
    for (size_t i = 0; i < kAppleTxnMax; ++i) many += txn(kAm, false, kNow, "expired");
    many += txn(kAm, true, kNow + kDay, "subscribed"); // past the cap: never read
    CHECK(!folded(apple(many)).member);
}

TEST(apple_fold_the_stores_signed_time_is_a_floor_for_the_clock) {
    // A device clock turned back 3 weeks: a transaction signed at kNow keeps the clock from reading earlier than that.
    const int64_t back = kNow - 21 * kDay;
    const std::string raw = apple("purchases=ok\nsigned=" + std::to_string(kNow) + "\n" + txn(kAm, true, kNow + kDay, "subscribed"));
    const Snapshot s = folded(raw, back);
    CHECK(s.clockFloor == kNow && s.member);
    CHECK(!folded(apple("purchases=ok\nsigned=" + std::to_string(kNow) + "\n" + txn(kAm, true, kNow - kDay, "subscribed")), back).member);
    // The offline grace can't be stretched: the remembered membership was confirmed at kNow - 13 days, the clock says 5 days ago,
    // but the store's signed time says now (kNow + 3 days): 16 days > 14.
    Cache c;
    c.confirmedAt = kNow - 13 * kDay;
    c.highestSeen = c.confirmedAt;
    c.product = kAppleProductMonthly;
    Snapshot offline = parsed(snap("billing=ready\npurchases=error\n"));
    CHECK(isMember(c, offline, kNow));
    offline.clockFloor = kNow + 3 * kDay;
    CHECK(!isMember(c, offline, kNow - 5 * kDay));
    CHECK(observe(c, parsed(snap("purchases=error\nfloor=" + std::to_string(kNow + 3 * kDay) + "\n")), kNow - 5 * kDay));
    CHECK(c.highestSeen == kNow + 3 * kDay && clockBehind(c, kNow - 5 * kDay));
}

TEST(apple_fold_a_store_error_keeps_a_fresh_membership_and_no_answer_shows_the_paywall) {
    Cache c;
    const Snapshot ok = folded(apple("billing=ready\npurchases=ok\ngen=1\n" + txn(kAm, true, kNow + kDay, "subscribed")));
    observe(c, ok, kNow);
    // StoreKit errors at the next decision point: the confirmed membership (inside the grace) keeps access.
    const Snapshot err = folded(apple("billing=unavailable\npurchases=error\ngen=2\nerror=offline\n"), kNow + 3 * kDay);
    CHECK(gateNow(err, c, kNow + 3 * kDay, false) == Gate::Member);
    // First launch, never a member, no answer and nothing remembered: the paywall (Locked), never an endless Checking.
    CHECK(gateNow(err, Cache{}, kNow, false) == Gate::Locked);
    const Snapshot silent = folded(apple("billing=ready\npurchases=unknown\n"));
    CHECK(gateNow(silent, Cache{}, kNow, true) == Gate::Locked);
}

// --- The one-time app unlock (kUnlockProduct): the app and nothing else ---
TEST(unlock_snapshot_needs_an_answer_and_is_not_a_membership) {
    const Snapshot s = parsed(snap("billing=ready\npurchases=ok\nunlock=1\nprice.unlock=US$12.34\n"));
    CHECK(s.unlock && s.priceUnlock == "US$12.34" && !s.member);
    CHECK(!isMember(Cache{}, s, kNow) && isUnlocked(Cache{}, s) && mayUseApp(Cache{}, s, kNow)); // (perks stay with members)
    CHECK(!parsed(snap("billing=ready\npurchases=error\nunlock=1\n")).unlock); // (no store answer: the line says nothing)
    CHECK(!parsed(snap("purchases=ok\nunlock=0\n")).unlock);
}

TEST(unlock_gate_opens_for_an_unlock_alone_a_membership_alone_and_both) {
    const Snapshot none = parsed(snap("billing=ready\npurchases=ok\ngen=1\n"));
    const Snapshot unlockOnly = parsed(snap("billing=ready\npurchases=ok\ngen=1\nunlock=1\n"));
    const Snapshot memberOnly = parsed(snap(std::string("billing=ready\npurchases=ok\ngen=1\nmember=1\nproduct=") + kProductYearly + "\n"));
    const Snapshot both = parsed(snap(std::string("billing=ready\npurchases=ok\ngen=1\nunlock=1\nmember=1\nproduct=") + kProductYearly + "\n"));
    CHECK(gateNow(none, Cache{}, kNow, false) == Gate::Locked);
    CHECK(gateNow(unlockOnly, Cache{}, kNow, false) == Gate::Member);
    CHECK(gateNow(memberOnly, Cache{}, kNow, false) == Gate::Member);
    CHECK(gateNow(both, Cache{}, kNow, false) == Gate::Member);
    CHECK(!isMember(Cache{}, unlockOnly, kNow) && isMember(Cache{}, both, kNow));
}

TEST(unlock_is_remembered_with_no_expiry_and_cleared_by_a_store_answer) {
    Cache c;
    CHECK(observe(c, parsed(snap("billing=ready\npurchases=ok\ngen=1\nunlock=1\n")), kNow) && c.unlocked);
    // Offline for a year (and the store down): the remembered unlock keeps the app open, a membership's grace would not.
    const Snapshot down = parsed(snap("billing=unavailable\npurchases=error\ngen=2\n"));
    CHECK(gateNow(down, c, kNow + 365 * kDay, false) == Gate::Member);
    CHECK(isUnlocked(c, down) && !isMember(c, down, kNow + 365 * kDay));
    // Nothing remembered and the store can't be asked: the paywall, never a free app.
    CHECK(gateNow(down, Cache{}, kNow, false) == Gate::Locked);
    // The store answers and no longer lists it (a refund): the memory goes with it.
    CHECK(observe(c, parsed(snap("billing=ready\npurchases=ok\ngen=3\n")), kNow + kDay) && !c.unlocked);
    // A clock turned back can't change what is remembered.
    Cache c2;
    observe(c2, parsed(snap("purchases=ok\nunlock=1\n")), kNow);
    observe(c2, parsed(snap("purchases=ok\n")), kNow - 30 * kDay);
    CHECK(c2.unlocked);
}

TEST(unlock_gate_closes_only_at_a_decision_point_and_never_on_a_buyer) {
    GateLatch g;
    Cache c;
    CHECK(gateUpdate(g, parsed(snap("billing=ready\npurchases=ok\ngen=1\nunlock=1\n")), c, kNow, false) && g.state == Gate::Member);
    observe(c, parsed(snap("purchases=ok\ngen=1\nunlock=1\n")), kNow);
    // The store is unreachable at the next start: the buyer stays in.
    gateResume(g, 1);
    gateUpdate(g, parsed(snap("billing=unavailable\npurchases=error\ngen=2\n")), c, kNow + kDay, false);
    CHECK(g.state == Gate::Member);
}

TEST(apple_fold_the_unlock_transaction) {
    const Snapshot s = folded(apple("billing=ready\npurchases=ok\ngen=1\nprice.unlock=$29.99\n" + txn(kUnlockProduct, true, 0, "owned")));
    CHECK(s.unlock && !s.member && s.priceUnlock == "$29.99");
    CHECK(!folded(apple("purchases=ok\n" + txn(kUnlockProduct, true, 0, "revoked"))).unlock);          // refunded
    CHECK(!folded(apple("purchases=ok\n" + txn(kUnlockProduct, false, 0, "owned"))).unlock);           // unverified: fails closed
    CHECK(!folded(apple("purchases=ok\n" + txn(kUnlockProduct, true, 0, "owned", true, false, false))).unlock); // family-shared
    CHECK(!folded(apple("purchases=ok\nunlock=1\n")).unlock);                                           // the glue can't claim it
    const Snapshot both = folded(apple("purchases=ok\n" + txn(kUnlockProduct, true, 0, "owned") + txn(kAm, true, kNow + kDay, "subscribed")));
    CHECK(both.unlock && both.member && both.product == kAppleProductMonthly);
    CHECK(!isMemberProduct(kUnlockProduct)); // (a membership product list never holds it)
}

// --- The app's own trial (app_trial7: 7 days, once; its clock never goes back) ---

namespace {
Snapshot trialSnap(int64_t start, const std::string& more = "") {
    return parsed(snap("billing=ready\npurchases=ok\ngen=1\ntrial.app=1\n" +
                       (start > 0 ? "trial.start=" + std::to_string(start) + "\n" : std::string()) + more));
}
const Snapshot& noStore() {
    static const Snapshot s = parsed(snap("billing=unavailable\npurchases=error\ngen=2\n"));
    return s;
}
} // namespace

TEST(store_trial_runs_seven_days_and_opens_the_gate) {
    Cache c;
    CHECK(trialState(c, trialSnap(0), kNow) == Trial::None);
    CHECK(gateNow(trialSnap(0), c, kNow, false) == Gate::Locked);
    const Snapshot s = trialSnap(kNow);
    CHECK(s.trialSold && s.trialStart == kNow);
    CHECK(observe(c, s, kNow));
    CHECK(c.trialStart == kNow && c.trialSeen == kNow);
    CHECK(trialState(c, s, kNow) == Trial::Running && trialDaysLeft(c, s, kNow) == 7);
    CHECK(gateNow(s, c, kNow, false) == Gate::Member);
    CHECK(!isMember(c, s, kNow) && !isUnlocked(c, s)); // (a trial is neither)
    CHECK(trialDaysLeft(c, s, kNow + 6 * kDay + 1) == 1);
    CHECK(trialState(c, s, kNow + kTrialSeconds - 1) == Trial::Running);
    CHECK(trialState(c, s, kNow + kTrialSeconds) == Trial::Over);
    CHECK(trialDaysLeft(c, s, kNow + kTrialSeconds) == 0);
    CHECK(gateNow(s, c, kNow + kTrialSeconds, false) == Gate::Locked);
    // Offline, from what the device remembers: the trial still runs, and still ends.
    CHECK(gateNow(noStore(), c, kNow + 3 * kDay, false) == Gate::Member);
    CHECK(gateNow(noStore(), c, kNow + 8 * kDay, false) == Gate::Locked);
    // Owning after the trial opens it again.
    CHECK(gateNow(trialSnap(kNow, "unlock=1\n"), c, kNow + 8 * kDay, false) == Gate::Member);
}

// SCULPTFORGE_STORE_OWN off (the build every release is): whatever the store reports, only a membership opens the app.
TEST(store_members_only_drops_the_trial_the_unlock_and_the_keep) {
    for (const char* offer : {"", "unlock=1\n", "keeper=1\n", "unlock=1\nkeeper=1\nprice.unlock=$1\n"}) {
        Snapshot s = trialSnap(kNow, offer);
        membersOnly(s);
        CHECK(!s.unlock && !s.keeper && !s.trialSold && s.trialStart == 0 && s.trialSeen == 0 && s.priceUnlock.empty());
        Cache c;
        observe(c, s, kNow);
        CHECK(!isUnlocked(c, s) && trialState(c, s, kNow) == Trial::None);
        CHECK(gateNow(s, c, kNow, false) == Gate::Locked);
    }
    Snapshot member = parsed(snap(std::string("purchases=ok\nmember=1\ngen=1\nproduct=") + kProductYearly + "\n"));
    membersOnly(member);
    CHECK(gateNow(member, Cache{}, kNow, false) == Gate::Member);
}

TEST(store_trial_a_clock_set_back_adds_nothing) {
    Cache c;
    const Snapshot s = trialSnap(kNow);
    observe(c, s, kNow);
    observe(c, s, kNow + 5 * kDay); // the latest time it has reached: day 5
    CHECK(trialDaysLeft(c, s, kNow + 5 * kDay) == 2);
    CHECK(trialDaysLeft(c, s, kNow + 5 * kDay - 3600) == 2); // (inside the slack: still running, no day back)
    CHECK(trialState(c, s, kNow) == Trial::ClockWrong);      // five days back: waits for the right date
    CHECK(gateNow(s, c, kNow, false) == Gate::Locked);
    CHECK(trialState(c, s, kNow + 5 * kDay) == Trial::Running);
    observe(c, s, kNow + 8 * kDay); // it ran out
    CHECK(trialState(c, s, kNow) == Trial::Over);            // and stays out, whatever the clock says
    CHECK(trialState(c, noStore(), kNow - 30 * kDay) == Trial::Over);
}

TEST(store_trial_a_clock_that_stands_still_is_used_up_by_running) {
    Cache c;
    const Snapshot s = trialSnap(kNow);
    observe(c, s, kNow);
    bool saved = false;
    for (int hour = 0; hour < 7 * 24; ++hour) saved |= tickTrial(c, kNow, 3600); // the clock never moves
    CHECK(saved);
    CHECK(trialState(c, s, kNow) == Trial::Over);
    Cache fresh;
    CHECK(!tickTrial(fresh, kNow, 3600) && fresh.trialSeen == 0); // (no trial: nothing to use up)
    observe(fresh, s, kNow);
    CHECK(!tickTrial(fresh, kNow + 1, 1)); // (saved every ten minutes, not every second)
}

TEST(store_trial_is_once_and_the_earliest_start_counts) {
    // Reinstalled (nothing remembered): the App Store's own record of the start decides.
    Cache c;
    const Snapshot old = trialSnap(kNow - 30 * kDay);
    CHECK(trialState(c, old, kNow) == Trial::Over);
    observe(c, old, kNow);
    // A later "start" (another account, rewritten preferences) doesn't begin it again.
    const Snapshot again = trialSnap(kNow);
    observe(c, again, kNow);
    CHECK(c.trialStart == kNow - 30 * kDay && trialState(c, again, kNow) == Trial::Over);
    // Play's glue keeps the latest time reached too (it comes back with the backup on a reinstall).
    Cache restored;
    const Snapshot backup = trialSnap(kNow - 8 * kDay, "trial.seen=" + std::to_string(kNow) + "\n");
    CHECK(trialState(restored, backup, kNow - 6 * kDay) == Trial::Over);
    CHECK(parsed(snap("trial.start=soon\ntrial.seen=-1\n")).trialStart == 0);
}

TEST(store_trial_a_first_start_ahead_of_the_clock_waits_for_the_date) {
    // The App Store signs the start with its own time; a device clock days behind it gets no extra days.
    Cache c;
    const Snapshot s = trialSnap(kNow);
    CHECK(trialState(c, s, kNow - 3 * kDay) == Trial::ClockWrong);
    CHECK(trialState(c, s, kNow - 3600) == Trial::Running);
}

TEST(apple_fold_the_trial_transaction_starts_the_trial) {
    const std::string line = std::string("txn=") + kTrialProduct + ",1," + std::to_string(kNow - kDay) + ",owned,0,0,1\n";
    const Snapshot s = folded(apple("purchases=ok\ntrial.app=1\n" + line));
    CHECK(s.trialSold && s.trialStart == kNow - kDay && !s.member && !s.unlock);
    // Only Apple's verified record of this account counts, and the raw text can't write a start of its own.
    CHECK(folded(apple(std::string("purchases=ok\ntxn=") + kTrialProduct + ",0,1000,owned,0,0,1\n")).trialStart == 0);
    CHECK(folded(apple(std::string("purchases=ok\ntxn=") + kTrialProduct + ",1,1000,owned,0,0,0\n")).trialStart == 0);
    CHECK(folded(apple("purchases=ok\ntrial.start=1000\nkeeper=1\n")).trialStart == 0);
}

// --- The keep rule: 4 distinct paid months or 1 paid year, from the App Store's history (anti-gaming rules, 12-13) ---

namespace {
// hist=plan,verified,bought,expires,revoked,upgraded,own,offer,production
std::string paid(const char* plan, int64_t bought, int64_t length, const char* flags = "0,0,1,0,1", const char* verified = "1") {
    return std::string("hist=") + plan + "," + verified + "," + std::to_string(bought) + "," + std::to_string(bought + length) + "," +
           flags + "\n";
}
std::string months(int n, const char* flags = "0,0,1,0,1") { // n renewals, one after the other, ending before kNow
    std::string out;
    for (int i = 0; i < n; ++i) out += paid("m", kNow - (n - i + 1) * 30 * kDay, 30 * kDay, flags);
    return out;
}
bool keeps(const std::string& history) { return folded(apple("purchases=ok\n" + history)).keeper; }
} // namespace

TEST(apple_keeper_four_paid_months_or_one_paid_year) {
    CHECK(!keeps(""));
    CHECK(!keeps(months(3)));
    CHECK(keeps(months(4)));
    CHECK(keeps(months(9)));
    CHECK(keeps(paid("y", kNow - 400 * kDay, 365 * kDay)));
    // Long after the membership ended: the app stays theirs, with no membership.
    const Snapshot s = folded(apple("purchases=ok\n" + months(4)), kNow + 900 * kDay);
    CHECK(s.keeper && !s.member);
    Cache c;
    observe(c, s, kNow);
    CHECK(c.unlocked && isUnlocked(c, noStore()) && !isMember(c, s, kNow));
    CHECK(gateNow(noStore(), c, kNow + 900 * kDay, false) == Gate::Member);
}

TEST(apple_keeper_only_money_actually_paid_counts) {
    const std::string three = months(3);
    const int64_t next = kNow - 20 * kDay; // (after the third month ends at kNow - 30 days)
    CHECK(keeps(three + paid("m", next, 30 * kDay)));
    CHECK(!keeps(three + paid("m", next, 30 * kDay, "0,0,1,1,1")));      // an offer: free trial, discount, code
    CHECK(!keeps(three + paid("m", next, 30 * kDay, "0,0,1,0,0")));      // sandbox or TestFlight
    CHECK(!keeps(three + paid("m", next, 30 * kDay, "0,0,0,0,1")));      // shared by a family
    CHECK(!keeps(three + paid("m", next, 30 * kDay, "0,1,1,0,1")));      // upgraded away (prorated back)
    CHECK(!keeps(three + paid("m", next, 30 * kDay, "0,0,1,0,1", "0"))); // unverified
    CHECK(!keeps(paid("y", next, 365 * kDay, "0,0,1,1,1")));
    CHECK(!keeps(paid("y", next, 365 * kDay, "0,0,1,0,0")));
}

TEST(apple_keeper_a_refund_takes_the_period_out) {
    const int64_t next = kNow - 20 * kDay;
    CHECK(keeps(months(4) + paid("m", next, 30 * kDay, "1,0,1,0,1"))); // five months, one refunded: still four
    CHECK(!keeps(months(3) + paid("m", next, 30 * kDay, "1,0,1,0,1"))); // refunded back to three: gone
    CHECK(!keeps(paid("y", next, 365 * kDay, "1,0,1,0,1")));
    // The remembered ownership goes with the store's next answer.
    Cache c;
    observe(c, folded(apple("purchases=ok\n" + months(4))), kNow);
    CHECK(c.unlocked);
    observe(c, folded(apple("purchases=ok\n" + months(3))), kNow + 60);
    CHECK(!c.unlocked);
}

TEST(apple_keeper_counts_distinct_periods_not_transactions) {
    const int64_t at = kNow - 40 * kDay;
    // The same month charged or listed again, and plan switches inside it, add nothing.
    CHECK(!keeps(paid("m", at, 30 * kDay) + paid("m", at, 30 * kDay) + paid("m", at + kDay, 30 * kDay) +
                 paid("m", at + 9 * kDay, 30 * kDay)));
    // Renewals charged a little before the month ends are still four months.
    std::string early;
    for (int i = 0; i < 4; ++i) early += paid("m", kNow - 200 * kDay + i * 29 * kDay, 30 * kDay);
    CHECK(keeps(early));
    // A "month" of a few days (a proration) is not one.
    CHECK(!keeps(months(3) + paid("m", kNow - 20 * kDay, 5 * kDay)));
    CHECK(!keeps(paid("y", at, 40 * kDay)));
}

TEST(apple_keeper_reads_bad_history_as_nothing_and_is_bounded) {
    CHECK(!keeps("hist=m,1,a,b,0,0,1,0,1\nhist=m\nhist=x,1,1,99999999,0,0,1,0,1\n"));
    std::string many = "purchases=ok\n";
    for (size_t i = 0; i < kAppleHistMax; ++i) many += paid("m", kNow - 40 * kDay, 30 * kDay); // one month, again and again
    many += paid("y", kNow - 400 * kDay, 365 * kDay); // past the cap: never read
    CHECK(many.size() < kAppleRawMax - 10);
    CHECK(!folded(apple(many)).keeper);
    // A keeper flag with no answer from the store is nothing.
    CHECK(!parsed(snap("purchases=error\nkeeper=1\n")).keeper);
}
