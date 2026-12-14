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
                             fx::kUnknownKid, fx::kVersion2, fx::kTooLong, fx::kUnknownKind, fx::kOwnTooLong}) {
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
    CHECK(appOwned(s, kNow) && appOwned(s, kNow + 90 * kD - 1) && !appOwned(s, kNow + 90 * kD));
    CHECK(s.own == fx::kOwn && s.ownEnd == kNow + 90 * kD);
    // 90 days at most; the grant's 14 is unchanged; the other checks are the same as a grant's.
    CHECK(why(fx::kOwn).empty());
    CHECK(why(fx::kOwnTooLong) == "bad lifetime" && why(fx::kOwnExpBeforeIat) == "bad lifetime");
    CHECK(why(fx::kTooLong) == "bad lifetime");
    CHECK(why(fx::kOwnOtherKey) == "bad signature" && why(fx::kOwnOtherInstall) == "another install");
    State other;
    CHECK(fold(other, fx::kOwnOtherInstall, kNow) == Answer::Offline && fold(other, fx::kOwnTooLong, kNow) == Answer::Offline);
    CHECK(!appOwned(other, kNow) && other.own.empty());
}

TEST(member_token_owned_grant_outlives_the_membership) {
    State s = granted();
    CHECK(!appOwned(s, kNow)); // (a plain grant: a member, nothing owned)
    State o = granted(fx::kGrantOwnedCancelled);
    CHECK(entitled(o, kNow) && appOwned(o, kNow));
    CHECK(!entitled(o, kNow + 5 * kD) && appOwned(o, kNow + 5 * kD));
    CHECK(appOwned(o, kNow + 90 * kD - 1) && !appOwned(o, kNow + 90 * kD));
}

