// Member tokens: the signed answer the member sign-in service gives the app (src/core/MemberToken.h reads it).
//   payload (72 bytes) = "SFMT" | version 1 | key id | kind (1 grant, 2 revoked, 3 own) | flags
//                        | sub (16 bytes, opaque, not the Stripe id) | install hash (32 bytes) | iat (int64 LE) | exp (int64 LE)
//   signature (64)     = Ed25519 over "sculptforge-member-token-v1\0" || payload
//   wire               = base64url (no padding) of payload || signature, the whole response body
// The app checks the signature on the raw bytes before it reads any field, and refuses an unknown version or key id.

export const MAGIC = "SFMT";
export const VERSION = 1;
export const PAYLOAD_BYTES = 72;
export const TOKEN_BYTES = PAYLOAD_BYTES + 64;
export const KIND_GRANT = 1;
export const KIND_REVOKED = 2;
export const KIND_OWN = 3; // the app is theirs and they are NOT a member now, until exp (readers older than it: "unknown kind", offline)
export const FLAG_RENEWING = 1;
export const FLAG_PAST_DUE = 2;
export const FLAG_STUDIO = 4;
export const FLAG_OWNED = 8;         // a member's grant: the app is also theirs, until iat + OWN_LIFETIME (older apps ignore the flag)
export const FLAG_OWN_UNCHECKED = 16; // a member's grant: that couldn't be read just now; the app keeps what it holds
export const FLAG_NOT_OWNED = 32;     // a member's grant: the payments were read in full and the app isn't theirs. None of 8, 16, 32: not looked at
export const DOMAIN = new TextEncoder().encode("sculptforge-member-token-v1\0");
export const DAY = 86400;
export const MAX_LIFETIME = 14 * DAY;
export const OWN_LIFETIME = 90 * DAY; // "the app is yours": renewed at every check, so a returned payment takes it back
export const PAST_DUE_EXTRA = 3 * DAY;

// The payload bytes for { kid, kind, flags, sub (16 bytes), installHash (32 bytes), iat, exp } (seconds).
export function payload({ kid, kind, flags = 0, sub, installHash, iat, exp, version = VERSION }) {
    if (sub.length !== 16 || installHash.length !== 32) throw new Error("token: sub is 16 bytes, install hash 32");
    const out = new Uint8Array(PAYLOAD_BYTES);
    out.set(new TextEncoder().encode(MAGIC), 0);
    out[4] = version;
    out[5] = kid;
    out[6] = kind;
    out[7] = flags;
    out.set(sub, 8);
    out.set(installHash, 24);
    const view = new DataView(out.buffer);
    view.setBigInt64(56, BigInt(iat), true);
    view.setBigInt64(64, BigInt(exp), true);
    return out;
}

// payload || Ed25519(DOMAIN || payload) under `privateKey` (a WebCrypto Ed25519 CryptoKey).
export async function sign(payloadBytes, privateKey) {
    const message = new Uint8Array(DOMAIN.length + payloadBytes.length);
    message.set(DOMAIN, 0);
    message.set(payloadBytes, DOMAIN.length);
    const signature = new Uint8Array(await crypto.subtle.sign("Ed25519", privateKey, message));
    const out = new Uint8Array(payloadBytes.length + signature.length);
    out.set(payloadBytes, 0);
    out.set(signature, payloadBytes.length);
    return out;
}

export function base64url(bytes) {
    let s = "";
    for (const b of bytes) s += String.fromCharCode(b);
    return btoa(s).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

// When a grant ends (the owner's rules, docs/design/member-signin.md): a renewing subscription gets the full 14 days;
// one that is cancelled (ends at its period end) never past the period end; a past-due one never past period end + 3 days.
export function grantExp({ iat, renewing, pastDue, periodEnd }) {
    const full = iat + MAX_LIFETIME;
    if (pastDue) return Math.min(full, periodEnd + PAST_DUE_EXTRA);
    if (!renewing) return Math.min(full, periodEnd);
    return full;
}
