// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Member sign-in tokens (core/MemberToken.h) against answers made by the sign-in service's own encoder
// (tests/member_token_fixtures.h): every entitlement state (active, offline grace, expired, cancelled, past due, revoked),
// tampered and foreign tokens, key rotation, the clock turned back (and set forward, then back), and the size cap.
#include "TestHarness.h"

#include "core/MemberToken.h"
#include "member_token_fixtures.h"

#include <string>
#include <vector>

using namespace sf::membertoken;
namespace fx = member_token_fixtures;

namespace {
constexpr int64_t kNow = fx::kT; // the fixtures' grants are issued at kT
constexpr int64_t kD = kDay;

Keys testKeys(bool withNext = true) {
    Keys k;
    CHECK(keysFromHex(fx::kCurrentKey, withNext ? fx::kNextKey : "", k));
    return k;
}

struct Install {
    uint8_t hash[32];
    explicit Install(const char* id = fx::kInstall) { installHash(id, hash); }
};

std::string why(const char* body, const Keys& keys = testKeys(), const Install& in = Install()) {
    std::vector<uint8_t> bytes;
    if (std::string err = decode(body, bytes); !err.empty()) return err;
    Token t;
    return verify(bytes, keys, in.hash, t);
}

State granted(const char* body = fx::kGrant, int64_t now = kNow) {
    State s;
    CHECK(accept(s, body, testKeys(), Install().hash, now) == Answer::Granted);
    return s;
}
} // namespace

TEST(member_token_reads_the_services_grant) {
    std::vector<uint8_t> bytes;
    CHECK(decode(fx::kGrant, bytes).empty() && bytes.size() == kTokenBytes);
    Token t;
    CHECK(verify(bytes, testKeys(), Install().hash, t).empty());
    CHECK(t.kid == 1 && t.kind == Kind::Grant && (t.flags & kRenewing));
    CHECK(t.iat == kNow && t.exp == kNow + 14 * kD);
    CHECK(t.sub[0] == 0xa0 && t.sub[15] == 0xaf);
    CHECK(encode(bytes) == fx::kGrant); // (the stored form is the answer as it came)
}

TEST(member_token_active_then_offline_grace_then_expired) {
    State s = granted();
    CHECK(status(s, kNow) == Status::Active && entitled(s, kNow));
    // Offline for 11 days: still a member, and the quiet notice is due from 3 days before the end.
    CHECK(entitled(s, kNow + 10 * kD) && !noticeDue(s, kNow + 10 * kD));
    CHECK(entitled(s, kNow + 11 * kD) && noticeDue(s, kNow + 11 * kD));
    CHECK(entitled(s, kNow + 14 * kD - 1));
    CHECK(status(s, kNow + 14 * kD) == Status::Expired && !entitled(s, kNow + 14 * kD) && !noticeDue(s, kNow + 14 * kD));
}

TEST(member_token_cancelled_and_past_due_end_at_their_dates) {
    State c = granted(fx::kGrantCancelled);
    CHECK(entitled(c, kNow + 5 * kD - 1) && !entitled(c, kNow + 5 * kD));
    CHECK(!noticeDue(c, kNow + 4 * kD)); // (not renewing: connecting won't extend it, so no "connect once" notice)
    State p = granted(fx::kGrantPastDue);
    CHECK(entitled(p, kNow + 2 * kD - 1) && !entitled(p, kNow + 2 * kD));
}

TEST(member_token_renewal_replaces_and_old_answers_are_stale) {
    State s = granted();
    CHECK(accept(s, fx::kGrantNewer, testKeys(), Install().hash, kNow + 2 * kD) == Answer::Granted);
    CHECK(s.exp == kNow + 16 * kD && s.token == fx::kGrantNewer);
    CHECK(accept(s, fx::kGrant, testKeys(), Install().hash, kNow + 2 * kD) == Answer::Stale);
    CHECK(accept(s, fx::kGrantOlder, testKeys(), Install().hash, kNow + 2 * kD) == Answer::Stale);
    CHECK(s.exp == kNow + 16 * kD);
}

