// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MemberToken.h"

#include "core/Ed25519.h"
#include "core/Sha256.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace sf::membertoken {

namespace {

constexpr char kDomain[] = "sculptforge-member-token-v1"; // + its terminating zero byte, signed too
constexpr size_t kDomainBytes = sizeof(kDomain);           // (includes the \0)

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool hexBytes(std::string_view hex, uint8_t* out, size_t n) {
    if (hex.size() != n * 2) return false;
    for (size_t i = 0; i < n; ++i) {
        const int hi = hexDigit(hex[2 * i]), lo = hexDigit(hex[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = uint8_t(hi << 4 | lo);
    }
    return true;
}

bool keyFromHex(std::string_view hex, uint8_t key[32], bool& has) {
    has = false;
    if (hex.empty()) return true;
    uint8_t k[32];
    if (!hexBytes(hex, k, 32) || !ed25519PublicKeyValid(k)) return false;
    std::memcpy(key, k, 32);
    has = true;
    return true;
}

int64_t readI64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; --i) v = v << 8 | p[i];
    return int64_t(v);
}

int base64urlValue(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
}

std::vector<uint8_t> sha256Bytes(const void* data, size_t size) {
    const std::string hex = sha256Hex(data, size);
    std::vector<uint8_t> out(32);
    hexBytes(hex, out.data(), 32);
    return out;
}

bool clockBehind(const State& s, int64_t now) { return now < std::max(s.highestSeen, s.iat) - kClockSlack; }

// A stored answer body, read again: its token when it is genuine for this install.
bool readStored(const std::string& body, const Keys& keys, const uint8_t install[32], Token& t, std::string& canonical) {
    std::vector<uint8_t> bytes;
    if (body.empty() || !decode(body, bytes).empty() || !verify(bytes, keys, install, t).empty()) return false;
    canonical = encode(bytes);
    return true;
}

// The time to hold a token's end against: a clock behind what was reached doesn't give any of it back.
int64_t reached(const State& s, int64_t now) { return std::max(now, s.highestSeen); }

int64_t ownEnd(const Token& t) { return t.kind == Kind::Own ? t.exp : t.iat + kOwnLifetime; }

bool saysOwned(const Token& t) { return t.kind == Kind::Own || (t.kind == Kind::Grant && (t.flags & kOwned)); }

bool sameMember(const std::string& body, const uint8_t sub[16]) {
    std::vector<uint8_t> bytes;
    return decode(body, bytes).empty() && bytes.size() == kTokenBytes && std::memcmp(sub, bytes.data() + 8, 16) == 0;
}

} // namespace

Keys compiledKeys() {
    Keys k;
    if (!keysFromHex(kKeyCurrentHex, kKeyNextHex, k)) return Keys{}; // (a bad compiled-in key: nothing verifies)
    return k;
}

bool keysFromHex(std::string_view currentHex, std::string_view nextHex, Keys& out) {
    Keys k;
    if (!keyFromHex(currentHex, k.current, k.hasCurrent) || !keyFromHex(nextHex, k.next, k.hasNext)) return false;
    out = k;
    return true;
}

bool installIdValid(std::string_view id) {
    if (id.size() != kInstallIdHex) return false;
    return std::all_of(id.begin(), id.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

void installHash(std::string_view installId, uint8_t out[32]) {
    std::string msg = "sf-install-v1";
    msg.push_back('\0');
    msg.append(installId);
    const std::vector<uint8_t> h = sha256Bytes(msg.data(), msg.size());
    std::memcpy(out, h.data(), 32);
}

std::string decode(std::string_view body, std::vector<uint8_t>& bytes) {
    if (body.size() > kAnswerMax) return "answer too long";
    while (!body.empty() && (body.back() == '\n' || body.back() == '\r' || body.back() == ' ' || body.back() == '\t'))
        body.remove_suffix(1);
    if (body.empty()) return "empty answer";
    if (body.size() % 4 == 1) return "not base64url";
    std::vector<uint8_t> out;
    out.reserve(body.size() * 3 / 4);
    uint32_t acc = 0;
    int bits = 0;
    for (char c : body) {
        const int v = base64urlValue(c);
        if (v < 0) return "not base64url";
        acc = (acc << 6 | uint32_t(v)) & 0xffffff;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(uint8_t(acc >> bits));
        }
    }
    if (bits > 0 && (acc & ((1u << bits) - 1)) != 0) return "not base64url"; // (non-canonical trailing bits)
    bytes = std::move(out);
    return "";
}

std::string encode(const std::vector<uint8_t>& bytes) {
    static constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    out.reserve((bytes.size() * 4 + 2) / 3);
    uint32_t acc = 0;
    int bits = 0;
    for (uint8_t b : bytes) {
        acc = (acc << 8 | b) & 0xffff;
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            out.push_back(kAlphabet[(acc >> bits) & 63]);
        }
    }
    if (bits > 0) out.push_back(kAlphabet[(acc << (6 - bits)) & 63]);
    return out;
}

