// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Offline member keys (src/core/MemberKey.cpp, app/Support.h acceptMemberKey): a genuine key is accepted, everything else
// is refused with a reason and never throws; the stored key is verified again at each start. No network.
#include "TestHarness.h"

#include "app/Support.h"
#include "core/Ed25519.h"
#include "core/Json.h"
#include "core/MemberKey.h"
#include "core/SelfUpdate.h"

#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace sf;
using namespace sf::memberkey;

namespace {

// A throwaway pair made for these tests (Python `cryptography`; its private half was never saved), and keys it signed.
// Each is today=331 (2026-11-28) unless a test says otherwise.
constexpr const char* kTestKey = "c62eb702325b2e633ca8876460d2bcc9b8fe4601a7a62694d4d831dc3450a448";
constexpr const char* kGood = "SFMK-AD34TJR1-1NT6AWVM-5NPPAVB2-CNS2TDTA-0799V4J3-9FF8YXBZ-73GFNWFE-579H2Q31-XNTYWFZC-7R9H6BMG-B4V16JRR-SAEK1FVX-TT9MW4N1-8QAQ1Z8B-DF7AV2PT-XGXCFW4H-1XC9Z089";
constexpr const char* kLongest = "SFMK-AD34TJR1-31GP2RB1-C5GP2RB1-C5GP2RB1-C5GP2RB1-C5GP2RB1-9M0W5CWV-R8RE96VY-Z3SZMDRH-B6N8QPTW-VW791FVN-8APQ673C-KD247AAR-MPP9491H-3HQ6QHG4-V0KST2SJ-J6NTDT7N-MZV9QXB9-CAHMCWMD-1G";
constexpr const char* kFuture = "SFMK-AD34TJR1-1NT6AWVM-5NPPAVB2-CNS2TDTE-07AD7MV9-HBYF2HRG-GHJKBR81-NGTH5P7F-CRB9CXZX-M9ZABYV9-N0Z7J2NR-EKPW0K72-RAYBNKVB-D17XDHEG-89EMBG07-V69PV2T5-EGA0WPR4";
constexpr const char* kBadChars = "SFMK-AD34TJR1-1DA6AWVM-BXPPAVB2-CNS4M0DX-0E7KGWVC-186G5HQF-ZYQ53BPA-2MMXJJY3-H0NW6NRX-X9FWVXWA-DSWPKQDQ-GWEYCJS2-WDE215RQ-YXEMY0PW-WSHCKT9T-AVQ7TGZQ-KB2G2";
constexpr const char* kVersion2 = "SFMK-AD34TJR2-1NT6AWVM-5NPPAVB2-CNS2TDTA-0726H773-Q0TK2WVF-H8JVW8GC-K4S2FJA5-473TP3XJ-MRXV30K0-53XXFYGQ-R32ZSXQF-MS7WV1SF-MXPAKHNS-AC54PM9Y-V42QXJSQ-6BTZF3R3";
constexpr const char* kCode25 = "SFMK-AD34TJR1-35GP2RB1-C5GP2RB1-C5GP2RB1-C5GP2RB1-C5GP2RB1-C5502XRX-RCJ74WMV-P5JCJY1P-P0ZDSQRS-4T158339-NREY2NQV-4Z64NPG2-ZYTVVCFZ-4WCMNZT3-ZTYT69NN-GH6845ZJ-GTP0XXPH-EWKHAFH8-D05G";
constexpr const char* kEmptyCode = "SFMK-AD34TJR1-0150216X-8S19CAGS-4Q1JJJV6-PWFSJ540-3YJ7ZDK3-WE1JQ67V-AYHETX79-6Q1WZK66-Z6REHEP9-4CPZY802-H3AQHVEG-XEF6WQQ6-X3RYQNF3-XG00";
constexpr const char* kBadMagic = "SFMK-AD34TP01-1NT6AWVM-5NPPAVB2-CNS2TDTA-06DQEMT2-CYT8A1HJ-7RFM8FVR-R2VNSJRX-T5W2KJHJ-V5XAMR92-X6182P9H-D0TA16MN-AYYDBJ9H-PNBG7AT3-XVBNWB31-K0BSWBR0-DEVHK0G0";
constexpr const char* kOtherPair = "SFMK-AD34TJR1-1NT6AWVM-5NPPAVB2-CNS2TDTA-059K4BGD-SDYRVXYZ-38J1Y2FV-JQ4EGNF9-C2DBYJTK-JMC20PPK-TFKVBYHP-PEAP81R9-GN9HKQ7C-P5YZ9THT-8AG4HY36-QF9JT5A5-XWSB4XG1";
constexpr const char* kNoDomain = "SFMK-AD34TJR1-1NT6AWVM-5NPPAVB2-CNS2TDTA-04ME025M-BQ1RN5P1-5VCNP5FZ-G43SK8AA-MPRYTXK9-G2ZAJBE2-GSJ70MJZ-71AVX99F-XN8R3QZ8-G4565HRJ-M2C4PRV8-NCVDA0GY-HPX18K06";
constexpr int kToday = 331;

std::vector<uint8_t> key(const char* hex) {
    std::vector<uint8_t> k(32);
    CHECK(update::parseHexKey(hex, k.data()));
    return k;
}

std::string check(std::string_view text, int today = kToday) {
    const std::vector<uint8_t> k = key(kTestKey);
    MemberKey out;
    const std::string err = verify(text, today, k.data(), out);
    if (!err.empty()) CHECK(out.code.empty() && out.issuedDay == 0); // (a refusal leaves nothing behind)
    return err;
}

std::vector<uint8_t> bytesOf(const char* text) {
    std::vector<uint8_t> b;
    CHECK(decodeText(text, b).empty());
    return b;
}

} // namespace