TEST(member_token_signed_refusal_locks_only_when_newer) {
    State s = granted();
    CHECK(accept(s, fx::kRevokedOlder, testKeys(), Install().hash, kNow) == Answer::Stale); // a replayed old refusal
    CHECK(entitled(s, kNow));
    CHECK(accept(s, fx::kRevokedNewer, testKeys(), Install().hash, kNow + kD) == Answer::Revoked);
    CHECK(status(s, kNow + kD) == Status::Revoked && s.ended && s.token.empty());
    // A renewal after it (they joined again) lets them back in.
    CHECK(accept(s, fx::kGrantNewer, testKeys(), Install().hash, kNow + 2 * kD) == Answer::Granted);
    CHECK(entitled(s, kNow + 2 * kD) && !s.ended);
    // A first answer that is a refusal (a code that isn't active): not a member, nothing "ended".
    State fresh;
    CHECK(accept(fresh, fx::kRevokedNewer, testKeys(), Install().hash, kNow) == Answer::Revoked);
    CHECK(status(fresh, kNow) == Status::Revoked && !fresh.ended);
}

TEST(member_token_a_refusal_ends_only_this_members_pass) {
    // Holding a pass: a newer refusal with no member id (an unknown code: anyone can get one for any install) or another
    // member's id changes nothing; one for this member ends it.
    State s = granted();
    CHECK(accept(s, fx::kRevokedNoMember, testKeys(), Install().hash, kNow + kD) == Answer::Stale);
    CHECK(accept(s, fx::kRevokedOtherMember, testKeys(), Install().hash, kNow + kD) == Answer::Stale);
    CHECK(entitled(s, kNow + kD) && s.token == fx::kGrant);
    CHECK(accept(s, fx::kRevokedNewer, testKeys(), Install().hash, kNow + kD) == Answer::Revoked);
    CHECK(!entitled(s, kNow + kD));
    // No pass held (a code just typed): a no-member refusal says the code isn't active.
    State fresh;
    CHECK(accept(fresh, fx::kRevokedNoMember, testKeys(), Install().hash, kNow) == Answer::Revoked);
    CHECK(status(fresh, kNow) == Status::Revoked);
}

TEST(member_token_anything_not_genuine_is_offline_and_keeps_the_token) {
    State s = granted();
    const State before = s;
    for (const char* body : {"", "<html>502 Bad Gateway</html>", "{\"error\":\"rate limited\"}", "AAAA", fx::kOtherKey, fx::kGrantOtherInstall,
                             fx::kUnknownKid, fx::kVersion2, fx::kTooLong, fx::kUnknownKind, fx::kOwnTooLong, fx::kOwnNoEnd}) {
        CHECK(accept(s, body, testKeys(), Install().hash, kNow + kD) == Answer::Offline);
    }
    CHECK(s.token == before.token && s.exp == before.exp && entitled(s, kNow + kD));
}

TEST(member_token_refuses_tampered_and_foreign_tokens) {
    CHECK(why(fx::kGrant).empty());
    CHECK(why(fx::kOtherKey) == "bad signature");
    CHECK(why(fx::kKidMismatch) == "bad signature");
    CHECK(why(fx::kUnknownKid) == "unknown key");
    CHECK(why(fx::kVersion2) == "unknown version");
    CHECK(why(fx::kUnknownKind) == "unknown kind");
    CHECK(why(fx::kTooLong) == "bad lifetime");
    CHECK(why(fx::kExpBeforeIat) == "bad lifetime");
    CHECK(why(fx::kGrant, testKeys(), Install(fx::kOtherInstall)) == "another install");
    // Every single bit flipped anywhere in the token: refused.
    std::vector<uint8_t> good;
    CHECK(decode(fx::kGrant, good).empty());
    const Install in;
    int refused = 0;
    for (size_t i = 0; i < good.size(); ++i)
        for (int bit = 0; bit < 8; ++bit) {
            std::vector<uint8_t> bad = good;
            bad[i] ^= uint8_t(1 << bit);
            Token t;
            refused += !verify(bad, testKeys(), in.hash, t).empty();
        }
    CHECK(refused == int(good.size() * 8));
    // Cut short, one byte longer.
    std::vector<uint8_t> shorter(good.begin(), good.end() - 1), longer = good;
    longer.push_back(0);
    Token t;
    CHECK(verify(shorter, testKeys(), in.hash, t) == "wrong size" && verify(longer, testKeys(), in.hash, t) == "wrong size");
}

TEST(member_token_key_rotation) {
    CHECK(why(fx::kGrantNextKey).empty());
    CHECK(why(fx::kGrantNextKey, testKeys(false)) == "unknown key"); // an app without the next key
    Keys none;
    CHECK(why(fx::kGrant, none) == "unknown key"); // no keys compiled in (before the key ceremony): nothing verifies
    Keys bad;
    CHECK(!keysFromHex("00", "", bad));
    CHECK(!keysFromHex(std::string(64, 'z'), "", bad));
}

