// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Offline member keys: a member without a GitHub sign-in pastes the key from their welcome mail and the app treats them
// as a member for good (App::pleaBlocked). Verify only, no network: the key is checked against the public key compiled in
// below at each start, so a stored key edited to anything else counts as no key.
//   payload   = "SFMK" | version 1 | code length (1 byte) | code (ASCII [a-z0-9-], 1 to 24 bytes)
//               | issued (days since 2026-01-01, uint16 little-endian)
//   signature = Ed25519 (core/Ed25519.h) over "sculptforge-member-key-v1\0" || payload
//   text      = "SFMK-" + Crockford base32 of payload || signature, in dash-separated groups of 8
// Parsing ignores case, spaces and dashes (Crockford's O/I/L read as 0/1/1), and refuses anything over
// kMemberKeyMaxText characters before decoding. Pure and bounded; a malformed key gives an error, never an exception.
// The signing half lives off the repository (the onboarding tools); it is NOT the update signing key (core/SelfUpdate.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sf::memberkey {

// The public half of the member-key signing pair (Ed25519, 32 bytes as hex; created 11-28). Never the release key's.
inline constexpr const char* kMemberKeyPublicKeyHex = "95dd325eceeba45ef4689191a1abca349ce0a58c607b9efdb1f915ff826b4d9e";

inline constexpr size_t kMemberKeyMaxText = 200;  // characters, checked before anything is decoded
inline constexpr size_t kMemberCodeMax = 24;      // bytes
inline constexpr int kMemberKeyFutureDays = 2;    // an issue date up to this far past today is allowed (time zones, clocks)
inline constexpr int64_t kMemberKeyEpoch = 1767225600; // 2026-01-01 00:00 UTC, day 0 of the issue date

struct MemberKey {
    std::string code; // the onboarding code (shown on screen only, never sent)
    int issuedDay = 0; // days since 2026-01-01
};

// Days since 2026-01-01 (UTC) for a time in seconds since 1970; negative before it.
int dayFromUnix(int64_t unixSeconds);

// The key's bytes from its text (prefix, case, spaces and dashes as above); "" on success, else why not.
std::string decodeText(std::string_view text, std::vector<uint8_t>& bytes);
// The text of payload || signature bytes (the signing tools make the same; the tests use it to build bad keys).
std::string encodeText(const std::vector<uint8_t>& bytes);

// Checks `text` against `publicKey` with today = `today` (days since 2026-01-01): "" and `out` filled when it is a
// genuine key, else a short reason (out left empty).
std::string verify(std::string_view text, int today, const uint8_t publicKey[32], MemberKey& out);
// The same under the compiled-in key (kMemberKeyPublicKeyHex).
std::string verify(std::string_view text, int today, MemberKey& out);

} // namespace sf::memberkey
