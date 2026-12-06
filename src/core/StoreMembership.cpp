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
        } else { // the store answered: not (or no longer) a member
            c.confirmedAt = 0;
            c.product.clear();
        }
    }
    return c.confirmedAt != before.confirmedAt || c.product != before.product ||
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

int64_t parseCutover(std::string_view d) {
    if (d.size() != 10 || d[4] != '-' || d[7] != '-') return -1;
    int v[3] = {0, 0, 0};
    const size_t start[3] = {0, 5, 8}, len[3] = {4, 2, 2};
    for (int i = 0; i < 3; ++i)
        for (size_t k = 0; k < len[i]; ++k) {
            const char ch = d[start[i] + k];
            if (ch < '0' || ch > '9') return -1;
            v[i] = v[i] * 10 + (ch - '0');
        }
    const int y = v[0], m = v[1], day = v[2];
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    if (y < 2026 || y > 2100 || m < 1 || m > 12 || day < 1 || day > kDays[m - 1] + (m == 2 && leap ? 1 : 0)) return -1;
    // Days since 1970 (Howard Hinnant's days_from_civil).
    const int yy = y - (m <= 2 ? 1 : 0);
    const int era = yy / 400, yoe = yy - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t(era) * 146097 + doe - 719468) * 86400;
}

Access access(int64_t cutoverAt, bool member, const Cache& c, int64_t now) {
    if (member) return Access::Member;
    if (cutoverAt < 0 || latest(c, now) < cutoverAt) return Access::Open;
    return Access::Locked;
}

bool cutoverNoticeDue(int64_t cutoverAt, bool member, const Cache& c, int64_t now) {
    return cutoverAt >= 0 && !member && latest(c, now) >= cutoverAt - kCutoverNoticeSeconds;
}

} // namespace sf::store