std::string verify(const std::vector<uint8_t>& bytes, const Keys& keys, const uint8_t install[32], Token& out) {
    if (bytes.size() != kTokenBytes) return "wrong size";
    // The signature first, on the raw bytes, under each key this app has; nothing is read from an unsigned payload except
    // which key it names, and that only to pick the key (a wrong pick fails the check).
    const uint8_t kid = bytes[5];
    const uint8_t* key = kid == 1 && keys.hasCurrent ? keys.current : kid == 2 && keys.hasNext ? keys.next : nullptr;
    if (!key) return "unknown key";
    uint8_t message[kDomainBytes + kPayloadBytes];
    std::memcpy(message, kDomain, kDomainBytes);
    std::memcpy(message + kDomainBytes, bytes.data(), kPayloadBytes);
    if (!ed25519Verify(bytes.data() + kPayloadBytes, message, sizeof(message), key)) return "bad signature";
    const uint8_t* p = bytes.data();
    if (std::memcmp(p, "SFMT", 4) != 0) return "not a member token";
    if (p[4] != 1) return "unknown version";
    if (p[6] != uint8_t(Kind::Grant) && p[6] != uint8_t(Kind::Revoked) && p[6] != uint8_t(Kind::Own)) return "unknown kind";
    Token t;
    t.kid = kid;
    t.kind = Kind(p[6]);
    t.flags = p[7];
    std::memcpy(t.sub, p + 8, 16);
    std::memcpy(t.install, p + 24, 32);
    t.iat = readI64(p + 56);
    t.exp = readI64(p + 64);
    if (std::memcmp(t.install, install, 32) != 0) return "another install";
    if (t.iat <= 0) return "bad time";
    if (t.kind == Kind::Grant && (t.exp <= t.iat || t.exp - t.iat > kMaxLifetime)) return "bad lifetime";
    if (t.kind == Kind::Own && (t.exp <= t.iat || t.exp - t.iat > kOwnLifetime)) return "bad lifetime";
    out = t;
    return "";
}

Answer accept(State& s, std::string_view body, const Keys& keys, const uint8_t install[32], int64_t now) {
    std::vector<uint8_t> bytes;
    Token t;
    if (!decode(body, bytes).empty() || !verify(bytes, keys, install, t).empty()) return Answer::Offline;
    const bool pass = !s.token.empty() || !s.own.empty();
    if ((pass || s.revoked) && t.iat <= s.iat) return Answer::Stale; // (an old answer played back changes nothing)
    static constexpr uint8_t kNoMember[16] = {};
    // Holding a pass: only a refusal for this member ends it. An unknown code's refusal (no member id) or another
    // member's can't, so a refusal someone recorded for this install with any code is no way to lock a member out.
    if (t.kind == Kind::Revoked && pass &&
        (std::memcmp(t.sub, kNoMember, 16) == 0 || !sameMember(s.token.empty() ? s.own : s.token, t.sub)))
        return Answer::Stale;
    // The same for a kind 3 against a membership: it says "not a member" about its own member only.
    if (t.kind == Kind::Own && !s.token.empty() && !sameMember(s.token, t.sub)) return Answer::Stale;
    s.iat = t.iat;
    s.highestSeen = std::max(t.iat, now); // the service's time resets a clock once set forward (newer answers only)
    if (t.kind != Kind::Grant) {
        if (!s.token.empty()) s.ended = true;
        s.token.clear();
        s.exp = 0;
        s.flags = 0;
        s.revoked = t.kind == Kind::Revoked;
    }
    Token o;
    std::string own;
    if (saysOwned(t)) {
        s.own = encode(bytes);
        s.ownExp = ownEnd(t);
    } else if (!(t.kind == Kind::Grant && (t.flags & kOwnUnchecked) && readStored(s.own, keys, install, o, own) && saysOwned(o) &&
                 std::equal(o.sub, o.sub + 16, t.sub))) { // (the service couldn't read it: the same member's stands, to its own end)
        s.own.clear();
        s.ownExp = 0;
    } else {
        s.ownExp = ownEnd(o);
    }
    if (t.kind == Kind::Revoked) return Answer::Revoked;
    if (t.kind == Kind::Own) return Answer::Owned;
    s.token = encode(bytes);
    s.exp = t.exp;
    s.flags = t.flags;
    s.revoked = false;
    s.ended = false;
    return Answer::Granted;
}