TEST(member_token_unchecked_keeps_but_never_extends_or_creates) {
    State s = granted(fx::kGrantOwned);
    CHECK(fold(s, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted);
    CHECK(entitled(s, kNow + 15 * kD) && appOwned(s, kNow + 2 * kD));
    CHECK(s.ownEnd == kNow + 90 * kD && s.own == fx::kGrantOwned); // (its own end, not two days later)
    State fromOwn = owner();
    CHECK(fold(fromOwn, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && appOwned(fromOwn, kNow + 80 * kD));
    State none = granted();
    CHECK(fold(none, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && !appOwned(none, kNow + 2 * kD));
    State fresh;
    CHECK(fold(fresh, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && !appOwned(fresh, kNow + 2 * kD));
    State another = granted(fx::kGrantOwned); // another member's grant never inherits it
    CHECK(fold(another, fx::kGrantUncheckedOtherMember, kNow + 2 * kD) == Answer::Granted && !appOwned(another, kNow + 2 * kD));
}

TEST(member_token_unchecked_reads_the_held_ownership_again) {
    // accept() too takes the end date from the signed token, not from what the state says.
    State loaded = granted(fx::kGrant);
    loaded.own = fx::kOwn; // as read from storage: no ownEnd yet
    CHECK(fold(loaded, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && loaded.ownEnd == kNow + 90 * kD);
    for (const char* body : {fx::kOwnOtherKey, fx::kOwnTooLong, fx::kGrant, "AAAA"}) {
        State junk = granted(fx::kGrant);
        junk.own = body;
        junk.ownEnd = kNow + 900 * kD;
        CHECK(fold(junk, fx::kGrantUnchecked, kNow + 2 * kD) == Answer::Granted && junk.own.empty() && !appOwned(junk, kNow + 2 * kD));
    }
    // With no membership held, the latest genuine "theirs" wins, as a newer grant does.
    State s = owner();
    CHECK(fold(s, fx::kOwnOtherMember, kNow + kD) == Answer::Owned && s.own == fx::kOwnOtherMember);
}

TEST(member_token_plain_grant_and_refusal_end_ownership) {
    State s = granted(fx::kGrantOwned);
    CHECK(fold(s, fx::kGrantNewer, kNow + 2 * kD) == Answer::Granted); // counted, and below the threshold
    CHECK(entitled(s, kNow + 2 * kD) && !appOwned(s, kNow + 2 * kD) && s.own.empty());
    State r = owner();
    CHECK(fold(r, fx::kRevokedOlder, kNow) == Answer::Stale && fold(r, fx::kRevokedNoMember, kNow + kD) == Answer::Stale &&
          fold(r, fx::kRevokedOtherMember, kNow + kD) == Answer::Stale);
    CHECK(appOwned(r, kNow + kD));
    CHECK(fold(r, fx::kRevokedNewer, kNow + kD) == Answer::Revoked);
    CHECK(!appOwned(r, kNow + kD) && r.own.empty() && r.revoked);
    CHECK(fold(r, fx::kOwn, kNow + kD) == Answer::Stale && !appOwned(r, kNow + kD)); // (replayed after the refusal)
}

TEST(member_token_own_ends_only_this_members_grant) {
    State s = granted();
    CHECK(fold(s, fx::kOwnOtherMember, kNow + kD) == Answer::Stale && entitled(s, kNow + kD));
    CHECK(fold(s, fx::kOwnOlder, kNow + kD) == Answer::Stale && entitled(s, kNow + kD));
    CHECK(fold(s, fx::kOwnNewer, kNow + kD) == Answer::Owned);
    CHECK(!entitled(s, kNow + kD) && s.token.empty() && s.ended && appOwned(s, kNow + kD));
    CHECK(fold(s, fx::kGrant, kNow + kD) == Answer::Stale && !entitled(s, kNow + kD)); // (the old grant played back)
    CHECK(fold(s, fx::kGrantNewer, kNow + 2 * kD) == Answer::Granted && entitled(s, kNow + 2 * kD)); // joined again
}

TEST(member_token_ownership_and_the_clock) {
    State s = owner();
    CHECK(observe(s, kNow + 30 * kD));
    CHECK(appOwned(s, kNow + 29 * kD + 1) && !appOwned(s, kNow + 29 * kD - 1)); // set back more than a day
    State t = owner();
    CHECK(!appOwned(t, kNow - kD - 1));
}

TEST(member_token_restore_reads_ownership_from_signed_tokens_only) {
    const Install in;
    const uint8_t* hash = in.hash;
    State o = owner();
    State same = o;
    CHECK(!restore(same, testKeys(), hash) && appOwned(same, kNow));
    State edited = o;
    edited.ownEnd = kNow + 900 * kD; // never from a stored field
    CHECK(!restore(edited, testKeys(), hash) && edited.ownEnd == kNow + 90 * kD); // (nothing stored differs)
    State forged;
    forged.ownEnd = kNow + 900 * kD;
    restore(forged, testKeys(), hash);
    CHECK(forged.ownEnd == 0 && !appOwned(forged, kNow));
    for (const char* body : {fx::kOwnOtherInstall, fx::kOwnTooLong, fx::kOwnOtherKey, fx::kGrant, "AAAA"}) {
        State bad;
        bad.own = body; // not genuine, not for this install, or a token that says nothing about owning
        bad.ownEnd = kNow + 90 * kD;
        CHECK(restore(bad, testKeys(), hash) && bad.own.empty() && !appOwned(bad, kNow));
    }
    // A kind 3 put where the grant goes is no grant.
    State asGrant;
    asGrant.token = fx::kOwn;
    CHECK(restore(asGrant, testKeys(), hash) && asGrant.token.empty() && !entitled(asGrant, kNow));
    // A flag-8 grant alone carries its ownership (no `own` stored).
    State flagged;
    flagged.token = fx::kGrantOwned;
    CHECK(restore(flagged, testKeys(), hash) && appOwned(flagged, kNow + 60 * kD) && flagged.own == fx::kGrantOwned);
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
    CHECK(!appOwned(o, kNow) && o.own.empty());
}
