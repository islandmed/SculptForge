// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/StoreMembership.h"

#include <algorithm>
#include <vector>

namespace sf::store {

namespace {

// At most kValueMax bytes, no control characters, never a cut UTF-8 sequence.
std::string cleanValue(std::string_view v) {
    std::string out;
    for (const char ch : v) {
        const auto b = static_cast<unsigned char>(ch);
        if (b < 0x20 || b == 0x7f) continue;
        out += ch;
    }
    if (out.size() > kValueMax) {
        size_t n = kValueMax;
        while (n > 0 && (static_cast<unsigned char>(out[n]) & 0xC0) == 0x80) --n; // (back to a character's first byte)
        out.resize(n);
    }
    return out;
}

bool flag(std::string_view v) { return v == "1"; }

bool number(std::string_view v, int64_t& n) {
    if (v.empty() || v.size() > 11) return false;
    n = 0;
    for (const char ch : v) {
        if (ch < '0' || ch > '9') return false;
        n = n * 10 + (ch - '0');
    }
    return true;
}

// The earliest start either side knows (0: neither).
int64_t trialStartOf(const Cache& c, const Snapshot& s) {
    if (c.trialStart <= 0) return std::max<int64_t>(s.trialStart, 0);
    return s.trialStart > 0 ? std::min(c.trialStart, s.trialStart) : c.trialStart;
}

} // namespace

std::string parseSnapshot(std::string_view text, Snapshot& out) {
    if (text.size() > kSnapshotMax) return "too long";
    if (text.substr(0, 10) != "sfstore 1\n") return "not a store snapshot";
    Snapshot s;
    size_t at = 10;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string_view::npos) end = text.size();
        const std::string_view line = text.substr(at, end - at);
        at = end + 1;
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "billing") {
            if (v == "ready") s.billing = Billing::Ready;
            else if (v == "unavailable") s.billing = Billing::Unavailable;
            else s.billing = Billing::Starting;
        } else if (k == "purchases") {
            s.purchases = v == "ok" ? Query::Ok : v == "error" ? Query::Error : Query::Unknown;
        } else if (k == "gen") {
            uint64_t n = 0;
            bool ok = !v.empty() && v.size() <= 9;
            for (const char ch : v) ok = ok && ch >= '0' && ch <= '9';
            if (ok)
                for (const char ch : v) n = n * 10 + uint64_t(ch - '0');
            s.gen = ok ? uint32_t(n) : 0;
        } else if (k == "member") {
            s.member = flag(v);
        } else if (k == "unlock") {
            s.unlock = flag(v);
        } else if (k == "keeper") {
            s.keeper = flag(v);
        } else if (k == "trial.app") {
            s.trialSold = flag(v);
        } else if (k == "trial.start" || k == "trial.seen") {
            int64_t n = 0;
            (k == "trial.start" ? s.trialStart : s.trialSeen) = number(v, n) ? n : 0;
        } else if (k == "price.unlock") {
            s.priceUnlock = cleanValue(v);
        } else if (k == "product") {
            s.product = isMemberProduct(v) ? std::string(v) : std::string();
        } else if (k == "renewing") {
            s.renewing = flag(v);
        } else if (k == "pending") {
            s.pending = flag(v);
        } else if (k == "price.monthly") {
            s.priceMonthly = cleanValue(v);
        } else if (k == "price.yearly") {
            s.priceYearly = cleanValue(v);
        } else if (k == "trial.monthly") {
            s.trialMonthly = cleanValue(v);
        } else if (k == "trial.yearly") {
            s.trialYearly = cleanValue(v);
        } else if (k == "flow") {
            s.flow = v == "open" ? Flow::Open : v == "done" ? Flow::Done : v == "cancelled" ? Flow::Cancelled
                   : v == "error" ? Flow::Error : Flow::Idle;
        } else if (k == "floor") {
            int64_t n = 0;
            s.clockFloor = number(v, n) ? n : 0;
        } else if (k == "key") {
            s.keyMissing = v == "missing";
        } else if (k == "env") {
            s.environment = cleanValue(v);
        } else if (k == "error") {
            s.error = cleanValue(v);
        }
    }
    if (s.member && s.product.empty()) s.member = false; // (a membership is always one of our two products)
    if (s.purchases != Query::Ok) s.member = s.unlock = s.keeper = false;
    out = std::move(s);
    return "";
}

void membersOnly(Snapshot& s) {
    s.unlock = s.keeper = s.trialSold = false;
    s.trialStart = s.trialSeen = 0;
    s.priceUnlock.clear();
}