TEST(member_token_clock_turned_back) {
    State s = granted();
    CHECK(observe(s, kNow + 5 * kD));
    CHECK(entitled(s, kNow + 4 * kD + 1));             // a day back: allowed (time zones, small corrections)
    CHECK(status(s, kNow + 4 * kD - 1) == Status::ClockBehind); // more: refused, not a member
    CHECK(!observe(s, kNow + 4 * kD));                 // (a clock behind never lowers what was seen)
    // A clock before the grant's own iat by more than a day: refused too.
    State t = granted();
    CHECK(status(t, kNow - kD - 1) == Status::ClockBehind);
}

TEST(member_token_clock_set_forward_then_back_recovers_online) {
    State s = granted();
    observe(s, kNow + 400 * kD);                       // someone set the date a year ahead, then back
    CHECK(status(s, kNow + kD) == Status::ClockBehind);
    // An old genuine answer doesn't reset the time seen; a newer one does.
    CHECK(accept(s, fx::kGrantOlder, testKeys(), Install().hash, kNow + 2 * kD) == Answer::Stale);
    CHECK(status(s, kNow + 2 * kD) == Status::ClockBehind);
    CHECK(accept(s, fx::kGrantNewer, testKeys(), Install().hash, kNow + 2 * kD) == Answer::Granted);
    CHECK(s.highestSeen == kNow + 2 * kD && entitled(s, kNow + 2 * kD));
}

TEST(member_token_restore_rechecks_the_stored_token) {
    State s = granted();
    State same = s;
    CHECK(!restore(same, testKeys(), Install().hash) && entitled(same, kNow));
    State edited = s;
    edited.exp = kNow + 300 * kD; // the fields follow the signed token
    CHECK(restore(edited, testKeys(), Install().hash) && edited.exp == kNow + 14 * kD);
    State moved = s; // the file copied to another install
    CHECK(restore(moved, testKeys(), Install(fx::kOtherInstall).hash) && moved.token.empty() && !entitled(moved, kNow));
    State junk = s;
    junk.token[10] = junk.token[10] == 'A' ? 'B' : 'A';
    CHECK(restore(junk, testKeys(), Install().hash) && !entitled(junk, kNow));
    clear(s);
    CHECK(status(s, kNow) == Status::None && s.highestSeen == kNow);
}

TEST(member_token_answer_cap_and_base64) {
    std::vector<uint8_t> b;
    CHECK(decode(std::string(kAnswerMax + 1, 'A'), b) == "answer too long");
    CHECK(decode(std::string(fx::kGrant) + "\n", b).empty()); // (a trailing newline is fine)
    CHECK(decode("ab=c", b) == "not base64url" && decode("a+bc", b) == "not base64url" && decode("abcde", b) == "not base64url");
    CHECK(decode("AA", b).empty() && b.size() == 1 && b[0] == 0);
    CHECK(decode("AF", b) == "not base64url"); // non-canonical trailing bits
    CHECK(installIdValid(fx::kInstall) && !installIdValid("0011") && !installIdValid(std::string(32, 'G')));
    CHECK(!compiledKeys().hasNext || compiledKeys().hasCurrent);
}

TEST(member_token_report_reads_too_many_new_devices) {
    Report r;
    CHECK(parseReport("sfsignin 1\nnet=newdevices\n", r).empty() && r.net == Net::NewDevices);
}

TEST(member_token_report_reads_why_a_check_failed) {
    Report r;
    CHECK(parseReport("sfsignin 1\nnet=refused\n", r).empty() && r.net == Net::Refused);
    CHECK(parseReport("sfsignin 1\nnet=failed\n", r).empty() && r.net == Net::Failed);
    CHECK(parseReport("sfsignin 1\nnet=soon\n", r).empty() && r.net == Net::Soon);
    CHECK(parseReport("sfsignin 1\nnet=later\n", r).empty() && r.net == Net::None); // (a word this app doesn't know: nothing)
}

