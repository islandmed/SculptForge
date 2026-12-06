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

TEST(store_member_is_remembered_offline_for_a_week) {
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

TEST(store_cutover_date_parses_strictly) {
    CHECK(parseCutover("") == -1);
    CHECK(parseCutover("2027-03-01") == 1803859200);
    CHECK(parseCutover("2028-02-29") > 0);   // a leap day
    CHECK(parseCutover("2027-02-29") == -1); // not one
    for (const char* bad : {"2027-3-01", "2027/03/01", "2027-13-01", "2027-00-10", "2027-04-31", "1999-01-01", "２０２７-01-01",
                            "2027-03-01 ", "abcd-ef-gh"})
        CHECK(parseCutover(bad) == -1);
}

TEST(store_trial_length_reads_days_and_weeks) {
    CHECK(trialDays("P7D") == 7 && trialDays("P1W") == 7 && trialDays("P14D") == 14 && trialDays("P2W") == 14);
    for (const char* bad : {"", "P", "PD", "P1M", "P1Y", "7D", "P-1D", "P99999D", "P1W1D"}) CHECK(trialDays(bad) == 0);
}

TEST(store_access_is_open_until_the_cutover) {
    const Cache none;
    // No cut-over (the default build): everyone has everything, member or not.
    CHECK(access(-1, false, none, kNow) == Access::Open);
    CHECK(access(-1, true, none, kNow) == Access::Member);
    CHECK(!cutoverNoticeDue(-1, false, none, kNow));
    const int64_t at = kNow + 40 * kDay;
    CHECK(access(at, false, none, kNow) == Access::Open);
    CHECK(!cutoverNoticeDue(at, false, none, kNow));               // more than 30 days ahead: no notice yet
    CHECK(cutoverNoticeDue(at, false, none, kNow + 10 * kDay));    // 30 days ahead: the notice
    CHECK(!cutoverNoticeDue(at, true, none, kNow + 10 * kDay));    // never for a member
    CHECK(access(at, false, none, at - 1) == Access::Open);
    CHECK(access(at, false, none, at) == Access::Locked);
    CHECK(access(at, true, none, at + kDay) == Access::Member);
    // Turning the clock back doesn't reopen it: the latest time seen counts.
    Cache seen;
    seen.highestSeen = at + kDay;
    CHECK(access(at, false, seen, kNow) == Access::Locked);
}
