// Writes tests/member_token_fixtures.h: member tokens made by the sign-in service's own encoder
// (services/member-worker/src/token.js) under throwaway keys made here (their private halves are never saved), so the
// app's reader (src/core/MemberToken.cpp) is tested against the bytes the service really sends.
//   node tests/tools/make_member_token_fixtures.mjs > tests/member_token_fixtures.h
import { createHash, webcrypto } from "node:crypto";
import * as token from "../../services/member-worker/src/token.js";

const T = 1800000000; // 2027-01-15, kNow in tests/test_member_token.cpp
const DAY = token.DAY;
const INSTALL = "00112233445566778899aabbccddeeff";
const OTHER_INSTALL = "ffeeddccbbaa99887766554433221100";
const installHash = (id) => new Uint8Array(createHash("sha256").update("sf-install-v1\0" + id).digest());
const sub = new Uint8Array(16).map((_, i) => 0xa0 + i);

async function pair() {
    const k = await webcrypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
    const pub = new Uint8Array(await webcrypto.subtle.exportKey("raw", k.publicKey));
    return { priv: k.privateKey, pubHex: Buffer.from(pub).toString("hex") };
}
const current = await pair();
const next = await pair();
const other = await pair();

const base = { kid: 1, kind: token.KIND_GRANT, flags: token.FLAG_RENEWING, sub, installHash: installHash(INSTALL), iat: T, exp: T + 14 * DAY };
const own = { kind: token.KIND_OWN, flags: 0 };
const otherSub = new Uint8Array(16).fill(0x5a);
const cases = [
    ["kGrant", "a renewing membership, 14 days", {}, current],
    ["kGrantNextKey", "the same under the next key (kid 2)", { kid: 2 }, next],
    ["kGrantCancelled", "cancelled: ends at its period end, 5 days on", { flags: 0, exp: T + 5 * DAY }, current],
    ["kGrantPastDue", "past due: period end (yesterday) + 3 days", { flags: token.FLAG_PAST_DUE, exp: T + 2 * DAY }, current],
    ["kGrantNewer", "a renewal two days later", { iat: T + 2 * DAY, exp: T + 16 * DAY }, current],
    ["kGrantOlder", "an answer from before kGrant", { iat: T - 3 * DAY, exp: T + 11 * DAY }, current],
    ["kRevokedNewer", "a signed refusal after kGrant", { kind: token.KIND_REVOKED, flags: 0, iat: T + DAY, exp: T + DAY }, current],
    ["kRevokedOlder", "a signed refusal from before kGrant (a replay)", { kind: token.KIND_REVOKED, flags: 0, iat: T - DAY, exp: T - DAY }, current],
    ["kRevokedNoMember", "a newer refusal for an unknown code (no member id)", { kind: token.KIND_REVOKED, flags: 0, sub: new Uint8Array(16), iat: T + DAY, exp: T + DAY }, current],
    ["kRevokedOtherMember", "a newer refusal carrying another member's id", { kind: token.KIND_REVOKED, flags: 0, sub: otherSub, iat: T + DAY, exp: T + DAY }, current],
    ["kTooLong", "exp - iat one second over 14 days", { exp: T + 14 * DAY + 1 }, current],
    ["kExpBeforeIat", "exp before iat", { exp: T - 1 }, current],
    ["kUnknownKid", "key id 3, signed with the current key", { kid: 3 }, current],
    ["kKidMismatch", "says key 2, signed with the current key", { kid: 2 }, current],
    ["kVersion2", "version 2", { version: 2 }, current],
    ["kGrantOtherInstall", "bound to another install", { installHash: installHash(OTHER_INSTALL) }, current],
    ["kOtherKey", "signed by a key the app doesn't have", {}, other],
    ["kUnknownKind", "kind 4", { kind: 4 }, current],
    // "The app is theirs": kind 3 (not a member, 90 days) and the two grant flags.
    ["kOwn", "not a member, the app is theirs", { ...own, iat: T, exp: T + 90 * DAY }, current],
    ["kOwnNewer", "the same a day after kGrant (the membership ended)", { ...own, iat: T + DAY, exp: T + 91 * DAY }, current],
    ["kOwnLater", "the same asked again 92 days on", { ...own, iat: T + 92 * DAY, exp: T + 182 * DAY }, current],
    ["kOwnOlder", "the same from before kGrant (a replay)", { ...own, iat: T - DAY, exp: T + 89 * DAY }, current],
    ["kOwnOtherMember", "a newer kind 3 carrying another member's id", { ...own, sub: otherSub, iat: T + DAY, exp: T + 91 * DAY }, current],
    ["kOwnOtherInstall", "a kind 3 bound to another install", { ...own, installHash: installHash(OTHER_INSTALL), iat: T, exp: T + 90 * DAY }, current],
    ["kOwnOtherKey", "a kind 3 signed by a key the app doesn't have", { ...own, iat: T, exp: T + 90 * DAY }, other],
    ["kOwnTooLong", "kind 3 for 91 days", { ...own, iat: T, exp: T + 91 * DAY }, current],
    ["kOwnNoEnd", "kind 3 without an end", { ...own, iat: T, exp: T }, current],
    ["kOwnExpBeforeIat", "kind 3, exp before iat", { ...own, iat: T, exp: T - 1 }, current],
    ["kGrantOwned", "a member whose app is also theirs (flag 8)", { flags: token.FLAG_RENEWING | token.FLAG_OWNED }, current],
    ["kGrantOwnedCancelled", "the same, cancelled: the grant ends 5 days on", { flags: token.FLAG_OWNED, exp: T + 5 * DAY }, current],
    ["kGrantUnchecked", "two days later, the count couldn't be read (flag 16)", { flags: token.FLAG_RENEWING | token.FLAG_OWN_UNCHECKED, iat: T + 2 * DAY, exp: T + 16 * DAY }, current],
    ["kGrantNotOwned", "two days later, the payments were read: not theirs (flag 32)", { flags: token.FLAG_RENEWING | token.FLAG_NOT_OWNED, iat: T + 2 * DAY, exp: T + 16 * DAY }, current],
    ["kGrantUncheckedOtherMember", "flag 16 for another member", { flags: token.FLAG_RENEWING | token.FLAG_OWN_UNCHECKED, sub: otherSub, iat: T + 2 * DAY, exp: T + 16 * DAY }, current],
    ["kRevokedLast", "a signed refusal five days after kGrant", { kind: token.KIND_REVOKED, flags: 0, iat: T + 5 * DAY, exp: T + 5 * DAY }, current],
];

const lines = [
    "// SculptForge - open source digital sculpting",
    "// SPDX-License-Identifier: GPL-3.0-or-later",
    "//",
    "// Generated by tests/tools/make_member_token_fixtures.mjs (the sign-in service's encoder, throwaway keys whose private",
    "// halves were never saved). Regenerate with: node tests/tools/make_member_token_fixtures.mjs > tests/member_token_fixtures.h",
    "#pragma once",
    "",
    "namespace member_token_fixtures {",
    `constexpr long long kT = ${T};`,
    `constexpr const char* kInstall = "${INSTALL}";`,
    `constexpr const char* kOtherInstall = "${OTHER_INSTALL}";`,
    `constexpr const char* kCurrentKey = "${current.pubHex}";`,
    `constexpr const char* kNextKey = "${next.pubHex}";`,
    `constexpr const char* kOtherPublicKey = "${other.pubHex}";`,
];
for (const [name, what, change, key] of cases) {
    const bytes = await token.sign(token.payload({ ...base, ...change }), key.priv);
    lines.push(`// ${what}`, `constexpr const char* ${name} = "${token.base64url(bytes)}";`);
}
lines.push("} // namespace member_token_fixtures", "");
process.stdout.write(lines.join("\n"));