TEST(member_token_platform_report_and_code_entry) {
    Report r;
    CHECK(parseReport(std::string("sfsignin 1\ninstall=") + fx::kInstall + "\ncode=1\nbusy=0\ngen=3\nnet=ok\nbody=" + fx::kGrant +
                          "\nfuture=x\n",
                      r)
              .empty());
    CHECK(r.install == fx::kInstall && r.hasCode && !r.busy && r.gen == 3 && r.net == Net::Ok && r.body == fx::kGrant);
    Report kept;
    kept.gen = 7;
    CHECK(!parseReport("", kept).empty() && !parseReport("sfsignin 2\ngen=1\n", kept).empty() && kept.gen == 7);
    CHECK(!parseReport(std::string(kStateMax + 1, 'x'), kept).empty());
    CHECK(parseReport("sfsignin 1\ninstall=XYZ\ngen=99999999999\nnet=what\n", r).empty());
    CHECK(r.install.empty() && r.gen == 0 && r.net == Net::None && r.body.empty() && !r.hasCode);
    // The member code as typed in the welcome mail, and what can't be one.
    CHECK(normalizeCode("7k3m9-qxw2r-ht5vb-8nc4d-zj6fg1") == "7K3M9QXW2RHT5VB8NC4DZJ6FG1");
    CHECK(normalizeCode(" 7K3M9 QXW2R HT5VB 8NC4D ZJ6FGl ") == "7K3M9QXW2RHT5VB8NC4DZJ6FG1");
    CHECK(normalizeCode("OOOOO-IIIII-LLLLL-00000-111111") == "00000111111111100000111111");
    CHECK(normalizeCode("").empty() && normalizeCode("7K3M9-QXW2R").empty() && normalizeCode("UUUUU-UUUUU-UUUUU-UUUUU-UUUUUU").empty());
    CHECK(normalizeCode(std::string(100, 'A')).empty());
}

// What people copy from the welcome mail: the code with spaces, line breaks, lower case, other dashes and words around it.
TEST(member_token_finds_the_code_in_pasted_text) {
    const std::string code = "7K3M9QXW2RHT5VB8NC4DZJ6FG1";
    for (const char* pasted : {
             "7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1", "  7k3m9-qxw2r-ht5vb-8nc4d-zj6fg1\r\n", "7K3M9QXW2RHT5VB8NC4DZJ6FG1",
             "7K3M9 QXW2R HT5VB 8NC4D ZJ6FG1", "7K3M9-QXW2R-HT5VB-\n8NC4D-ZJ6FG1", "7K3M9 QXW 2RHT5VB8 NC4DZJ6FG1",
             "Your member code: 7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1", "Your member code is\n\n7k3m9-qxw2r-ht5vb-8nc4d-zj6fg1\n\nKeep it safe.",
             "code 7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1 for SculptForge", "(*7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1*).",
             "Use 7K3M9QXW2RHT5VB8NC4DZJ6FG1 today", "My code 7K3M9 QXW2R HT5VB 8NC4D ZJ6FG1 thanks",
             "Code: 7K3M9 - QXW2R - HT5VB - 8NC4D - ZJ6FG1!",
             "7K3M9\xE2\x80\x91QXW2R\xE2\x80\x93HT5VB-8NC4D-ZJ6FG1", // non-breaking hyphen, en dash
             "\xC2\xA0" "7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1\xE2\x80\x8B", // no-break and zero-width spaces
             "there apple seven bread crowns 7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1"}) // (five words of a code's shape come first
        CHECK(codeInText(pasted) == code);
    CHECK(codeInText("").empty() && codeInText("Your member code is in your welcome mail.").empty());
    CHECK(codeInText("7K3M9-QXW2R-HT5VB-8NC4D").empty());                // cut short
    CHECK(codeInText("7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG12").empty());        // one too many
    CHECK(codeInText("7K3M9.QXW2R.HT5VB.8NC4D.ZJ6FG1").empty());         // as normalizeCode: not this way
    CHECK(codeInText("Reply: UUUUU-UUUUU-UUUUU-UUUUU-UUUUUU").empty());  // letters no code has
    CHECK(codeInText(std::string(100000, 'A')).empty());
}