bool restore(State& s, const Keys& keys, const uint8_t install[32]) {
    const State before = s;
    Token t, o;
    std::string token, own;
    const bool granted = readStored(s.token, keys, install, t, token) && t.kind == Kind::Grant;
    bool owned = readStored(s.own, keys, install, o, own) && saysOwned(o);
    if (granted) {
        s.token = token;
        s.iat = t.iat; // (the stored fields follow the signed token, never the other way round)
        s.exp = t.exp;
        s.flags = t.flags;
        // The grant is the latest answer: it says owned, or lets an older own of the same member stand, or ends it.
        if (saysOwned(t)) {
            own = token;
            o = t;
            owned = true;
        } else if (!(t.flags & kOwnUnchecked) || o.iat >= t.iat || !std::equal(o.sub, o.sub + 16, t.sub)) {
            owned = false;
        }
    } else if (!s.token.empty()) {
        s.token.clear();
        s.exp = 0;
        s.flags = 0;
    }
    s.own = owned ? own : std::string();
    s.ownExp = owned ? ownEnd(o) : 0;
    if (owned && !granted) s.iat = o.iat;
    return s.token != before.token || s.own != before.own || s.iat != before.iat || s.exp != before.exp || s.flags != before.flags;
}

bool observe(State& s, int64_t now, int64_t ran) {
    const int64_t before = s.highestSeen;
    s.highestSeen = std::max(std::min(before, INT64_MAX - kOwnLifetime) + std::clamp<int64_t>(ran, 0, kOwnLifetime), now);
    return s.highestSeen / 3600 != before / 3600;
}

void clear(State& s) {
    const int64_t seen = s.highestSeen;
    s = State{};
    s.highestSeen = seen;
}

Status status(const State& s, int64_t now) {
    if (s.revoked) return Status::Revoked;
    if (s.token.empty()) return Status::None;
    if (clockBehind(s, now)) return Status::ClockBehind;
    if (reached(s, now) >= s.exp) return Status::Expired;
    return Status::Active;
}

Status ownStatus(const State& s, int64_t now) {
    if (s.revoked || s.own.empty()) return Status::None;
    if (clockBehind(s, now)) return Status::ClockBehind;
    return reached(s, now) >= s.ownExp ? Status::Expired : Status::Active;
}

bool ownNoticeDue(const State& s, int64_t now) {
    return ownStatus(s, now) == Status::Active && s.ownExp - reached(s, now) <= kOwnNoticeBefore;
}

bool noticeDue(const State& s, int64_t now) {
    return status(s, now) == Status::Active && (s.flags & kRenewing) && s.exp - reached(s, now) <= kNoticeBefore;
}

namespace {
std::vector<Device> parseDevices(std::string_view v) {
    std::vector<Device> out;
    while (!v.empty()) {
        const size_t semi = v.find(';');
        std::string_view e = v.substr(0, semi);
        v = semi == std::string_view::npos ? std::string_view() : v.substr(semi + 1);
        const size_t c1 = e.find(','), c2 = c1 == std::string_view::npos ? c1 : e.find(',', c1 + 1);
        if (c2 == std::string_view::npos || out.size() >= kDevicesMax) return {};
        Device d;
        d.id = std::string(e.substr(0, c1));
        const std::string_view seen = e.substr(c1 + 1, c2 - c1 - 1);
        const std::string_view encoded = e.substr(c2 + 1);
        std::vector<uint8_t> name;
        if (d.id.size() != 12 || seen.empty() || seen.size() > 12 || (!encoded.empty() && !decode(encoded, name).empty()))
            return {};
        for (char c : d.id)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return {};
        for (char c : seen) {
            if (c < '0' || c > '9') return {};
            d.lastSeen = d.lastSeen * 10 + (c - '0');
        }
        if (name.size() > kDeviceNameMax) return {};
        for (uint8_t c : name)
            if (c < 0x20 || c > 0x7e) return {};
        d.name.assign(name.begin(), name.end());
        out.push_back(std::move(d));
    }
    return out;
}
} // namespace

