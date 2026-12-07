// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/StoreMembership.h"

#include <algorithm>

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

int64_t latest(const Cache& c, int64_t now) { return std::max(now, c.highestSeen); }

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
        } else if (k == "key") {
            s.keyMissing = v == "missing";
        } else if (k == "error") {
            s.error = cleanValue(v);
        }
    }
    if (s.member && s.product.empty()) s.member = false; // (a membership is always one of our two products)
    if (s.purchases != Query::Ok) s.member = false;
    out = std::move(s);
    return "";
}

bool observe(Cache& c, const Snapshot& s, int64_t now) {
    const Cache before = c;
    if (now > c.highestSeen) c.highestSeen = now;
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
    }
    return c.confirmedAt != before.confirmedAt || c.product != before.product || c.ended != before.ended ||
           (c.highestSeen - before.highestSeen) >= 3600; // (the high-water mark is saved at most hourly)
}

bool clockBehind(const Cache& c, int64_t now) { return now < c.highestSeen - kClockSlackSeconds; }

bool isMember(const Cache& c, const Snapshot& s, int64_t now) {
    if (s.purchases == Query::Ok) return s.member;
    if (c.confirmedAt <= 0 || clockBehind(c, now)) return false;
    return now - c.confirmedAt <= kOfflineGraceSeconds && now >= c.confirmedAt - kClockSlackSeconds;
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

Gate gateNow(const Snapshot& s, const Cache& c, int64_t now, bool waitedOut, bool signedIn) {
    if (signedIn || isMember(c, s, now)) return Gate::Member;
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