TEST(member_key_good) {
    const std::vector<uint8_t> k = key(kTestKey);
    MemberKey out;
    CHECK(verify(kGood, kToday, k.data(), out).empty());
    CHECK(out.code == "test-member-7");
    CHECK(out.issuedDay == 330);
    CHECK(check(kLongest).empty()); // 24 characters, dated today + 2: the edges allowed
    // Case, spaces, line breaks and dashes don't matter (a key wrapped by a mail program still works).
    std::string loose;
    for (const char* c = kGood; *c; ++c) {
        if (*c == '-') continue;
        loose += char(std::tolower(static_cast<unsigned char>(*c)));
        if (loose.size() % 13 == 0) loose += (loose.size() % 2 ? " " : "\r\n");
    }
    CHECK(check(loose).empty());
    CHECK(check(std::string("  ") + kGood + "\n").empty());
    // One text per key: the encoder gives back what it decoded.
    CHECK(encodeText(bytesOf(kGood)) == kGood);
    CHECK(std::strlen(kLongest) <= kMemberKeyMaxText); // the longest key fits the limit with room for pasted spaces
}

TEST(member_key_not_the_update_key) {
    // A leaked onboarding key must never sign an update, and the other way round: two different pairs.
    CHECK(std::string(kMemberKeyPublicKeyHex) != update::kUpdatePublicKeyHex);
    const std::vector<uint8_t> ours = key(kMemberKeyPublicKeyHex);
    CHECK(ed25519PublicKeyValid(ours.data()));
    // The test keys aren't accepted under ours.
    MemberKey out;
    CHECK(!verify(kGood, kToday, out).empty());
}

TEST(member_key_rfc8032_still_holds) {
    // RFC 8032 7.1 test 2 (one byte message), the verifier these keys are checked with.
    auto unhex = [](const char* h) {
        std::vector<uint8_t> v;
        for (size_t i = 0; h[i] && h[i + 1]; i += 2) v.push_back(uint8_t(std::stoi(std::string(h + i, 2), nullptr, 16)));
        return v;
    };
    const std::vector<uint8_t> pub = unhex("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c");
    std::vector<uint8_t> sig = unhex("92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
                                     "085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00");
    const uint8_t msg = 0x72;
    CHECK(ed25519Verify(sig.data(), &msg, 1, pub.data()));
    sig[0] ^= 1;
    CHECK(!ed25519Verify(sig.data(), &msg, 1, pub.data()));
}