TEST(member_token_report_lists_the_devices_of_a_full_membership) {
    // "Pixel 10" = UGl4ZWwgMTA, "Tab S9" = VGFiIFM5 (base64url); the third has no name.
    Report r;
    CHECK(parseReport("sfsignin 1\nnet=devices\ndevices=0123456789ab,1799971200,UGl4ZWwgMTA;abcdef012345,1799884800,VGFiIFM5;"
                      "ffffffffffff,1799798400,\nremoving=1\n",
                      r)
              .empty());
    CHECK(r.net == Net::Devices && r.removing && r.devices.size() == 3);
    CHECK(r.devices[0].id == "0123456789ab" && r.devices[0].lastSeen == 1799971200 && r.devices[0].name == "Pixel 10");
    CHECK(r.devices[1].name == "Tab S9" && r.devices[2].name.empty());
    // The real case (2 devices per membership): a third device asking gets exactly these two, in the server's order.
    CHECK(parseReport("sfsignin 1\nnet=devices\ndevices=0123456789ab,1799971200,UGl4ZWwgMTA;abcdef012345,1799884800,VGFiIFM5;\n", r).empty());
    CHECK(r.net == Net::Devices && !r.removing && r.devices.size() == 2 && r.devices[1].name == "Tab S9");
    // Anything malformed: no list at all (a short id, a letter in the day, a control character in the name, too many).
    for (const char* bad : {"devices=0123,1,UGl4ZWwgMTA\n", "devices=0123456789ab,17x,UGl4ZWwgMTA\n", "devices=0123456789ab,1,AAo\n",
                            "devices=0123456789AB,1,\n", "devices=0123456789ab\n"}) {
        CHECK(parseReport(std::string("sfsignin 1\n") + bad, r).empty() && r.devices.empty());
    }
    std::string many = "sfsignin 1\ndevices=";
    for (int i = 0; i < 9; ++i) many += "0123456789ab,1,;";
    CHECK(parseReport(many, r).empty() && r.devices.empty());
}

// --- "The app is yours": kind 3 and the grant flags kOwned / kOwnUnchecked (appOwned, never entitled). ---

namespace {
Answer fold(State& s, const char* body, int64_t now) { return accept(s, body, testKeys(), Install().hash, now); }
State owner(int64_t now = kNow) {
    State s;
    CHECK(fold(s, fx::kOwn, now) == Answer::Owned);
    return s;
}
} // namespace

TEST(member_token_own_is_not_membership) {
    State s = owner();
    CHECK(!entitled(s, kNow) && status(s, kNow) == Status::None && s.token.empty() && !noticeDue(s, kNow));
    CHECK(appOwned(s, kNow + 2 * kD) && s.own == fx::kOwn);
    // 90 days at most and never without an end; the grant's 14 days are unchanged; the other checks are the same as a grant's.
    CHECK(why(fx::kOwn).empty());
    CHECK(why(fx::kOwnTooLong) == "bad lifetime" && why(fx::kOwnNoEnd) == "bad lifetime" && why(fx::kOwnExpBeforeIat) == "bad lifetime");
    CHECK(why(fx::kTooLong) == "bad lifetime");
    CHECK(why(fx::kOwnOtherKey) == "bad signature" && why(fx::kOwnOtherInstall) == "another install");
    State other;
    CHECK(fold(other, fx::kOwnOtherInstall, kNow) == Answer::Offline && fold(other, fx::kOwnTooLong, kNow) == Answer::Offline);
    CHECK(!appOwned(other, kNow + 2 * kD) && other.own.empty());
}

TEST(member_token_owned_grant_outlives_the_membership) {
    State s = granted();
    CHECK(!appOwned(s, kNow + 2 * kD)); // (a plain grant: a member, nothing owned)
    CHECK(!(s.flags & (kOwned | kOwnUnchecked | kNotOwned))); // (and nothing said about it)
    CHECK(fold(s, fx::kGrantNotOwned, kNow + 2 * kD) == Answer::Granted); // (a clear no: a member still)
    CHECK((s.flags & kNotOwned) && entitled(s, kNow + 2 * kD) && !appOwned(s, kNow + 2 * kD));
    State o = granted(fx::kGrantOwnedCancelled);
    CHECK(entitled(o, kNow) && appOwned(o, kNow + 2 * kD));
    observe(o, kNow + 5 * kD);
    CHECK(!entitled(o, kNow + 5 * kD) && appOwned(o, kNow + 5 * kD));
    CHECK(appOwned(o, kNow + 90 * kD - 1) && !appOwned(o, kNow + 90 * kD)); // (90 days from the grant, offline)
}