bool observe(Cache& c, const Snapshot& s, int64_t now) {
    const Cache before = c;
    now = std::max(now, s.clockFloor); // (a clock turned back can't hide behind what the store signed)
    if (now > c.highestSeen) c.highestSeen = now;
    c.trialStart = trialStartOf(c, s); // (the glue's own record: no store answer needed)
    if (c.trialStart > 0) c.trialSeen = std::max({c.trialSeen, s.trialSeen, now});
    if (s.purchases == Query::Ok && !clockBehind(c, now)) {
        if (s.member) {
            c.confirmedAt = now;
            c.product = s.product;
            c.ended = false;
        } else { // the store answered: not (or no longer) a member
            if (!c.product.empty()) c.ended = true;
            c.confirmedAt = 0;
            c.product.clear();
        }
        c.unlocked = s.unlock || s.keeper; // (the store answered: the app is owned or it isn't)
    }
    return c.confirmedAt != before.confirmedAt || c.product != before.product || c.ended != before.ended ||
           c.unlocked != before.unlocked || c.trialStart != before.trialStart ||
           c.trialSeen / 600 != before.trialSeen / 600 || // (the trial's time: every ten minutes)
           (c.highestSeen - before.highestSeen) >= 3600; // (the high-water mark is saved at most hourly)
}

bool clockBehind(const Cache& c, int64_t now) { return now < c.highestSeen - kClockSlackSeconds; }

bool isMember(const Cache& c, const Snapshot& s, int64_t now) {
    now = std::max(now, s.clockFloor);
    if (s.purchases == Query::Ok) return s.member;
    if (c.confirmedAt <= 0 || clockBehind(c, now)) return false;
    return now - c.confirmedAt <= kOfflineGraceSeconds && now >= c.confirmedAt - kClockSlackSeconds;
}

bool isUnlocked(const Cache& c, const Snapshot& s) { return s.purchases == Query::Ok ? s.unlock || s.keeper : c.unlocked; }

Trial trialState(const Cache& c, const Snapshot& s, int64_t now) {
    const int64_t start = trialStartOf(c, s);
    if (start <= 0) return Trial::None;
    now = std::max(now, s.clockFloor);
    const int64_t reached = std::max({c.trialSeen, s.trialSeen, start});
    if (std::max(reached, now) - start >= kTrialSeconds) return Trial::Over;
    return now < reached - kClockSlackSeconds ? Trial::ClockWrong : Trial::Running;
}

int trialDaysLeft(const Cache& c, const Snapshot& s, int64_t now) {
    if (trialState(c, s, now) != Trial::Running) return 0;
    const int64_t start = trialStartOf(c, s);
    const int64_t used = std::max({c.trialSeen, s.trialSeen, start, now, s.clockFloor}) - start;
    return int((kTrialSeconds - used + 86399) / 86400);
}

bool tickTrial(Cache& c, int64_t now, int64_t ran) {
    if (c.trialStart <= 0 || ran <= 0) return false;
    const int64_t before = c.trialSeen;
    c.trialSeen = std::max(c.trialSeen + std::min(ran, kTrialSeconds), now);
    return c.trialSeen / 600 != before / 600;
}

bool mayUseApp(const Cache& c, const Snapshot& s, int64_t now) {
    return isMember(c, s, now) || isUnlocked(c, s) || trialState(c, s, now) == Trial::Running;
}

int trialDays(std::string_view iso) {
    if (iso.size() < 3 || iso.size() > 5 || iso[0] != 'P') return 0;
    int n = 0;
    for (size_t i = 1; i + 1 < iso.size(); ++i) {
        if (iso[i] < '0' || iso[i] > '9') return 0;
        n = n * 10 + (iso[i] - '0');
    }
    const char unit = iso.back();
    return unit == 'D' ? n : unit == 'W' ? n * 7 : 0;
}

namespace {

std::vector<std::string_view> splitOn(std::string_view v, char sep) {
    std::vector<std::string_view> out;
    size_t at = 0;
    for (;;) {
        const size_t e = v.find(sep, at);
        out.push_back(v.substr(at, e == std::string_view::npos ? std::string_view::npos : e - at));
        if (e == std::string_view::npos) return out;
        at = e + 1;
    }
}

// The keep rule's periods (the `hist=` lines that are money actually paid), and whether they reach it.
struct Period { bool yearly = false; int64_t from = 0, to = 0; };
constexpr int64_t kMonthAtLeast = 20 * 86400, kYearAtLeast = 300 * 86400; // (a shorter "period" is no paid month or year)
constexpr int64_t kRenewalSlack = 3 * 86400;                              // (a renewal is charged up to a day early)

bool keeps(std::vector<Period>& paid) {
    std::sort(paid.begin(), paid.end(), [](const Period& a, const Period& b) { return a.from < b.from; });
    int months = 0;
    int64_t coveredTo = 0;
    for (const Period& p : paid) {
        if (p.yearly) return true;
        if (p.from < coveredTo - kRenewalSlack) continue; // (the same month again: a plan switch or a second charge)
        ++months;
        coveredTo = p.to;
    }
    return months >= kKeeperMonths;
}

} // namespace

