// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Membership sold inside a store build (Google Play today; the App Store later): what the store said, what this device
// remembers of it, and what the app allows. Pure and bounded (unit tested on every platform); the store glue is
// app/StoreBilling.cpp, compiled into a billing build only (CMake SCULPTFORGE_STORE_BILLING; docs/design/android-stores.md).
//
// The store side reports a small text snapshot ("sfstore 1" then key=value lines, at most kSnapshotMax bytes): whether
// billing is up, whether the last purchases query answered, whether it holds a verified Member subscription, and the
// store's own price text for the two plans. Purchases are verified (the store's signature) before they reach it.
//
// Access: a member always has everything. Without the cut-over date (the default) everyone does. From the cut-over date
// a non-member is Locked: the app still opens, shows, saves and exports their own files; sculpting asks for the membership.
// Offline (billing not answering): the last confirmed membership holds for kOfflineGraceSeconds, and not at all once the
// clock is more than kClockSlackSeconds behind the latest time this device has seen.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace sf::store {

// The two Member plans' product ids, the same in every store.
inline constexpr const char* kProductMonthly = "org.sculptforge.app.member.monthly";
inline constexpr const char* kProductYearly = "org.sculptforge.app.member.yearly";
inline bool isMemberProduct(std::string_view id) { return id == kProductMonthly || id == kProductYearly; }

inline constexpr size_t kSnapshotMax = 4096;            // bytes; a longer snapshot is refused as a whole
inline constexpr size_t kValueMax = 48;                 // bytes per value (price text, error text), cut on a UTF-8 boundary
inline constexpr int64_t kOfflineGraceSeconds = 7 * 86400;
inline constexpr int64_t kClockSlackSeconds = 86400;
inline constexpr int64_t kRefreshSeconds = 6 * 3600;    // the purchases are asked again this often while the app runs
inline constexpr int64_t kCutoverNoticeSeconds = 30 * 86400; // the notice shows this long before the cut-over date

enum class Billing { Starting, Ready, Unavailable };
enum class Query { Unknown, Ok, Error };   // the last purchases query
enum class Flow { Idle, Open, Done, Cancelled, Error }; // the last purchase window

struct Snapshot {
    Billing billing = Billing::Starting;
    Query purchases = Query::Unknown;
    bool member = false;         // a verified, purchased Member subscription (only meaningful when purchases == Ok)
    std::string product;         // its product id (one of the two above)
    bool renewing = false;       // it renews (false: cancelled, paid until the period ends)
    bool pending = false;        // a purchase waits for payment (not a member yet)
    std::string priceMonthly;    // the store's own text, e.g. "US$4.99" ("" until the store answered)
    std::string priceYearly;
    std::string trialMonthly;    // a free-trial offer's length as ISO 8601 ("P7D"), "" for none
    std::string trialYearly;
    Flow flow = Flow::Idle;
    bool keyMissing = false;     // the build carries no store verification key: nothing can verify (fail closed)
    std::string error;           // the store's last error, short, for the window's small print
};

// "" and `out` filled, else why the text was refused (`out` left as it was). Unknown keys are skipped (newer glue).
std::string parseSnapshot(std::string_view text, Snapshot& out);

// What this device remembers (project.json): when a membership was last confirmed, and the latest time it has seen.
struct Cache {
    int64_t confirmedAt = 0;     // seconds since 1970; 0: never (or a store answer said "not a member" since)
    int64_t highestSeen = 0;
    std::string product;
};

// Folds the store's latest answer in at `now`. True when the cache changed (worth saving).
bool observe(Cache& c, const Snapshot& s, int64_t now);
// The clock reads more than a day before a time this device has already seen.
bool clockBehind(const Cache& c, int64_t now);
// A member now: the store's answer when it answered, else the remembered one inside the offline grace.
bool isMember(const Cache& c, const Snapshot& s, int64_t now);

// A free-trial length the store gives as ISO 8601 ("P7D", "P1W", "P14D") in days; 0 for none or anything else.
int trialDays(std::string_view iso);

// "YYYY-MM-DD" (UTC midnight) as seconds since 1970; -1 for "" or anything else.
int64_t parseCutover(std::string_view date);

enum class Access { Open, Member, Locked };
// `cutoverAt` < 0: no cut-over. The cut-over is judged at the latest of `now` and the highest time seen (no clock trick).
Access access(int64_t cutoverAt, bool member, const Cache& c, int64_t now);
// The cut-over notice is due: a date is set, it's within kCutoverNoticeSeconds or past, and this isn't a member.
bool cutoverNoticeDue(int64_t cutoverAt, bool member, const Cache& c, int64_t now);

} // namespace sf::store