std::string parseReport(std::string_view text, Report& out) {
    if (text.size() > kStateMax) return "too long";
    const std::string_view head = "sfsignin 1\n";
    if (text.substr(0, head.size()) != head) return "not a sign-in report";
    Report r;
    text.remove_prefix(head.size());
    while (!text.empty()) {
        const size_t nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view() : text.substr(nl + 1);
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "install") {
            r.install = installIdValid(v) ? std::string(v) : std::string();
        } else if (k == "code") {
            r.hasCode = v == "1";
        } else if (k == "busy") {
            r.busy = v == "1";
        } else if (k == "gen") {
            uint32_t n = 0;
            bool ok = !v.empty() && v.size() <= 9;
            for (char c : v) ok = ok && c >= '0' && c <= '9';
            if (ok)
                for (char c : v) n = n * 10 + uint32_t(c - '0');
            r.gen = ok ? n : 0;
        } else if (k == "net") {
            r.net = v == "ok" ? Net::Ok : v == "offline" ? Net::Offline : v == "limited" ? Net::Limited
                  : v == "devices" ? Net::Devices : v == "newdevices" ? Net::NewDevices : v == "refused" ? Net::Refused
                  : v == "failed" ? Net::Failed : v == "soon" ? Net::Soon : Net::None;
        } else if (k == "removing") {
            r.removing = v == "1";
        } else if (k == "devices") { // id,lastSeen,name-in-base64url;... (anything malformed: the whole list is dropped)
            r.devices = parseDevices(v);
        } else if (k == "body") {
            r.body = v.size() <= kAnswerMax ? std::string(v) : std::string();
        }
    }
    out = std::move(r);
    return "";
}

std::string normalizeCode(std::string_view typed) {
    static constexpr std::string_view kAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    if (typed.size() > 64) return "";
    std::string s;
    for (char c : typed) {
        if (c == ' ' || c == '-' || c == '\t') continue;
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        if (c == 'O') c = '0';
        if (c == 'I' || c == 'L') c = '1';
        if (kAlphabet.find(c) == std::string_view::npos) return "";
        s.push_back(c);
    }
    return s.size() == 26 ? s : "";
}

std::string codeInText(std::string_view text) {
    if (text.size() > 65536) return ""; // (far past any mail)
    // The text as runs of ASCII letters and digits, and what stands between a run and the one before it: only blanks and
    // dashes (they may be parts of one code), with a dash or without; anything else ends a code.
    struct Run {
        std::string text;
        bool joined = false, dashed = false;
    };
    std::vector<Run> runs;
    bool inRun = false, broken = false, dash = false, anyBreak = false;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            if (!inRun) runs.push_back({{}, !runs.empty() && !broken, dash});
            runs.back().text.push_back(char(c));
            inRun = true, broken = false, dash = false, ++i;
            continue;
        }
        inRun = false;
        const std::string_view rest = text.substr(i);
        const auto is = [&](std::string_view s) { return rest.substr(0, s.size()) == s; };
        size_t n = 1;
        if (c == '-') {
            dash = true;
        } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
        } else if (is("\xC2\xA0")) { // no-break space
            n = 2;
        } else if (is("\xC2\xAD")) { // soft hyphen
            n = 2;
        } else if (is("\xE2\x80\x8B") || is("\xE2\x80\x8C") || is("\xE2\x80\x8D") || is("\xEF\xBB\xBF")) { // zero width
            n = 3;
        } else if (rest.size() >= 3 && c == 0xE2 && static_cast<unsigned char>(rest[1]) == 0x80 &&
                   static_cast<unsigned char>(rest[2]) >= 0x90 && static_cast<unsigned char>(rest[2]) <= 0x95) { // U+2010..2015
            dash = true, n = 3;
        } else if (is("\xE2\x88\x92")) { // minus sign
            dash = true, n = 3;
        } else {
            broken = anyBreak = true;
        }
        i += n;
    }
    if (!anyBreak) { // (nothing but the code, grouped any way)
        std::string all;
        for (const Run& r : runs) {
            all += r.text;
            if (all.size() > 64) break;
        }
        if (const std::string code = normalizeCode(all); !code.empty()) return code;
    }
    std::string spaced;
    for (size_t i = 0; i < runs.size(); ++i) {
        if (runs[i].text.size() == 26) {
            if (const std::string code = normalizeCode(runs[i].text); !code.empty()) return code;
        }
        if (i + 5 > runs.size()) continue;
        std::string joined;
        bool fits = true, dashed = true;
        for (size_t k = 0; k < 5 && fits; ++k) {
            const Run& r = runs[i + k];
            fits = r.text.size() == (k == 4 ? 6u : 5u) && (k == 0 || r.joined);
            if (k > 0) dashed = dashed && r.dashed;
            joined += r.text;
        }
        if (!fits) continue;
        const std::string code = normalizeCode(joined);
        if (code.empty()) continue;
        if (dashed) return code;
        if (spaced.empty() && joined.find_first_of("0123456789") != std::string::npos) spaced = code;
    }
    return spaced;
}

} // namespace sf::membertoken
