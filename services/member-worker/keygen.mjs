// The owner's key ceremony (never an agent's): makes an Ed25519 pair and writes the private half to a new file (0600).
//   node keygen.mjs signing OUT   -> OUT = the Worker's SIGNING_KEY (PKCS#8, base64url): `wrangler secret put SIGNING_KEY < OUT`,
//                                    then two encrypted offline backups, then delete OUT. Prints the public half (hex) for
//                                    src/core/MemberToken.h kKeyCurrentHex (or kKeyNextHex when rotating).
//   node keygen.mjs enrol OUT     -> OUT = the onboarding tool's enrol key (32 raw bytes; ~/Work/.sf/members/enrol.key).
//                                    Prints the public half (hex) for wrangler.toml ENROL_PUBLIC_KEY.
// Refuses to overwrite an existing file. Prints nothing secret.
import { webcrypto } from "node:crypto";
import { openSync, writeSync, closeSync } from "node:fs";

const [what, out] = process.argv.slice(2);
if (!["signing", "enrol"].includes(what) || !out) {
    console.error("usage: node keygen.mjs signing|enrol OUT");
    process.exit(2);
}
const k = await webcrypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
const pkcs8 = new Uint8Array(await webcrypto.subtle.exportKey("pkcs8", k.privateKey));
if (pkcs8.length !== 48) throw new Error("unexpected PKCS#8 layout: the seed is not its last 32 bytes"); // (RFC 8410 v1)
const secret = what === "signing" ? Buffer.from(Buffer.from(pkcs8).toString("base64url")) : Buffer.from(pkcs8.subarray(pkcs8.length - 32));
const fd = openSync(out, "wx", 0o600);
writeSync(fd, secret);
closeSync(fd);
console.log(Buffer.from(await webcrypto.subtle.exportKey("raw", k.publicKey)).toString("hex"));