TEST(member_token_own_ends_offline_after_90_days_and_renews_online) {
    State s = owner();
    CHECK(!ownNoticeDue(s, kNow + 76 * kD - 1) && ownNoticeDue(s, kNow + 76 * kD)); // two weeks before
    observe(s, kNow + 89 * kD);
    CHECK(appOwned(s, kNow + 89 * kD));
    observe(s, kNow + 90 * kD);
    CHECK(ownStatus(s, kNow + 90 * kD) == Status::Expired && !ownNoticeDue(s, kNow + 90 * kD) && s.own == fx::kOwn);
    CHECK(ownStatus(s, kNow + 89 * kD + 1) == Status::Expired);     // the clock an hour or a day back gives nothing back,
    CHECK(ownStatus(s, kNow + 88 * kD) == Status::ClockBehind);     // further back asks for the right date
    CHECK(fold(s, fx::kOwn, kNow + 91 * kD) == Answer::Stale && !appOwned(s, kNow + 91 * kD)); // (played back)
    CHECK(fold(s, fx::kOwnLater, kNow + 92 * kD) == Answer::Owned);
    CHECK(appOwned(s, kNow + 181 * kD) && !appOwned(s, kNow + 182 * kD));
    State reopened = s; // (its end is read from the signed answer, not from a stored field)
    reopened.ownExp = kNow + 9000 * kD;
    CHECK(!restore(reopened, testKeys(), Install().hash) && reopened.ownExp == kNow + 182 * kD);
}

TEST(member_token_a_clock_that_stands_still_is_used_up_by_running) {
    State o = owner(), g = granted();
    int64_t hours = 0;
    while (appOwned(o, kNow) && hours < 5000) observe(o, kNow, 3600), ++hours;
    CHECK(hours == 25 && ownStatus(o, kNow) == Status::ClockBehind); // more than a day behind the time it ran
    // Set forward by less than what it ran each time: still at its end after 90 days, not later.
    State f = owner();
    for (int day = 0; day < 90; ++day) observe(f, kNow + day * kD, kD);
    CHECK(!appOwned(f, kNow + 89 * kD));
    for (int i = 0; i < 26; ++i) observe(g, kNow, 3600);
    CHECK(status(g, kNow) == Status::ClockBehind); // (a membership's grant too)
    // Honest running: the clock and the time spent running go together, so nothing is lost.
    State h = owner();
    for (int64_t t = 60; t <= 80 * kD; t += 60) observe(h, kNow + t, 60);
    CHECK(h.highestSeen == kNow + 80 * kD && appOwned(h, kNow + 80 * kD));
    // Worth saving once an hour; a negative or huge step does no harm.
    State v = owner();
    int saves = 0;
    for (int i = 0; i < 7200; ++i) saves += observe(v, kNow + i, 1);
    CHECK(saves == 1 || saves == 2);
    CHECK(!observe(v, 0, -5));
    observe(v, 0, INT64_MAX);
    CHECK(v.highestSeen < kNow + 100 * kD);
}

