// Stand-ins for the Workers runtime pieces the issuer uses: a Durable Object whose storage is in memory, and fake Stripe and
// GitHub answers. Enough to test src/index.js under plain Node (node --test test/).
import { webcrypto, generateKeyPairSync, sign } from "node:crypto";
import { Issuer } from "../src/index.js";

export class MemoryStorage {
    constructor() {
        this.map = new Map();
        this.alarmAt = null;
    }
    async get(key) { return structuredClone(this.map.get(key)); }
    async put(key, value) { this.map.set(key, structuredClone(value)); }
    async delete(keys) { for (const k of [].concat(keys)) this.map.delete(k); }
    async list({ prefix = "" } = {}) { return new Map([...this.map].filter(([k]) => k.startsWith(prefix)).map(([k, v]) => [k, structuredClone(v)])); }
    async getAlarm() { return this.alarmAt; }
    async setAlarm(at) { this.alarmAt = at; }
}

const b64url = (bytes) => Buffer.from(bytes).toString("base64url");

export async function keyPair() {
    const k = await webcrypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign", "verify"]);
    return {
        privateKey: k.privateKey,
        publicKey: k.publicKey,
        pkcs8: b64url(new Uint8Array(await webcrypto.subtle.exportKey("pkcs8", k.privateKey))),
        rawHex: Buffer.from(await webcrypto.subtle.exportKey("raw", k.publicKey)).toString("hex"),
    };
}

// subs: { cus_x: [stripe subscription objects] }; releases: GitHub releases list. Calls are recorded in env.calls.
// env.invoices: { cus_x: [stripe invoice objects, newest first] }, paged like Stripe (env.pageSize per page);
// env.invoiceStatus makes the invoice list answer that error, env.invoiceHang makes it never answer.
export async function fakeEnv({ subs = {}, releases = [], stripeDown = false } = {}) {
    const signing = await keyPair();
    const enrol = await keyPair();
    const env = {
        SIGNING_KEY: signing.pkcs8, SIGNING_KID: "1", ENROL_PUBLIC_KEY: enrol.rawHex, STRIPE_KEY: "rk_test_x",
        GITHUB_TOKEN: "github_pat_x", APK_REPO: "sculptforge/sculptforge-insiders", APK_PAGE: "https://sculptforge.app/android-members.html",
        ALLOWED_ORIGINS: "https://sculptforge.app,https://www.sculptforge.app", NO_PAD: true,
        clock: 1800000000 * 1000, calls: [], subs, charges: {}, invoices: {}, pageSize: 100, releases, stripeDown, signing, enrol,
    };
    env.NOW = () => env.clock;
    env.FETCH = async (url, init = {}) => {
        env.calls.push({ url, init });
        const u = new URL(url);
        if (u.host === "api.stripe.com") {
            if (env.stripeDown) return new Response("{}", { status: 500 });
            if (u.pathname === "/v1/invoices") return invoicePage(env, u, init);
            if (u.pathname === "/v1/charges") return Response.json({ data: env.charges[u.searchParams.get("customer")] || [] });
            return Response.json({ data: env.subs[u.searchParams.get("customer")] || [] });
        }
        if (u.host === "api.github.com" && u.pathname.endsWith("/releases")) return Response.json(env.releases);
        const m = u.pathname.match(/\/releases\/assets\/(\d+)$/);
        if (u.host === "api.github.com" && m)
            return new Response(null, { status: 302, headers: { Location: `https://objects.githubusercontent.com/signed/${m[1]}?X-Amz-Expires=300` } });
        return new Response("not faked", { status: 599 });
    };
    env.storage = new MemoryStorage();
    env.issuer = new Issuer({ storage: env.storage }, env);
    return env;
}

function invoicePage(env, u, init) {
    if (env.invoiceHang) return new Promise((_, reject) => {
        const alive = setTimeout(() => reject(new Error("the request was never aborted")), 5000);
        init.signal.addEventListener("abort", () => { clearTimeout(alive); reject(init.signal.reason); });
    });
    if (env.invoiceStatus) return new Response('{"error":{}}', { status: env.invoiceStatus });
    const all = env.invoices[u.searchParams.get("customer")] || [];
    const after = u.searchParams.get("starting_after");
    const from = after ? all.findIndex((i) => i.id === after) + 1 : 0;
    const data = all.slice(from, from + env.pageSize);
    return Response.json({ data, has_more: from + data.length < all.length });
}

// A signed enrol request body, as the onboarding tool makes it.
export async function enrolBody(env, { codeHash, customer, op = "enrol", ts = Math.floor(env.clock / 1000), nonce, key = env.enrol.privateKey }) {
    nonce = nonce || Buffer.from(webcrypto.getRandomValues(new Uint8Array(16))).toString("hex");
    const payload = new TextEncoder().encode(JSON.stringify({ code_hash: codeHash, customer, op, ts, nonce }));
    const domain = new TextEncoder().encode("sculptforge-member-enrol-v1\0");
    const msg = new Uint8Array(domain.length + payload.length);
    msg.set(domain, 0);
    msg.set(payload, domain.length);
    const sig = new Uint8Array(await webcrypto.subtle.sign("Ed25519", key, msg));
    return JSON.stringify({ payload: b64url(payload), sig: b64url(sig) });
}

// A device as the app is: a Keystore-like EC P-256 key; signs DEVICE_DOMAIN || route \n install \n ts (DER, like Android).
const devices = new Map();
export function device(install, holder = install) { // (another holder: a second key claiming the same install)
    if (!devices.has(holder)) devices.set(holder, generateKeyPairSync("ec", { namedCurve: "P-256" }));
    const k = devices.get(holder);
    return {
        key: k.publicKey.export({ type: "spki", format: "der" }).toString("base64"),
        sign: (route, ts) => sign("sha256", Buffer.from(`sculptforge-member-device-v1\0${route}\n${install}\n${ts}`), { key: k.privateKey, dsaEncoding: "der" }).toString("base64"),
    };
}

// A signed request from the onboarding tool for another op (the weekly report).
export async function opBody(env, op, { ts = Math.floor(env.clock / 1000), nonce } = {}) {
    nonce = nonce || Buffer.from(webcrypto.getRandomValues(new Uint8Array(16))).toString("hex");
    const payload = new TextEncoder().encode(JSON.stringify({ op, ts, nonce }));
    const domain = new TextEncoder().encode("sculptforge-member-enrol-v1\0");
    const sig = new Uint8Array(await webcrypto.subtle.sign("Ed25519", env.enrol.privateKey, Buffer.concat([domain, payload])));
    return JSON.stringify({ payload: b64url(payload), sig: b64url(sig) });
}
