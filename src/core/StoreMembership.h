// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Membership sold inside a store build (Google Play today; the App Store later): what the store said, what this device
// remembers of it, and whether the members-only gate lets the person in. Pure and bounded (unit tested on every platform);
// the store glue is app/StoreBilling.cpp, compiled into a billing build only (CMake SCULPTFORGE_STORE_BILLING;
// docs/design/android-stores.md). Nothing here knows which store or build it serves, so another flavour can reuse it.
//
// The store side reports a small text snapshot ("sfstore 1" then key=value lines, at most kSnapshotMax bytes): whether
// billing is up, whether the last purchases query answered (and how many answers there have been: `gen`), whether it
// holds a verified Member subscription, and the store's own price and trial text for the two plans. Purchases are verified
// (the store's signature, package and product) before they reach it.
//
// A member is someone the store's latest answer lists with a purchased Member subscription: a free trial, a paid period, a
// cancelled one still inside the period it paid for, and the store's billing grace all count; an account on hold, a paused,
// expired, refunded or revoked subscription is no longer listed, and a pending purchase is not one yet. While the store
// doesn't answer, the last confirmed membership holds for kOfflineGraceSeconds, and not at all once the clock reads more than
// kClockSlackSeconds before the latest time this device has seen.
//
// The gate (CMake SCULPTFORGE_STORE_GATE, a store build that needs a membership or the app unlock) opens at once when someone becomes a member, and closes
// only at a decision point (the app starting or coming back to the front) on a store answer given after it: never in the
// middle of a session. Locked, the app still opens, shows, saves and exports the person's own files.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace sf::store {

// The two Member plans' product ids: Google Play's, and the App Store's (the iPad's own subscription group).
inline constexpr const char* kProductMonthly = "org.sculptforge.app.member.monthly";
inline constexpr const char* kProductYearly = "org.sculptforge.app.member.yearly";
inline constexpr const char* kAppleProductMonthly = "app.sculptforge.ipad.member.monthly";
inline constexpr const char* kAppleProductYearly = "app.sculptforge.ipad.member.yearly";
inline bool isMemberProduct(std::string_view id) {
    return id == kProductMonthly || id == kProductYearly || id == kAppleProductMonthly || id == kAppleProductYearly;
}
inline bool isYearlyProduct(std::string_view id) { return id == kProductYearly || id == kAppleProductYearly; }
// The one-time app unlock (a non-consumable on the App Store, a managed one-time product on Google Play; the same id on both):
// the app itself and nothing else. It is not a membership: no betas, votes, requests or credits come with it (isMember never
// counts it), it never expires and the store never takes it back except by a refund.
inline constexpr const char* kUnlockProduct = "app_unlock";

inline constexpr size_t kSnapshotMax = 4096;            // bytes; a longer snapshot is refused as a whole
inline constexpr size_t kValueMax = 48;                 // bytes per value (price text, error text), cut on a UTF-8 boundary
inline constexpr int64_t kOfflineGraceSeconds = 14 * 86400;
inline constexpr int64_t kClockSlackSeconds = 86400;
inline constexpr int64_t kRefreshSeconds = 6 * 3600;    // the purchases are asked again this often while the app runs
inline constexpr double kDecideWaitSeconds = 10.0;      // a decision point with no store answer decides from memory after this

enum class Billing { Starting, Ready, Unavailable };
enum class Query { Unknown, Ok, Error };   // the last purchases query
enum class Flow { Idle, Open, Done, Cancelled, Error }; // the last purchase window

struct Snapshot {
    Billing billing = Billing::Starting;
    Query purchases = Query::Unknown;
    int64_t clockFloor = 0;      // the newest time the store itself signed (the App Store's verified transactions): a floor for "now"
    uint32_t gen = 0;            // purchases answers so far, this run (0: none yet); non-numeric or huge: 0
    bool member = false;         // a verified, purchased Member subscription (only when purchases == Ok)
    std::string product;         // its product id (one of the two above)
    bool renewing = false;       // it renews (false: cancelled, paid until the period ends)
    bool pending = false;        // a purchase waits for payment (not a member yet)
    std::string priceMonthly;    // the store's own text, e.g. "US$4.99" ("" until the store answered)
    std::string priceYearly;
    std::string priceUnlock;     // the unlock's price text ("" until the store answered, or when the store doesn't sell it yet)
    bool unlock = false;         // a verified, purchased app unlock (only when purchases == Ok)
    std::string trialMonthly;    // a free-trial offer's length as ISO 8601 ("P7D"), "" for none (or used up)
    std::string trialYearly;
    Flow flow = Flow::Idle;
    bool keyMissing = false;     // the build carries no store verification key: nothing can verify (fail closed)
    std::string environment;     // the App Store's environment ("Sandbox" in TestFlight and the simulator): shown to testers, never required
    std::string error;           // the store's last error, short, for the window's small print
};

