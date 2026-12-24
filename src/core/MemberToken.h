// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Member sign-in (docs/design/member-signin.md): a member enters the member code from their welcome mail once, the app
// asks our sign-in service (services/member-worker) for a token, and the token says until when this install counts as
// a member. This file reads and keeps that token. Pure and bounded (unit tested and fuzzed on every platform); the
// network and the secure storage are the platform's (android/app/src/member/.../MemberSignin.java), and they hand the
// answer's body over as it came.
//
//   payload (72 bytes) = "SFMT" | version 1 | key id | kind (1 grant, 2 revoked, 3 own) | flags
//                        | sub (16 bytes, opaque) | install hash (32 bytes) | iat (int64 LE) | exp (int64 LE)
//   signature (64)     = Ed25519 (core/Ed25519.h) over "sculptforge-member-token-v1\0" || payload
//   answer body        = base64url (no padding) of payload || signature, at most kAnswerMax bytes
//
// The signature is checked on the raw bytes before any field is read; an unknown version, key id or kind is refused.
// A grant lasts at most 14 days (the app checks exp - iat itself). Anything that isn't a genuine answer for this install
// (an error page, a timeout, a tampered or foreign token) counts as "offline": the token already held stays until its
// exp. Only a signed refusal newer than the held grant, for the same member (its opaque id), ends it early; a refusal with
// no member id (an unknown code) applies only while no pass is held. The clock: refused while it reads more than a day
// before the latest time seen; a newer genuine grant resets that time to max(its iat, now), so a clock once set
// forward recovers at the next answer.
//
// "The app is yours" (one paid yearly membership) is kept apart from membership: appOwned(), never entitled(). A kind-3
// answer says the app is theirs and they are not a member now; a member's grant says it with kOwned. Either holds for
// kOwnLifetime after its iat, offline too, and each check online renews it, so it lasts as long as the payment does: a
// returned one ends it at the next check (a grant with neither flag, or a refusal). kOwnUnchecked on a grant leaves what is
// held as it is, its end too. kNotOwned: the payments were read and the app isn't theirs; a grant with none of the three comes
// from a service that doesn't look (yet), so the app never says "not included" from it. The same stale, replay, install, member and clock rules apply.
//
// Time is the latest of the clock and what this install has reached: the time it spent running counts too (observe), so a
// clock that stands still or is set back a little uses a token up like one that runs.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sf::membertoken {

// The sign-in service's public keys (Ed25519, 32 bytes as hex): key id 1 = current, 2 = next (rotation: answers move to
// the next key once every app in use carries it). Current: made 12-06; its private half is the Worker secret SIGNING_KEY.
inline constexpr const char* kKeyCurrentHex = "e242e6887d80d13d76509dadd18f98b68ebc24cdcba1b8feebb2ce8c97d65e79";
inline constexpr const char* kKeyNextHex = "";

inline constexpr size_t kPayloadBytes = 72;
inline constexpr size_t kTokenBytes = kPayloadBytes + 64;
inline constexpr size_t kAnswerMax = 4096;           // bytes of answer body; longer is refused before decoding
inline constexpr int64_t kDay = 86400;
inline constexpr int64_t kMaxLifetime = 14 * kDay;   // exp - iat of a grant
inline constexpr int64_t kOwnLifetime = 90 * kDay;   // "the app is yours" after its answer; exp - iat of a kind 3 at most
inline constexpr int64_t kOwnNoticeBefore = 14 * kDay; // "Go online once to keep SculptForge unlocked"
inline constexpr int64_t kClockSlack = kDay;         // the clock may read this far before the latest time seen
inline constexpr int64_t kNoticeBefore = 3 * kDay;   // "Connect once to keep your membership active"
inline constexpr int64_t kRefreshSeconds = 12 * 3600; // asked again this often while the app runs (plus launch, foreground)
inline constexpr int64_t kReturnSeconds = 3600;        // signed in, back in front: asked only when its last answer is older than this
inline constexpr size_t kInstallIdHex = 32;          // a random 128-bit install id, as lowercase hex

enum Flags : uint8_t { kRenewing = 1, kPastDue = 2, kStudio = 4, kOwned = 8, kOwnUnchecked = 16, kNotOwned = 32 };
enum class Kind : uint8_t { Grant = 1, Revoked = 2, Own = 3 };

struct Keys {
    uint8_t current[32] = {};
    uint8_t next[32] = {};
    bool hasCurrent = false;
    bool hasNext = false;
};
// The compiled-in keys above.
Keys compiledKeys();
// Keys from hex (tests; "" for none). False when a non-empty one isn't a valid key.
bool keysFromHex(std::string_view currentHex, std::string_view nextHex, Keys& out);

struct Token {
    uint8_t kid = 0;
    Kind kind = Kind::Grant;
    uint8_t flags = 0;
    uint8_t sub[16] = {};
    uint8_t install[32] = {};
    int64_t iat = 0;
    int64_t exp = 0;
};

// SHA-256("sf-install-v1\0" || install id): what leaves the device (the id itself never does) and what a token binds to.
void installHash(std::string_view installId, uint8_t out[32]);
// A well-formed install id (kInstallIdHex lowercase hex characters).
bool installIdValid(std::string_view installId);