std::string appleSnapshot(std::string_view raw, int64_t now, std::string& out) {
    if (raw.size() > kAppleRawMax) return "too long";
    if (raw.substr(0, 10) != "sfapple 1\n") return "not an App Store snapshot";
    std::string pass;      // the lines that go through as they are
    int64_t floor = 0;
    struct Txn { std::string product; int64_t expires = 0; bool renews = false; };
    std::vector<Txn> counted;
    bool unlock = false;
    int64_t trialStart = 0;
    std::vector<Period> paid;
    size_t seen = 0, history = 0;
    size_t at = 10;
    while (at < raw.size()) {
        size_t end = raw.find('\n', at);
        if (end == std::string_view::npos) end = raw.size();
        const std::string_view line = raw.substr(at, end - at);
        at = end + 1;
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "member" || k == "product" || k == "renewing" || k == "floor" || k == "unlock" || k == "keeper" ||
            k == "trial.start" || k == "trial.seen")
            continue; // (only this fold says who is a member, an owner or on trial)
        if (k == "signed") {
            int64_t n = 0;
            if (number(v, n)) floor = std::max(floor, n);
            continue;
        }
        if (k == "hist") {
            if (++history > kAppleHistMax) continue;
            const std::vector<std::string_view> f = splitOn(v, ',');
            int64_t from = 0, to = 0;
            if (f.size() != 9 || (f[0] != "m" && f[0] != "y") || !number(f[2], from) || !number(f[3], to)) continue;
            const bool yearly = f[0] == "y";
            if (f[1] == "1" && f[4] == "0" && f[5] == "0" && f[6] == "1" && f[7] == "0" && f[8] == "1" &&
                to - from >= (yearly ? kYearAtLeast : kMonthAtLeast))
                paid.push_back({yearly, from, to});
            continue;
        }
        if (k != "txn") {
            pass += line;
            pass += '\n';
            continue;
        }
        if (++seen > kAppleTxnMax) continue;
        const std::vector<std::string_view> f = splitOn(v, ',');
        int64_t expires = 0;
        if (f.size() != 7 || !number(f[2], expires)) continue; // (product,verified,expires,state,renews,upgraded,own)
        const bool verified = f[1] == "1", renews = f[4] == "1", upgraded = f[5] == "1", own = f[6] == "1";
        const bool grace = f[3] == "grace";
        const int64_t t = std::max(now, floor);
        if (f[0] == kUnlockProduct) { // the one-time unlock: verified, ours (not family-shared), "owned" (a refund says "revoked")
            if (verified && own && f[3] == "owned") unlock = true;
            continue;
        }
        if (f[0] == kTrialProduct) { // the trial, whatever became of it since: it was used
            if (verified && own && expires > 0 && (trialStart == 0 || expires < trialStart)) trialStart = expires;
            continue;
        }
        if (!verified || upgraded || !own || !isMemberProduct(f[0])) continue;
        if (f[3] == "subscribed" ? expires <= t : !(grace && t < expires + kAppleGraceMaxSeconds)) continue;
        counted.push_back({std::string(f[0]), expires, renews});
    }
    std::string text = "sfstore 1\n" + pass;
    if (floor > 0) text += "floor=" + std::to_string(floor) + "\n";
    if (unlock) text += "unlock=1\n";
    if (keeps(paid)) text += "keeper=1\n";
    if (trialStart > 0) text += "trial.start=" + std::to_string(trialStart) + "\n";
    if (!counted.empty()) {
        const Txn* best = &counted[0];
        for (const Txn& t : counted)
            if (t.expires > best->expires) best = &t;
        text += "member=1\nproduct=" + best->product + "\nrenewing=" + (best->renews ? "1" : "0") + "\n";
    }
    if (text.size() > kSnapshotMax) return "too long";
    out = std::move(text);
    return "";
}

Gate gateNow(const Snapshot& s, const Cache& c, int64_t now, bool waitedOut, bool signedIn) {
    if (signedIn || mayUseApp(c, s, now)) return Gate::Member;
    if (s.purchases == Query::Ok) return Gate::Locked; // the store answered: no membership
    if (s.keyMissing || s.billing == Billing::Unavailable || s.purchases == Query::Error || waitedOut)
        return Gate::Locked; // can't be asked, and nothing remembered (the window says why)
    return Gate::Checking;
}

void gateResume(GateLatch& g, uint32_t gen) {
    g.deciding = true;
    g.afterGen = gen;
}

bool gateUpdate(GateLatch& g, const Snapshot& s, const Cache& c, int64_t now, bool waitedOut, bool signedIn) {
    const Gate before = g.state;
    const Gate fresh = gateNow(s, c, now, waitedOut, signedIn);
    const bool newAnswer = s.gen > g.afterGen;
    if (fresh == Gate::Member) g.state = Gate::Member; // (opening never waits)
    if (g.deciding && (newAnswer || waitedOut) && fresh != Gate::Checking) {
        g.state = fresh;
        g.deciding = false;
    }
    return g.state != before;
}

Snapshot signinOnlySnapshot(uint32_t answers) {
    Snapshot s;
    s.billing = Billing::Ready;
    s.gen = answers;
    s.purchases = answers > 0 ? Query::Ok : Query::Unknown;
    return s;
}

} // namespace sf::store