TEST(member_token_unchecked_keeps_but_never_creates) {
    State s = granted(fx::kGrantOwned);
    CHECK(fold(s, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted);
    CHECK(entitled(s, kNow + 15 * kD) && appOwned(s, kNow + 2 * kD));
    CHECK(s.own == fx::kGrantOwned); // (the answer that said so, not the newer one)
    CHECK(s.ownExp == kNow + 90 * kD); // (and never longer than it: unread is no renewal)
    State fromOwn = owner();
    CHECK(fold(fromOwn, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && appOwned(fromOwn, kNow + 2 * kD));
    State none = granted();
    CHECK(fold(none, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && !appOwned(none, kNow + 2 * kD));
    State fresh;
    CHECK(fold(fresh, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && !appOwned(fresh, kNow + 2 * kD));
    State another = granted(fx::kGrantOwned); // another member's grant never inherits it
    CHECK(fold(another, fx::kGrantUncheckedOtherMember, kNow + 2 * kD) == Answer::Granted && !appOwned(another, kNow + 2 * kD));
}

TEST(member_token_unchecked_reads_the_held_ownership_again) {
    State loaded = granted(fx::kGrant);
    loaded.own = fx::kOwn; // as read from storage
    CHECK(fold(loaded, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && appOwned(loaded, kNow + 2 * kD));
    for (const char* body : {fx::kOwnOtherKey, fx::kOwnTooLong, fx::kGrant, "AAAA"}) {
        State junk = granted(fx::kGrant);
        junk.own = body;
        CHECK(fold(junk, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && junk.own.empty() && !appOwned(junk, kNow + 2 * kD));
    }
    // With no membership held, the latest genuine "theirs" wins, as a newer grant does.
    State s = owner();
    CHECK(fold(s, fx::kOwnOtherMember, kNow + kD) == Answer::Owned && s.own == fx::kOwnOtherMember);
}

TEST(member_token_plain_grant_and_refusal_end_ownership) {
    State s = granted(fx::kGrantOwned);
    CHECK(fold(s, fx::kGrantNewer, kNow + 2 * kD) == Answer::Granted); // read, and the paid year was returned
    CHECK(entitled(s, kNow + 2 * kD) && !appOwned(s, kNow + 2 * kD) && s.own.empty());
    State r = owner();
    CHECK(fold(r, fx::kRevokedOlder, kNow) == Answer::Stale && fold(r, fx::kRevokedNoMember, kNow + kD) == Answer::Stale &&
          fold(r, fx::kRevokedOtherMember, kNow + kD) == Answer::Stale);
    CHECK(appOwned(r, kNow + 2 * kD));
    CHECK(fold(r, fx::kRevokedNewer, kNow + kD) == Answer::Revoked);
    CHECK(!appOwned(r, kNow + 2 * kD) && r.own.empty() && r.revoked);
    CHECK(fold(r, fx::kOwn, kNow + kD) == Answer::Stale && !appOwned(r, kNow + 2 * kD)); // (replayed after the refusal)
}

TEST(member_token_own_ends_only_this_members_grant) {
    State s = granted();
    CHECK(fold(s, fx::kOwnOtherMember, kNow + kD) == Answer::Stale && entitled(s, kNow + kD));
    CHECK(fold(s, fx::kOwnOlder, kNow + kD) == Answer::Stale && entitled(s, kNow + kD));
    CHECK(fold(s, fx::kOwnNewer, kNow + kD) == Answer::Owned);
    CHECK(!entitled(s, kNow + kD) && s.token.empty() && s.ended && appOwned(s, kNow + 2 * kD));
    CHECK(fold(s, fx::kGrant, kNow + kD) == Answer::Stale && !entitled(s, kNow + kD)); // (the old grant played back)
    CHECK(fold(s, fx::kGrantNewer, kNow + 2 * kD) == Answer::Granted && entitled(s, kNow + 2 * kD)); // joined again
}

TEST(member_token_restore_reads_ownership_from_signed_tokens_only) {
    const Install in;
    const uint8_t* hash = in.hash;
    State o = owner();
    State same = o;
    CHECK(!restore(same, testKeys(), hash) && appOwned(same, kNow + 2 * kD));
    for (const char* body : {fx::kOwnOtherInstall, fx::kOwnTooLong, fx::kOwnOtherKey, fx::kGrant, "AAAA"}) {
        State bad;
        bad.own = body; // not genuine, not for this install, or a token that says nothing about owning
        CHECK(restore(bad, testKeys(), hash) && bad.own.empty() && !appOwned(bad, kNow + 2 * kD));
    }
    // A kind 3 put where the grant goes is no grant.
    State asGrant;
    asGrant.token = fx::kOwn;
    CHECK(restore(asGrant, testKeys(), hash) && asGrant.token.empty() && !entitled(asGrant, kNow));
    // A flag-8 grant alone carries its ownership (no `own` stored).
    State flagged;
    flagged.token = fx::kGrantOwned;
    CHECK(restore(flagged, testKeys(), hash) && appOwned(flagged, kNow + 2 * kD) && flagged.own == fx::kGrantOwned);
    // Flag 16: the older own stands after a restart too.
    State kept = granted(fx::kGrantOwned);
    CHECK(fold(kept, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted);
    State keptSame = kept;
    CHECK(!restore(keptSame, testKeys(), hash) && appOwned(keptSame, kNow + 2 * kD));
    State keptOther = granted(fx::kGrantUncheckedOtherMember, kNow + 2 * kD);
    keptOther.own = fx::kOwn;
    CHECK(restore(keptOther, testKeys(), hash) && !appOwned(keptOther, kNow + 2 * kD));
    // An older own put back beside a newer plain grant: the grant has ended it.
    State revived = granted(fx::kGrantNewer, kNow + 2 * kD);
    revived.own = fx::kOwn;
    CHECK(restore(revived, testKeys(), hash) && !appOwned(revived, kNow + 2 * kD));
    clear(o);
    CHECK(!appOwned(o, kNow + 2 * kD) && o.own.empty());
}