TEST(member_key_bad_keys) {
    CHECK(!check(kOtherPair).empty());  // a wrong key pair
    CHECK(!check(kNoDomain).empty());   // signed without the domain string
    CHECK(!check(kFuture).empty());     // dated today + 3
    CHECK(check(kFuture, kToday + 1).empty()); // (fine a day later)
    CHECK(!check(kGood, -1).empty());   // a computer clock before 2026
    CHECK(!check(kBadChars).empty());   // signed, but the code has capitals and '_'
    CHECK(!check(kVersion2).empty());   // a version this app doesn't know
    CHECK(!check(kCode25).empty());     // a code over 24 characters
    CHECK(!check(kEmptyCode).empty());  // no code
    CHECK(!check(kBadMagic).empty());   // not "SFMK"
    // One flipped bit in each field: magic, version, code length, code, date, R, S.
    const std::vector<uint8_t> good = bytesOf(kGood);
    const size_t codeLen = good[5];
    const size_t at[] = {0, 3, 4, 5, 6, 6 + codeLen - 1, 6 + codeLen, 6 + codeLen + 1, 8 + codeLen, 8 + codeLen + 31,
                         8 + codeLen + 32, good.size() - 1};
    for (const size_t i : at)
        for (int bit = 0; bit < 8; ++bit) {
            std::vector<uint8_t> b = good;
            b[i] ^= uint8_t(1u << bit);
            CHECK(!check(encodeText(b)).empty());
        }
    // Truncated or extended by a byte, or by one character of the text.
    std::vector<uint8_t> shorter(good.begin(), good.end() - 1), longer = good;
    longer.push_back(0);
    CHECK(!check(encodeText(shorter)).empty());
    CHECK(!check(encodeText(longer)).empty());
    const std::string text = kGood;
    CHECK(!check(text.substr(0, text.size() - 1)).empty());
    CHECK(!check(text + "0").empty());
    CHECK(!check(text + "00000000").empty());
    // Characters outside Crockford's alphabet; a missing or wrong prefix; nothing; over the length limit.
    CHECK(!check(text.substr(0, 20) + "U" + text.substr(21)).empty());
    CHECK(!check(text.substr(0, 20) + "*" + text.substr(21)).empty());
    CHECK(!check(text.substr(0, 20) + "\xc3\xa9" + text.substr(22)).empty());
    CHECK(!check(text.substr(5)).empty());
    CHECK(!check("SFMX" + text.substr(4)).empty());
    CHECK(!check("").empty());
    CHECK(!check("SFMK").empty());
    CHECK(!check("SFMK-").empty());
    CHECK(check(std::string(kMemberKeyMaxText + 1, '0')) == "too long");
    CHECK(check(text + std::string(kMemberKeyMaxText, ' ')) == "too long"); // (counted before anything is dropped)
    // Non-zero padding bits in the last character (the longest key has 2): another spelling of the same bytes is
    // refused (one text per key).
    std::string padded = kLongest;
    CHECK(check(padded).empty());
    const char last = padded.back();
    const char* alpha = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
    const int v = int(std::strchr(alpha, last) - alpha);
    padded.back() = alpha[v ^ 1];
    CHECK(!check(padded).empty());
    // Crockford's look-alikes read as their digits: O as 0, I and L as 1 (a key read aloud or retyped).
    std::string lookalike = text;
    for (char& c : lookalike) {
        if (&c - lookalike.data() < 5) continue;
        if (c == '0') c = 'O';
        else if (c == '1') c = 'l';
    }
    CHECK(check(lookalike).empty());
}

TEST(member_key_prefs) {
    const std::vector<uint8_t> k = key(kTestKey);
    // A refused key changes nothing.
    SupportCardPrefs p;
    CHECK(!acceptMemberKey(p, kOtherPair, kToday, k.data()).empty());
    CHECK(p.memberKey.empty() && p.memberKeyCode.empty() && !memberByPrefs(p));
    // A genuine one: stored in its canonical spelling, a member.
    std::string loose = std::string(" ") + kGood + "\n";
    for (char& c : loose) c = char(std::tolower(static_cast<unsigned char>(c)));
    CHECK(acceptMemberKey(p, loose, kToday, k.data()).empty());
    CHECK(p.memberKey == kGood && p.memberKeyCode == "test-member-7" && memberByPrefs(p) && !p.supporter);
    CHECK(pleaBlockedFor(memberByPrefs(p), false, false));
    // The round trip through project.json's preferences; the code itself is never saved.
    Json prefs = Json::object();
    prefs.set("member_key", Json(p.memberKey));
    std::string error;
    Json back;
    CHECK(Json::parse(prefs.dump(), back, error));
    CHECK(back.dump().find("test-member-7") == std::string::npos);
    SupportCardPrefs q;
    restoreMemberKey(q, back["member_key"].asString(), kToday, k.data());
    CHECK(q.memberKeyCode == "test-member-7" && memberByPrefs(q));
    // An edited preference counts as no key (the text is kept: a wrong date today may be right tomorrow).
    std::string junk = q.memberKey;
    junk[10] = junk[10] == 'A' ? 'B' : 'A';
    restoreMemberKey(q, junk, kToday, k.data());
    CHECK(q.memberKeyCode.empty() && !memberByPrefs(q));
    restoreMemberKey(q, "junk", kToday, k.data());
    CHECK(q.memberKeyCode.empty() && !memberByPrefs(q));
    restoreMemberKey(q, std::string(5000, 'A'), kToday, k.data());
    CHECK(q.memberKey.empty() && q.memberKeyCode.empty());
    restoreMemberKey(q, "", kToday, k.data());
    CHECK(q.memberKeyCode.empty() && !memberByPrefs(q));
    // A key from the future (the computer's clock was behind) counts once the date is right.
    restoreMemberKey(q, kFuture, kToday, k.data());
    CHECK(q.memberKeyCode.empty());
    restoreMemberKey(q, kFuture, kToday + 1, k.data());
    CHECK(q.memberKeyCode == "test-member-7");
    // Under the compiled-in key the test key is no key.
    restoreMemberKey(q, kGood, kToday);
    CHECK(q.memberKeyCode.empty());
}