// "" and `out` filled, else why the text was refused (`out` left as it was). Unknown keys are skipped (newer glue);
// a repeated key: the last one counts.
std::string parseSnapshot(std::string_view text, Snapshot& out);

// --- The App Store's side (the iPad: StoreKit 2, src/app/IosStoreKit.swift) ---
// The Swift glue reports raw facts as text ("sfapple 1", then the snapshot's own lines and one `txn=` line per transaction it
// found: product,verified,expires,state,renews,upgraded,own); this folds them into the snapshot above, so every rule of who is a
// member is C++ and unit tested; the Swift side holds no policy. Only verified transactions of our two plans, bought by this
// account itself (not shared by a family), not superseded by an upgrade, in the `subscribed` state, or in Apple's billing
// grace (`grace`, at most kAppleGraceMaxSeconds past the expiry), count. Billing retry, expired and revoked ones do not.
inline constexpr int64_t kAppleGraceMaxSeconds = 16 * 86400;
inline constexpr size_t kAppleTxnMax = 16; // transactions read; the rest are ignored
// "" and `out` filled with the "sfstore 1" snapshot text, else why the raw text was refused.
std::string appleSnapshot(std::string_view raw, int64_t now, std::string& out);

// What this device remembers (project.json): when a membership was last confirmed, the latest time it has seen, and
// whether a membership it knew has ended since (the gate then says so).
struct Cache {
    int64_t confirmedAt = 0;     // seconds since 1970; 0: never (or a store answer said "not a member" since)
    int64_t highestSeen = 0;
    std::string product;
    bool ended = false;          // was a member here, and the store's answer no longer lists it
    bool unlocked = false;       // the store listed the app unlock (kept until a store answer no longer lists it: no expiry)
};

// Folds the store's latest answer in at `now`. True when the cache changed (worth saving).
bool observe(Cache& c, const Snapshot& s, int64_t now);
// The clock reads more than a day before a time this device has already seen.
bool clockBehind(const Cache& c, int64_t now);
// A member now: the store's answer when it answered, else the remembered one inside the offline grace.
bool isMember(const Cache& c, const Snapshot& s, int64_t now);

// The app unlock is owned now: the store's answer when it answered, else the remembered one (no grace limit: a purchase
// doesn't lapse, so an offline device keeps working; the next store answer settles it).
bool isUnlocked(const Cache& c, const Snapshot& s);
// Someone who may use the app: a member (isMember) or an unlock owner.
bool mayUseApp(const Cache& c, const Snapshot& s, int64_t now);

// A free-trial length the store gives as ISO 8601 ("P7D", "P1W", "P14D") in days; 0 for none or anything else.
int trialDays(std::string_view iso);

// --- The members-only gate ---
enum class Gate { Checking, Member, Locked }; // (Member: let in: a member, an unlock owner or a signed-in member)
// What the gate would say from this answer alone: Member, Locked (the store said no, or can't be asked and nothing is
// remembered), or Checking (still waiting for the store; `waitedOut`: long enough, decide from what is known).
// `signedIn`: a member through member sign-in (core/MemberToken.h, a valid token now) counts like a store membership.
Gate gateNow(const Snapshot& s, const Cache& c, int64_t now, bool waitedOut, bool signedIn = false);
struct GateLatch {
    Gate state = Gate::Checking;
    bool deciding = true;        // a decision point waits for a store answer newer than `afterGen`
    uint32_t afterGen = 0;
};
// The app comes back to the front: the next store answer may close the gate (`gen`: the snapshot's answers so far).
void gateResume(GateLatch& g, uint32_t gen);
// Applies the latest answer: a membership opens the gate at once; anything else changes it only while deciding, on an
// answer newer than the decision point (or once it waited out). True when the state changed.
bool gateUpdate(GateLatch& g, const Snapshot& s, const Cache& c, int64_t now, bool waitedOut, bool signedIn = false);
// A build with member sign-in and no store (the members' sideloaded APK): the snapshot the gate reads, where `gen` counts the
// sign-in service's answers (each one, offline included, is an answer for a decision point) and the store side says
// "answered, no store membership", so only `signedIn` lets someone in.
Snapshot signinOnlySnapshot(uint32_t answers);

} // namespace sf::store