// The answer body's bytes (base64url; trailing whitespace ignored). "" on success, else why not.
std::string decode(std::string_view body, std::vector<uint8_t>& bytes);
// The answer body for token bytes (the stored form).
std::string encode(const std::vector<uint8_t>& bytes);
// "" and `out` filled when `bytes` is a genuine token for this install under `keys`, else why not (out untouched).
std::string verify(const std::vector<uint8_t>& bytes, const Keys& keys, const uint8_t install[32], Token& out);

// What this install keeps (app-private storage: not secret, it is signed and bound to the install).
struct State {
    std::string token;        // the held grant's answer body ("": none)
    std::string own;          // the answer body that last said the app is theirs (kind 3, or a grant with kOwned); store it too
    int64_t iat = 0;          // the latest accepted answer's iat (grant, own or refusal)
    int64_t exp = 0;
    uint8_t flags = 0;
    int64_t ownExp = 0;       // when `own` ends (read from it, not stored)
    int64_t highestSeen = 0;  // the latest time this install has reached: the clock, or time spent running since (seconds since 1970)
    bool revoked = false;     // a signed refusal newer than any grant: not a member
    bool ended = false;       // had a grant here that ended (expired or refused): the gate says so
};

enum class Answer { Granted, Revoked, Stale, Offline, Owned };
// Folds an answer body from the service in at `now`: Granted (a newer genuine grant), Revoked (a newer genuine refusal),
// Owned (a newer genuine kind 3: the app is theirs, any membership held here is over: store it like a grant), Stale (genuine but not newer: ignored), Offline (not a genuine answer for this install: ignored, the held token stays).
Answer accept(State& s, std::string_view body, const Keys& keys, const uint8_t install[32], int64_t now);
// At start: the stored token and own must still verify for this install (an edited file counts as none), and ownership is
// read from them again. True when something changed.
bool restore(State& s, const Keys& keys, const uint8_t install[32]);
// The time moves on: the clock reads `now` and the app ran `ran` seconds since the last call. True when it is worth saving
// (once an hour), or a restart would forget it.
bool observe(State& s, int64_t now, int64_t ran = 0);
// Forget the token (the member replaced their code, or signed out).
void clear(State& s);

enum class Status { None, Active, Expired, Revoked, ClockBehind };
Status status(const State& s, int64_t now);
inline bool entitled(const State& s, int64_t now) { return status(s, now) == Status::Active; }
// Whether the app is theirs (not the same as being a member: ask entitled() for that). None: nothing says so.
Status ownStatus(const State& s, int64_t now);
inline bool appOwned(const State& s, int64_t now) { return ownStatus(s, now) == Status::Active; }
// It is theirs, and the answer that says so runs out within kOwnNoticeBefore (offline for a long time).
bool ownNoticeDue(const State& s, int64_t now);
// Offline for long enough that a renewing membership's grant runs out within kNoticeBefore.
bool noticeDue(const State& s, int64_t now);

// --- What the platform side reports (app/MemberSignin.h state()): "sfsignin 1" then key=value lines, at most kStateMax
// bytes; unknown keys are skipped, a repeated key: the last counts. ---
inline constexpr size_t kStateMax = kAnswerMax + 512;
// The last request: none yet, answered, no answer (or not ours), rate limited, or the membership has all its devices (the
// service listed them: sign one out first; nobody was signed out), or its code was used on too many new devices lately;
// the service refused this device (403: its key no longer matches the one it signed in with: waiting won't heal it), or
// answered with no answer of ours (another status: 400, 503...); or the platform side asked nobody, as the last request
// was too recent (the service allows one a minute): nothing new.
enum class Net { None, Ok, Offline, Limited, Devices, NewDevices, Refused, Failed, Soon };
inline constexpr size_t kDevicesMax = 8;
inline constexpr size_t kDeviceNameMax = 40;
struct Device {
    std::string id;       // 12 hex characters (the start of its install hash)
    int64_t lastSeen = 0; // the day it last checked in (seconds since 1970, a midnight UTC)
    std::string name;     // its model ("Pixel 10"), printable ASCII, at most kDeviceNameMax
};
struct Report {
    std::string install;  // the install id (kInstallIdHex hex; "" until known)
    bool hasCode = false; // a member code is stored (it is never reported)
    bool busy = false;    // a request is on its way
    uint32_t gen = 0;     // requests finished so far, this run (each counts, whatever came back)
    Net net = Net::None;
    std::string body;     // the last 200 answer's body as it came (at most kAnswerMax), "" for none
    std::vector<Device> devices; // with Net::Devices: the membership's devices
    bool removing = false; // a sign-out of one of them is on its way
};
// "" and `out` filled, else why the text was refused (`out` untouched).
std::string parseReport(std::string_view text, Report& out);

// A member code as typed (case, spaces and dashes ignored; Crockford's O, I, L read as 0, 1, 1): its 26 characters, or ""
// when it can't be one. Checked before anything is stored or sent.
std::string normalizeCode(std::string_view typed);

// The member code in pasted text (normalized), or "": the whole text as normalizeCode takes it, line breaks and the mail's
// other dashes aside, or a code among other words written as the welcome mail writes it (26 in one piece, or groups of
// 5-5-5-5-6). Dashed or one-piece codes win over space-separated groups, which must hold a digit (words don't).
std::string codeInText(std::string_view text);

} // namespace sf::membertoken
