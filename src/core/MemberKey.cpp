// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MemberKey.h"

#include "core/Ed25519.h"

#include <cstring>

namespace sf::memberkey {

namespace {

constexpr char kAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
constexpr char kDomain[] = "sculptforge-member-key-v1"; // + its terminating NUL, signed too
constexpr uint8_t kMagic[4] = {'S', 'F', 'M', 'K'};
constexpr size_t kHeader = 6;    // magic, version, code length
constexpr size_t kSignature = 64;
constexpr size_t kMaxBytes = kHeader + kMemberCodeMax + 2 + kSignature;

int digit(char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    if (c == 'O') return 0;
    if (c == 'I' || c == 'L') return 1;
    for (int i = 0; i < 32; ++i)
        if (kAlphabet[i] == c) return i;
    return -1;
}

bool hexKey(const char* hex, uint8_t key[32]) {
    if (!hex || std::strlen(hex) != 64) return false;
    for (size_t i = 0; i < 64; ++i) {
        const char c = hex[i];
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0) return false;
        key[i / 2] = uint8_t(i % 2 ? (key[i / 2] << 4) | v : v);
    }
    return true;
}

bool codeChar(uint8_t c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; }

} // namespace

int dayFromUnix(int64_t unixSeconds) {
    constexpr int64_t kSpan = int64_t(1000000) * 86400; // (clamped first: no overflow for any clock value)
    const int64_t t = unixSeconds > kMemberKeyEpoch + kSpan ? kMemberKeyEpoch + kSpan
                      : unixSeconds < kMemberKeyEpoch - kSpan ? kMemberKeyEpoch - kSpan : unixSeconds;
    const int64_t d = t - kMemberKeyEpoch;
    return int(d >= 0 ? d / 86400 : -((-d + 86399) / 86400));
}

std::string decodeText(std::string_view text, std::vector<uint8_t>& bytes) {
    bytes.clear();
    if (text.size() > kMemberKeyMaxText) return "too long";
    // The base32 digits, without the separators (spaces, tabs, line breaks and dashes) and the "SFMK" prefix.
    std::string digits;
    digits.reserve(text.size());
    for (const char c : text) {
        if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        digits.push_back(c);
    }
    if (digits.size() < 4) return "not a member key";
    for (size_t i = 0; i < 4; ++i)
        if (char(digits[i] & ~0x20) != "SFMK"[i]) return "not a member key"; // (any case)
    digits.erase(0, 4);
    // n digits hold floor(5n / 8) bytes; a canonical text has exactly ceil(8 bytes / 5) digits and zero padding bits.
    const size_t n = digits.size();
    const size_t count = n * 5 / 8;
    if (count == 0 || count > kMaxBytes || (count * 8 + 4) / 5 != n) return "wrong length";
    uint32_t acc = 0;
    int bits = 0;
    bytes.reserve(count);
    for (const char c : digits) {
        const int v = digit(c);
        if (v < 0) {
            bytes.clear();
            return "unexpected character";
        }
        acc = (acc << 5) | uint32_t(v);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            bytes.push_back(uint8_t(acc >> bits));
            acc &= (1u << bits) - 1;
        }
    }
    if (acc != 0 || bytes.size() != count) { // (bits left over must be zero: one text per key)
        bytes.clear();
        return "wrong length";
    }
    return "";
}

std::string encodeText(const std::vector<uint8_t>& bytes) {
    std::string digits;
    uint32_t acc = 0;
    int bits = 0;
    for (const uint8_t b : bytes) {
        acc = (acc << 8) | b;
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            digits.push_back(kAlphabet[(acc >> bits) & 31]);
        }
        acc &= (1u << bits) - 1;
    }
    if (bits > 0) digits.push_back(kAlphabet[(acc << (5 - bits)) & 31]);
    std::string out = "SFMK";
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i % 8 == 0) out.push_back('-');
        out.push_back(digits[i]);
    }
    return out;
}

std::string verify(std::string_view text, int today, const uint8_t publicKey[32], MemberKey& out) {
    out = MemberKey{};
    std::vector<uint8_t> b;
    if (std::string err = decodeText(text, b); !err.empty()) return err;
    // Exact lengths first: header, the code it names, the date and the signature, nothing more.
    if (b.size() < kHeader + 1 + 2 + kSignature) return "wrong length";
    if (std::memcmp(b.data(), kMagic, 4) != 0) return "not a member key";
    if (b[4] != 1) return "unsupported key version";
    const size_t codeLen = b[5];
    if (codeLen == 0 || codeLen > kMemberCodeMax) return "wrong code length";
    const size_t payload = kHeader + codeLen + 2;
    if (b.size() != payload + kSignature) return "wrong length";
    // The signature covers the domain string (with its NUL) then the payload.
    std::vector<uint8_t> msg(sizeof kDomain + payload);
    std::memcpy(msg.data(), kDomain, sizeof kDomain);
    std::memcpy(msg.data() + sizeof kDomain, b.data(), payload);
    if (!ed25519Verify(b.data() + payload, msg.data(), msg.size(), publicKey)) return "signature doesn't match";
    // Signed, so these are ours; checked anyway (a bad signing run must not make a key that half works).
    for (size_t i = 0; i < codeLen; ++i)
        if (!codeChar(b[kHeader + i])) return "bad code";
    const int issued = int(b[kHeader + codeLen]) | (int(b[kHeader + codeLen + 1]) << 8);
    if (int64_t(issued) > int64_t(today) + kMemberKeyFutureDays) return "issued in the future (check the computer's date)";
    out.code.assign(reinterpret_cast<const char*>(b.data() + kHeader), codeLen);
    out.issuedDay = issued;
    return "";
}

std::string verify(std::string_view text, int today, MemberKey& out) {
    uint8_t key[32];
    if (!hexKey(kMemberKeyPublicKeyHex, key)) {
        out = MemberKey{};
        return "no member key built in";
    }
    return verify(text, today, key, out);
}

} // namespace sf::memberkey