TEST(member_key_day) {
    CHECK(dayFromUnix(kMemberKeyEpoch) == 0);
    CHECK(dayFromUnix(kMemberKeyEpoch + 86399) == 0);
    CHECK(dayFromUnix(kMemberKeyEpoch - 1) == -1);
    CHECK(dayFromUnix(1795824000) == 331); // 2026-11-28 00:00 UTC
    CHECK(dayFromUnix(INT64_MAX / 2) == 1000000 && dayFromUnix(INT64_MIN / 2) == -1000000);
    CHECK(dayFromUnix(INT64_MAX) == 1000000 && dayFromUnix(INT64_MIN) == -1000000);
    MemberKey out;
    const std::vector<uint8_t> k = key(kTestKey);
    CHECK(verify(kGood, INT32_MAX, k.data(), out).empty() && !verify(kGood, INT32_MIN, k.data(), out).empty());
}

TEST(member_key_fuzz) {
    // Mutated, truncated and spliced copies of good and bad keys: each one refused or accepted, never a crash or a throw
    // (the sanitizer harness runs many more; memory "Parser fuzz harness").
    const std::vector<uint8_t> k = key(kTestKey);
    const char* seeds[] = {kGood, kLongest, kFuture, kBadChars, kVersion2, kCode25, kEmptyCode, kBadMagic, kOtherPair};
    const char* alpha = "0123456789ABCDEFGHJKMNPQRSTVWXYZabcxyzOIL-  \r\n\t*_\x80\xff";
    const size_t alphaLen = std::strlen(alpha) + 1; // (the NUL too)
    uint64_t r = 0x9e3779b97f4a7c15ull;
    auto next = [&r] { r ^= r << 13, r ^= r >> 7, r ^= r << 17; return r; };
    int accepted = 0;
    for (int i = 0; i < 20000; ++i) {
        std::string t = seeds[next() % (sizeof seeds / sizeof seeds[0])];
        const int edits = int(next() % 4) + 1;
        for (int e = 0; e < edits; ++e) {
            const size_t at = t.empty() ? 0 : size_t(next() % t.size());
            switch (next() % 5) {
            case 0: if (!t.empty()) t[at] = alpha[next() % alphaLen]; break;
            case 1: t.insert(t.begin() + long(at), alpha[next() % alphaLen]); break;
            case 2: if (!t.empty()) t.erase(at, 1 + next() % 8); break;
            case 3: t.resize(at); break;
            default: t += std::string(seeds[next() % 9]).substr(next() % 40); break;
            }
        }
        MemberKey out;
        if (verify(t, kToday, k.data(), out).empty()) {
            ++accepted;
            CHECK(!out.code.empty() && out.code.size() <= kMemberCodeMax);
        }
        std::vector<uint8_t> b;
        if (decodeText(t, b).empty()) {
            CHECK(!b.empty() && b.size() <= 96);
            // Any decoded bytes flipped anywhere: still never a crash.
            b[next() % b.size()] ^= uint8_t(1u << (next() % 8));
            verify(encodeText(b), kToday, k.data(), out);
        }
    }
    CHECK(accepted < 20000 / 4); // (most mutations break the signature; a few only touch spacing or case)
}
