// SculptForge member sign-in service (Cloudflare Worker). Design: docs/design/member-signin.md. Three routes:
//
//   POST /v1/token  {"code","install_hash","app_version","device_key","device_name","ts","sig"}  (JSON, 1 KB max)
//        -> 200 text/plain: a signed member token (src/token.js), a grant, "the app is yours" or a refusal, for that install;
//           409 {"devices":[{id,name,last_seen}]}: the membership has 3 devices, sign one out first
//   POST /v1/devices/remove  the same fields + "remove" (a device id from the 409): signs that device out
//   POST /v1/report {"payload","sig"}  (the onboarding tool, weekly): 4th-device attempts per customer, last 7 days (and how
//        often the Stripe key was refused the invoice list)
//   POST /v1/enrol  {"payload","sig"}  (the onboarding tool registers a member's code: a signed, fresh, one-time request)
//        -> 200 {"ok":true}
//   POST /v1/apk    form field "code"  (the members page of the website)
//        -> 303 to a 5-minute signed link of ours (GET /v1/apk/file, the APK from R2: binding APKS), or without R2 to
//           GitHub's short-lived download URL on the latest members' release; or back to the page with ?e=
//
// Every refusal of a code (unknown, inactive, replaced, device signed out) is the same signed refusal after the same
// minimum time. Errors on our side (Stripe or GitHub down) are 503, which the app treats as offline. Nothing is logged:
// no code, hash, install, token, Stripe id or IP; the only record is hourly counts. Rate-limit keys are HMAC(daily salt,
// IP), and the salts go after two days. State lives in one Durable Object (strongly consistent), not KV.
import * as token from "./token.js";

export const MAX_BODY = 1024;
export const MIN_TOKEN_MS = 600;          // every /v1/token answer takes at least this long (same timing for every refusal)
export const MAX_INSTALLS = 3;            // devices per membership; a 4th gets the list to sign one out (409), nobody is evicted
export const MAX_REMOVED = 32;            // signed-out devices remembered per code (they get the refusal)
export const TS_SKEW_S = 600;             // a device's signed request time may be this far off
export const OVER_LIMIT_KEEP_S = 8 * 86400; // per-day counts of 4th-device attempts, for the weekly private report
export const ENROL_SKEW_S = 300;
export const NONCE_TTL_S = 900;          // (longer than the whole +-ENROL_SKEW_S window)
export const LIMITS = {
    ipMinute: [10, 60], ipDay: [100, 86400], codeDay: [30, 86400], installMinute: [1, 60],
    failHour: [5, 3600], apkCodeDay: [5, 86400], removeCodeDay: [10, 86400],
};
export const FAIL_BLOCK_S = 86400;
export const APK_OBJECT = "android/SculptForge-android-arm64-v8a.apk"; // (the release uploads the members' APK here, metadata version)
export const APK_LINK_S = 300;
// "The app is yours": one paid yearly period or this many distinct paid monthly ones (keeperStatus).
export const KEEPER_MONTHS = 4;
export const KEEPER_STRIPE_VERSION = "2025-02-24.acacia"; // (the count's requests only: invoice.charge and line.price)
export const KEEPER_MAX_PAGES = 5;      // of 100 invoices; more and no answer yet = unreadable
export const KEEPER_TIMEOUT_MS = 4000;  // for all its pages together (the app gives a request 10 s)
const CODE_ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; // Crockford base32
const HEX64 = /^[0-9a-f]{64}$/;
const HEX32 = /^[0-9a-f]{32}$/;
const CUSTOMER = /^cus_[A-Za-z0-9]{4,64}$/;
const VERSION = /^[0-9A-Za-z.+-]{1,32}$/;
const APK_ASSET = /^SculptForge-\d+\.\d+\.\d+-android-arm64-v8a\.apk$/;
const ENROL_DOMAIN = new TextEncoder().encode("sculptforge-member-enrol-v1\0");
const DEVICE_DOMAIN = "sculptforge-member-device-v1\0";
const B64 = /^[A-Za-z0-9+/]+={0,2}$/;
const DEVICE_NAME = /^[\x20-\x7e]{0,40}$/;
const DEVICE_ID = /^[0-9a-f]{12}$/;

// An ECDSA signature as Android's Keystore makes it (DER SEQUENCE of two INTEGERs) in WebCrypto's form (r || s, 32 bytes
// each); null when it isn't one.
export function derToRaw(der) {
    if (der.length < 8 || der[0] !== 0x30 || der[1] !== der.length - 2) return null;
    const out = new Uint8Array(64);
    let at = 2;
    for (let i = 0; i < 2; ++i) {
        if (der[at] !== 0x02) return null;
        const n = der[at + 1];
        let v = der.subarray(at + 2, at + 2 + n);
        if (v.length !== n || n === 0 || n > 33) return null;
        at += 2 + n;
        while (v.length > 32 && v[0] === 0) v = v.subarray(1);
        if (v.length > 32) return null;
        out.set(v, i * 32 + 32 - v.length);
    }
    return at === der.length ? out : null;
}

// The device's proof of possession: ECDSA P-256 (SHA-256) by its Keystore key over DEVICE_DOMAIN || route \n install \n ts.
async function deviceSigned(keyB64, sigB64, route, install, ts) {
    try {
        const key = await crypto.subtle.importKey("spki", Uint8Array.from(atob(keyB64), (c) => c.charCodeAt(0)),
            { name: "ECDSA", namedCurve: "P-256" }, false, ["verify"]);
        const sig = derToRaw(Uint8Array.from(atob(sigB64), (c) => c.charCodeAt(0)));
        if (!sig) return false;
        const msg = new TextEncoder().encode(`${DEVICE_DOMAIN}${route}\n${install}\n${ts}`);
        return await crypto.subtle.verify({ name: "ECDSA", hash: "SHA-256" }, key, sig, msg);
    } catch {
        return false;
    }
}

// A member code as typed: case, spaces and dashes ignored, Crockford's O/I/L read as 0/1/1. 26 characters (128 bits).
export function normalizeCode(text) {
    if (typeof text !== "string" || text.length > 64) return null;
    const s = text.toUpperCase().replace(/[\s-]/g, "").replace(/O/g, "0").replace(/[IL]/g, "1");
    if (s.length !== 26 || [...s].some((c) => !CODE_ALPHABET.includes(c))) return null;
    return s;
}

export async function sha256Hex(text) {
    const d = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
    return hex(new Uint8Array(d));
}
const hex = (bytes) => [...bytes].map((b) => b.toString(16).padStart(2, "0")).join("");
const unhex = (s) => new Uint8Array(s.match(/../g).map((h) => parseInt(h, 16)));
const fromBase64url = (s) => Uint8Array.from(atob(s.replace(/-/g, "+").replace(/_/g, "/")), (c) => c.charCodeAt(0));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const text = (status, body = "", headers = {}) => new Response(body, { status, headers: { "Cache-Control": "no-store", ...headers } });

async function readBody(request, max) {
    const reader = request.body?.getReader();
    if (!reader) return "";
    let size = 0;
    const parts = [];
    for (;;) {
        const { done, value } = await reader.read();
        if (done) break;
        size += value.length;
        if (size > max) {
            reader.cancel();
            return null;
        }
        parts.push(value);
    }
    const all = new Uint8Array(size);
    let at = 0;
    for (const p of parts) {
        all.set(p, at);
        at += p.length;
    }
    return new TextDecoder().decode(all);
}

// The membership as Stripe has it now: { active, renewing, pastDue, periodEnd } or { active: false }. Throws when Stripe
// can't be asked (the caller answers 503). Only the customer id from our own records reaches the query.
export async function stripeStatus(env, customer, fetchImpl = fetch, now = Math.floor(Date.now() / 1000)) {
    if (!CUSTOMER.test(customer)) return { active: false };
    const url = "https://api.stripe.com/v1/subscriptions?" + new URLSearchParams({ customer, status: "all", limit: "20" });
    const res = await fetchImpl(url, { headers: { Authorization: `Bearer ${env.STRIPE_KEY}` } });
    if (!res.ok) throw new Error(`stripe ${res.status}`);
    const subs = (await res.json()).data || [];
    let best = null;
    for (const s of subs) {
        const items = s.items?.data || [];
        let periodEnd = s.current_period_end ?? Math.max(0, ...items.map((i) => i.current_period_end || 0));
        if (s.cancel_at) periodEnd = Math.min(periodEnd, s.cancel_at);
        const renewing = !s.cancel_at_period_end && !s.cancel_at;
        let c = null;
        if ((s.status === "active" || s.status === "trialing") && periodEnd > now) c = { active: true, renewing, pastDue: false, periodEnd };
        else if (s.status === "past_due" && periodEnd + token.PAST_DUE_EXTRA > now) c = { active: true, renewing, pastDue: true, periodEnd };
        if (c && (!best || (best.pastDue && !c.pastDue) || (best.pastDue === c.pastDue && c.periodEnd > best.periodEnd))) best = c;
    }
    if (!best) return { active: false };
    // A refund or a dispute on the latest charge ends it too.
    const cres = await fetchImpl("https://api.stripe.com/v1/charges?" + new URLSearchParams({ customer, limit: "1" }),
        { headers: { Authorization: `Bearer ${env.STRIPE_KEY}` } });
    if (!cres.ok) throw new Error(`stripe ${cres.status}`);
    const last = ((await cres.json()).data || [])[0];
    if (last && (last.refunded || last.amount_refunded > 0 || last.disputed)) return { active: false };
    return best;
}

// The paid membership periods of one invoice: [{ yearly, sub, start, end, credits: [{sub, start, end}] }]. A period counts only when
// money paid for it in full: a paid invoice with a captured, never refunded or disputed charge, no discount, credit note or
// account credit, and the subscription's own line (never a proration or a one-off item) at no more than what was paid.
// `credits` lists the unused time of an earlier plan that a plan switch took off the price; the line counts only if each is
// covered by a period of the same subscription paid in money (keeps checks).
export function paidPeriods(inv) {
    const charge = inv.charge;
    if (typeof charge === "string") throw new Error("charge not expanded");
    const some = (list) => (list || []).some((d) => d.amount > 0);
    if (inv.status !== "paid" || inv.paid_out_of_band || !charge) return [];
    if (charge.status !== "succeeded" || !charge.captured || charge.refunded || charge.amount_refunded > 0 || charge.disputed) return [];
    if (inv.discount || inv.discounts?.length || some(inv.total_discount_amounts)) return [];
    if (inv.pre_payment_credit_notes_amount > 0 || inv.post_payment_credit_notes_amount > 0) return [];
    const paid = inv.amount_paid;
    if (!(paid > 0) || paid < inv.total || charge.amount_captured < paid) return [];
    const lines = [], credits = [];
    let unused = 0;
    for (const l of inv.lines.data) {
        if (l.proration) {
            if (l.amount < 0) {
                unused -= l.amount;
                credits.push({ sub: l.subscription, start: l.period.start, end: l.period.end });
            }
            continue;
        }
        const r = l.price?.recurring;
        if (l.type !== "subscription" || r?.interval_count !== 1 || (r.interval !== "month" && r.interval !== "year")) continue;
        if (!(l.amount > 0) || some(l.discount_amounts) || !(l.period.end > l.period.start)) continue;
        lines.push({ yearly: r.interval === "year", sub: l.subscription, start: l.period.start, end: l.period.end, amount: l.amount });
    }
    const price = lines.reduce((sum, l) => sum + l.amount, 0);
    if (paid + unused < price) return [];
    return lines.map(({ yearly, sub, start, end }) => ({ yearly, sub, start, end, credits: paid < price ? credits : [] }));
}

// One paid year, or KEEPER_MONTHS paid months that don't overlap (two subscriptions over the same month are one month).
export function keeps(periods) {
    const cash = periods.filter((p) => !p.credits.length);
    const counted = periods.filter((p) => p.credits.every((c) => cash.some((q) => q.sub === c.sub && q.start <= c.start && q.end >= c.end)));
    if (counted.some((p) => p.yearly)) return true;
    let n = 0, last = -Infinity;
    for (const p of counted.sort((a, b) => a.end - b.end)) {
        if (p.start < last) continue;
        n += 1;
        last = p.end;
    }
    return n >= KEEPER_MONTHS;
}

// Has this customer paid for enough to keep the app? true, false, null = couldn't be read (any error, a page or time
// bound): never "no"; or "denied" = couldn't be read because the key may not (401/403: counted, so it shows). Recounted on
// every request, nothing stored. It never throws and membership never depends on it.
export async function keeperStatus(env, customer, fetchImpl = fetch, timeoutMs = KEEPER_TIMEOUT_MS) {
    if (!CUSTOMER.test(customer)) return false;
    try {
        const headers = { Authorization: `Bearer ${env.STRIPE_KEY}`, "Stripe-Version": KEEPER_STRIPE_VERSION };
        const signal = AbortSignal.timeout(timeoutMs);
        const periods = [];
        let after = null, cut = false;
        for (let page = 0; page < KEEPER_MAX_PAGES; ++page) {
            const query = new URLSearchParams({ customer, status: "paid", limit: "100", "expand[]": "data.charge" });
            if (after) query.set("starting_after", after);
            const res = await fetchImpl(`https://api.stripe.com/v1/invoices?${query}`, { headers, signal });
            if (!res.ok) return res.status === 401 || res.status === 403 ? "denied" : null;
            const body = await res.json();
            for (const inv of body.data) {
                if (inv.lines.has_more) cut = true; // (lines we haven't seen could be the ones that count)
                periods.push(...paidPeriods(inv));
            }
            if (keeps(periods)) return true; // (more invoices can only add periods)
            if (!body.has_more) return cut ? null : false;
            after = body.data.at(-1).id;
        }
        return null;
    } catch {
        return null;
    }
}

export class Issuer {
    constructor(ctx, env) {
        this.ctx = ctx;
        this.env = env;
        this.fetchImpl = env.FETCH || ((...a) => fetch(...a));
        this.now = env.NOW || (() => Date.now());
    }

    // --- storage helpers: values with an expiry, read as missing once past it; the alarm sweeps them ---
    async getLive(key) {
        const v = await this.ctx.storage.get(key);
        if (v && v.until !== undefined && v.until <= this.nowS()) return undefined;
        return v;
    }
    nowS() { return Math.floor(this.now() / 1000); }
    async ensureAlarm() {
        if ((await this.ctx.storage.getAlarm()) === null) await this.ctx.storage.setAlarm(this.now() + 6 * 3600 * 1000);
    }
    async alarm() {
        const now = this.nowS();
        for (const prefix of ["r:", "n:", "b:", "salt:", "m:", "o:"]) {
            const all = await this.ctx.storage.list({ prefix });
            const gone = [...all].filter(([, v]) => v && v.until !== undefined && v.until <= now).map(([k]) => k);
            for (let i = 0; i < gone.length; i += 128) await this.ctx.storage.delete(gone.slice(i, i + 128));
        }
        await this.ctx.storage.setAlarm(this.now() + 6 * 3600 * 1000);
    }

    // HMAC(today's random salt, ip), so the limits never keep an IP address (the salt goes after two days).
    async ipKey(ip) {
        const day = new Date(this.now()).toISOString().slice(0, 10);
        let salt = await this.getLive(`salt:${day}`);
        if (!salt) {
            salt = { v: hex(crypto.getRandomValues(new Uint8Array(32))), until: this.nowS() + 2 * 86400 };
            await this.ctx.storage.put(`salt:${day}`, salt);
        }
        const key = await crypto.subtle.importKey("raw", unhex(salt.v), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
        return hex(new Uint8Array(await crypto.subtle.sign("HMAC", key, new TextEncoder().encode(ip || "none")))).slice(0, 32);
    }
    // Counts one hit on `name:key`; true when it is over the limit.
    async over(name, key) {
        const [max, window] = LIMITS[name];
        const k = `r:${name}:${key}`;
        const v = (await this.getLive(k)) || { n: 0, until: this.nowS() + window };
        v.n += 1;
        await this.ctx.storage.put(k, v);
        return v.n > max;
    }
    async count(what) {
        const hour = Math.floor(this.nowS() / 3600);
        const k = `m:${hour}`;
        const v = (await this.ctx.storage.get(k)) || { until: (hour + 24 * 30) * 3600 };
        v[what] = (v[what] || 0) + 1;
        await this.ctx.storage.put(k, v);
    }
    async ipLimited(ipk) {
        if (await this.getLive(`b:${ipk}`)) return true;
        const a = await this.over("ipMinute", ipk);
        const b = await this.over("ipDay", ipk);
        return a || b;
    }
    async noteFailure(ipk) {
        if (await this.over("failHour", ipk)) await this.ctx.storage.put(`b:${ipk}`, { until: this.nowS() + FAIL_BLOCK_S });
    }

    async fetch(request) {
        await this.ensureAlarm();
        const path = new URL(request.url).pathname;
        if (request.method === "GET" && path === "/v1/apk/file") return this.apkFileRoute(request);
        if (request.method !== "POST") return text(405);
        if (path === "/v1/token") return this.tokenRoute(request);
        if (path === "/v1/devices/remove") return this.removeRoute(request);
        if (path === "/v1/report") return this.reportRoute(request);
        if (path === "/v1/enrol") return this.enrolRoute(request);
        if (path === "/v1/apk") return this.apkRoute(request);
        return text(404);
    }

    async signingKey() {
        if (!this.key) {
            const pkcs8 = fromBase64url(this.env.SIGNING_KEY.trim());
            this.key = await crypto.subtle.importKey("pkcs8", pkcs8, { name: "Ed25519" }, false, ["sign"]);
        }
        return this.key;
    }
    async answer(kind, { sub, installHash, flags = 0, exp }) {
        const iat = this.nowS();
        const bytes = await token.sign(token.payload({
            kid: Number(this.env.SIGNING_KID || 1), kind, flags, sub, installHash, iat, exp: exp ?? iat,
        }), await this.signingKey());
        return token.base64url(bytes);
    }

    // A device's request (token and sign-out): the fields, its key and its signature. null when malformed.
    deviceRequest(raw, extra = []) {
        let body;
        try {
            body = raw ? JSON.parse(raw) : null;
        } catch {
            return null;
        }
        if (!body || typeof body !== "object" || Array.isArray(body)) return null;
        const allowed = ["code", "install_hash", "app_version", "device_key", "device_name", "ts", "sig", ...extra];
        if (Object.keys(body).some((k) => !allowed.includes(k))) return null;
        const code = normalizeCode(body.code);
        const install = typeof body.install_hash === "string" && HEX64.test(body.install_hash) ? body.install_hash : null;
        const { app_version: version, device_key: key, device_name: name = "", ts, sig } = body;
        if (!code || !install || (version !== undefined && (typeof version !== "string" || !VERSION.test(version))) ||
            typeof key !== "string" || key.length > 200 || !B64.test(key) || typeof sig !== "string" || sig.length > 120 ||
            !B64.test(sig) || typeof name !== "string" || !DEVICE_NAME.test(name) || !Number.isInteger(ts))
            return null;
        return { code, install, key, name, ts, sig, body };
    }

    async tokenRoute(request) {
        const started = this.now();
        const pad = async (res) => {
            const wait = MIN_TOKEN_MS - (this.now() - started);
            if (wait > 0 && !this.env.NO_PAD) await sleep(wait);
            return res;
        };
        const ipk = await this.ipKey(request.headers.get("CF-Connecting-IP"));
        if (await this.ipLimited(ipk)) return this.count("limited").then(() => pad(text(429)));
        const r = this.deviceRequest(await readBody(request, MAX_BODY));
        if (!r) return pad(text(400));
        const { code, install } = r;
        const codeHash = await sha256Hex(code);
        const a = await this.over("codeDay", codeHash);
        const b = await this.over("installMinute", install);
        if (a || b) return this.count("limited").then(() => pad(text(429)));
        const now = this.nowS();
        if (Math.abs(now - r.ts) > TS_SKEW_S) return pad(text(400));

        const installHash = unhex(install);
        // A refusal for a known code (after the device proved its key) carries the member's opaque id: the app applies it only
        // to a pass with the same id. An unknown code's refusal carries zeros: the app applies it only when it holds no pass,
        // so a replayed unknown-code refusal can never lock a member out.
        const refuse = async (sub = new Uint8Array(16)) => {
            await this.count("refused");
            return pad(text(200, await this.answer(token.KIND_REVOKED, { sub, installHash }), { "Content-Type": "text/plain" }));
        };
        let rec = await this.ctx.storage.get(`c:${codeHash}`);
        if (!rec) {
            await this.noteFailure(ipk);
            return refuse();
        }
        // The device proves it holds its key: the one it registered with, or (a new device) the one it brings.
        let known = rec.installs.find((i) => i.h === install);
        const key = known ? known.k : r.key; // (the key this request proves it holds)
        if (!(await deviceSigned(key, r.sig, "token", install, r.ts))) return pad(text(403));
        if (rec.removed.includes(install)) return refuse(unhex(rec.sub));
        // KEEPER off (anything but "1"): nothing is counted and every answer is the membership's alone. On: both at once, so
        // the count adds no time to a member's answer and, failing, changes nothing about the membership.
        const counting = this.env.KEEPER === "1" && keeperStatus(this.env, rec.cus, this.fetchImpl, this.env.KEEPER_TIMEOUT_MS);
        let status;
        try {
            status = await stripeStatus(this.env, rec.cus, this.fetchImpl, now);
        } catch {
            return pad(text(503));
        }
        let owned = await counting; // true, false or null (couldn't be read)
        if (owned === "denied") {
            await this.count("keeper_denied");
            owned = null;
        }
        const memberUntil = status.active ? token.grantExp({ iat: now, renewing: status.renewing, pastDue: status.pastDue, periodEnd: status.periodEnd }) : 0;
        const member = memberUntil > now;
        if (!member) {
            if (owned === null) return pad(text(503)); // (never a refusal we can't back: it would end what they own)
            if (!owned) return refuse(unhex(rec.sub));
        }
        // Read again: other requests for this code ran while Stripe was asked, and the device list must keep theirs (the
        // limit holds only if nothing but storage happens between this read and the write below).
        const sub = unhex(rec.sub);
        rec = await this.ctx.storage.get(`c:${codeHash}`);
        if (!rec || rec.removed.includes(install)) return refuse(sub); // (code replaced or device signed out meanwhile)
        known = rec.installs.find((i) => i.h === install);
        if (known && known.k !== key) return pad(text(403)); // (a parallel first request registered it with another key)
        if (known) {
            known.t = now;
            if (r.name) known.n = r.name;
        } else if (rec.installs.length >= MAX_INSTALLS) {
            // A 4th device: nobody is signed out, the member picks one (409, unsigned: it can only show a list, never lock).
            const day = new Date(this.now()).toISOString().slice(0, 10);
            const k = `o:${day}:${rec.cus}`;
            const v = (await this.ctx.storage.get(k)) || { n: 0, until: now + OVER_LIMIT_KEEP_S };
            v.n += 1;
            await this.ctx.storage.put(k, v);
            await this.count("full");
            const devices = rec.installs.map((i) => ({ id: i.h.slice(0, 12), name: i.n || "", last_seen: i.t - (i.t % 86400) }));
            return pad(text(409, JSON.stringify({ devices }), { "Content-Type": "application/json" }));
        } else {
            rec.installs.push({ h: install, t: now, k: r.key, n: r.name });
        }
        await this.ctx.storage.put(`c:${codeHash}`, rec);
        await this.count("granted");
        const answer = member
            ? await this.answer(token.KIND_GRANT, { sub: unhex(rec.sub), installHash, exp: memberUntil, flags:
                (status.renewing ? token.FLAG_RENEWING : 0) | (status.pastDue ? token.FLAG_PAST_DUE : 0) |
                (owned === null ? token.FLAG_OWN_UNCHECKED : owned ? token.FLAG_OWNED : 0) })
            : await this.answer(token.KIND_OWN, { sub: unhex(rec.sub), installHash, exp: now + token.MAX_OWN_LIFETIME });
        return pad(text(200, answer, { "Content-Type": "text/plain" }));
    }

    // "Sign out" one of the member's devices from a new one (the 409's list): the code and the new device's signature over
    // the device id. The signed-out device gets the refusal at its next check (it can sign in again later, as a new one).
    async removeRoute(request) {
        const ipk = await this.ipKey(request.headers.get("CF-Connecting-IP"));
        if (await this.ipLimited(ipk)) return text(429);
        const raw = await readBody(request, MAX_BODY);
        let remove = null;
        try {
            remove = JSON.parse(raw || "null")?.remove;
        } catch {}
        if (typeof remove !== "string" || !DEVICE_ID.test(remove)) return text(400);
        const r = this.deviceRequest(raw, ["remove"]);
        if (!r || Math.abs(this.nowS() - r.ts) > TS_SKEW_S) return text(400);
        const codeHash = await sha256Hex(r.code);
        if (await this.over("removeCodeDay", codeHash)) return text(429);
        const rec = await this.ctx.storage.get(`c:${codeHash}`);
        if (!rec) {
            await this.noteFailure(ipk);
            return text(404);
        }
        if (!(await deviceSigned(r.key, r.sig, `remove:${remove}`, r.install, r.ts))) return text(403);
        const gone = rec.installs.filter((i) => i.h.startsWith(remove));
        if (gone.length !== 1) return text(404);
        rec.installs = rec.installs.filter((i) => i !== gone[0]);
        rec.removed = [gone[0].h, ...rec.removed.filter((h) => h !== gone[0].h && h !== r.install)].slice(0, MAX_REMOVED);
        await this.ctx.storage.put(`c:${codeHash}`, rec);
        await this.ctx.storage.delete(`r:installMinute:${r.install}`); // (the new device asks again at once: not "too many tries")
        return text(200, '{"ok":true}', { "Content-Type": "application/json" });
    }

    // The weekly private report (the onboarding tool's abuse-report.py): per customer, 4th-device attempts in the last 7 days.
    // Signed like an enrol (op "report"); counts only, flags only.
    async reportRoute(request) {
        const p = await this.signedOp(request, ["report"]);
        if (p instanceof Response) return p;
        const since = new Date(this.now() - 7 * 86400 * 1000).toISOString().slice(0, 10);
        const over = {};
        for (const [k, v] of await this.ctx.storage.list({ prefix: "o:" })) {
            const [, day, cus] = k.split(":");
            if (day >= since && v.until > this.nowS()) over[cus] = (over[cus] || 0) + v.n;
        }
        // Requests whose paid-invoice count was refused to the key (KEEPER on without the permission), only when there are any.
        let denied = 0;
        for (const [k, v] of await this.ctx.storage.list({ prefix: "m:" }))
            if (Number(k.slice(2)) * 3600 >= this.nowS() - 7 * 86400) denied += v.keeper_denied || 0;
        return text(200, JSON.stringify({ since, over_limit: over, ...(denied && { keeper_denied: denied }) }), { "Content-Type": "application/json" });
    }

    // A request from the onboarding tool: Ed25519 over ENROL_DOMAIN || payload under the enrol key (its private half is the
    // owner's, on the onboarding machine), fresh (+-5 min), its nonce used once, `op` one of `ops`. The payload, or the
    // Response to answer with.
    async signedOp(request, ops) {
        const ipk = await this.ipKey(request.headers.get("CF-Connecting-IP"));
        if (await this.ipLimited(ipk)) return text(429);
        const raw = await readBody(request, MAX_BODY);
        let outer;
        try {
            outer = JSON.parse(raw || "null");
        } catch {
            outer = null;
        }
        if (!outer || typeof outer.payload !== "string" || typeof outer.sig !== "string" || outer.payload.length > 700 || outer.sig.length > 100)
            return text(400);
        let payload, sig;
        try {
            payload = fromBase64url(outer.payload);
            sig = fromBase64url(outer.sig);
        } catch {
            return text(400);
        }
        const msg = new Uint8Array(ENROL_DOMAIN.length + payload.length);
        msg.set(ENROL_DOMAIN, 0);
        msg.set(payload, ENROL_DOMAIN.length);
        const pub = await crypto.subtle.importKey("raw", unhex(this.env.ENROL_PUBLIC_KEY), { name: "Ed25519" }, false, ["verify"]);
        if (sig.length !== 64 || !(await crypto.subtle.verify("Ed25519", pub, sig, msg))) {
            await this.noteFailure(ipk);
            return text(403);
        }
        let p;
        try {
            p = JSON.parse(new TextDecoder().decode(payload));
        } catch {
            return text(400);
        }
        if (!p || !ops.includes(p.op) || !Number.isInteger(p.ts) || !HEX32.test(p.nonce || "")) return text(400);
        const now = this.nowS();
        if (Math.abs(now - p.ts) > ENROL_SKEW_S) return text(403);
        if (await this.getLive(`n:${p.nonce}`)) return text(403);
        await this.ctx.storage.put(`n:${p.nonce}`, { until: now + NONCE_TTL_S });
        return p;
    }

    // The onboarding tool registers or replaces a customer's code: one code per customer, so a new one replaces the old
    // (which is then refused). A stolen enrol key can only swap a real member's code, never mint more.
    async enrolRoute(request) {
        const p = await this.signedOp(request, ["enrol", "rotate"]);
        if (p instanceof Response) return p;
        if (!HEX64.test(p.code_hash || "") || !CUSTOMER.test(p.customer || "")) return text(400);
        const taken = await this.ctx.storage.get(`c:${p.code_hash}`);
        if (taken && taken.cus !== p.customer) return text(409);
        const cust = (await this.ctx.storage.get(`u:${p.customer}`)) || { sub: hex(crypto.getRandomValues(new Uint8Array(16))) };
        if (cust.code && cust.code !== p.code_hash) await this.ctx.storage.delete(`c:${cust.code}`);
        cust.code = p.code_hash;
        await this.ctx.storage.put(`u:${p.customer}`, cust);
        if (!taken) await this.ctx.storage.put(`c:${p.code_hash}`, { cus: p.customer, sub: cust.sub, installs: [], removed: [] });
        return text(200, '{"ok":true}', { "Content-Type": "application/json" });
    }

    // The members page's download: an HTML form posts the code; an active member is sent on to GitHub's signed, short-lived
    // URL for the APK on the latest members' release (fixed repository, fixed asset name: nothing in the request picks them).
    // The download link's signature: HMAC-SHA256 under a key derived from the signing key (no extra secret), over its end time.
    async apkLinkSig(exp) {
        if (!this.linkKey) {
            const material = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(`sculptforge-apk-link-v1\0${this.env.SIGNING_KEY.trim()}`));
            this.linkKey = await crypto.subtle.importKey("raw", material, { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
        }
        const mac = new Uint8Array(await crypto.subtle.sign("HMAC", this.linkKey, new TextEncoder().encode(`apk\n${exp}`)));
        return token.base64url(mac);
    }

    // GET /v1/apk/file?e=&s=: the APK from R2, for a link /v1/apk handed out in the last APK_LINK_S seconds (streamed from the
    // bucket binding: no CPU of ours, no egress). Anything else: 403, nothing about why.
    async apkFileRoute(request) {
        const ipk = await this.ipKey(request.headers.get("CF-Connecting-IP"));
        if (await this.ipLimited(ipk)) return text(429);
        const q = new URL(request.url).searchParams;
        const e = q.get("e") || "", sig = q.get("s") || "";
        const exp = /^\d{1,12}$/.test(e) ? Number(e) : 0;
        const now = this.nowS();
        if (!this.env.APKS || exp <= now || exp > now + APK_LINK_S || sig.length !== 43) return text(403);
        const want = await this.apkLinkSig(exp);
        let diff = 0;
        for (let i = 0; i < want.length; ++i) diff |= want.charCodeAt(i) ^ sig.charCodeAt(i); // (constant time)
        if (diff !== 0) return text(403);
        const obj = await this.env.APKS.get(APK_OBJECT);
        if (!obj) return text(404);
        const version = /^\d+\.\d+\.\d+$/.test(obj.customMetadata?.version || "") ? obj.customMetadata.version : "latest";
        return new Response(obj.body, { status: 200, headers: {
            "Content-Type": "application/vnd.android.package-archive", "Content-Length": String(obj.size),
            "Content-Disposition": `attachment; filename="SculptForge-${version}-android-arm64-v8a.apk"`,
            "Cache-Control": "no-store", "Referrer-Policy": "no-referrer", "X-Content-Type-Options": "nosniff" } });
    }

    async apkRoute(request) {
        const page = this.env.APK_PAGE;
        const back = (e) => text(303, "", { Location: `${page}?e=${e}`, "Referrer-Policy": "no-referrer" });
        const origins = (this.env.ALLOWED_ORIGINS || "").split(",").map((s) => s.trim()).filter(Boolean);
        if (!origins.includes(request.headers.get("Origin") || "")) return text(403);
        const ipk = await this.ipKey(request.headers.get("CF-Connecting-IP"));
        if (await this.ipLimited(ipk)) return back("busy");
        const raw = await readBody(request, MAX_BODY);
        const code = raw === null ? null : normalizeCode(new URLSearchParams(raw).get("code") || "");
        if (!code) return back("code");
        const codeHash = await sha256Hex(code);
        if (await this.over("apkCodeDay", codeHash)) return back("busy");
        const rec = await this.ctx.storage.get(`c:${codeHash}`);
        if (!rec) {
            await this.noteFailure(ipk);
            return back("code");
        }
        let status;
        try {
            status = await stripeStatus(this.env, rec.cus, this.fetchImpl, this.nowS());
        } catch {
            return back("down");
        }
        if (!status.active) return back("code");
        if (this.env.APKS) { // the members' APK in R2: a link to /v1/apk/file, signed and good for APK_LINK_S
            const head = await this.env.APKS.head(APK_OBJECT);
            if (!head) return back("none");
            const exp = this.nowS() + APK_LINK_S;
            await this.count("apk");
            return text(303, "", { Location: `/v1/apk/file?e=${exp}&s=${await this.apkLinkSig(exp)}`, "Referrer-Policy": "no-referrer" });
        }
        const gh = { Authorization: `Bearer ${this.env.GITHUB_TOKEN}`, "User-Agent": "sculptforge-member-worker", "X-GitHub-Api-Version": "2022-11-28" };
        try {
            const res = await this.fetchImpl(`https://api.github.com/repos/${this.env.APK_REPO}/releases?per_page=20`, { headers: { ...gh, Accept: "application/vnd.github+json" } });
            if (!res.ok) return back("down");
            const releases = await res.json();
            let asset = null;
            for (const r of releases) {
                if (r.draft || r.prerelease) continue;
                asset = (r.assets || []).find((a) => APK_ASSET.test(a.name));
                if (asset) break;
            }
            if (!asset || !Number.isInteger(asset.id)) return back("none");
            const dl = await this.fetchImpl(`https://api.github.com/repos/${this.env.APK_REPO}/releases/assets/${asset.id}`, {
                headers: { ...gh, Accept: "application/octet-stream" }, redirect: "manual",
            });
            const to = dl.headers.get("Location");
            if (dl.status < 300 || dl.status > 399 || !to || !to.startsWith("https://")) return back("down");
            await this.count("apk");
            return text(303, "", { Location: to, "Referrer-Policy": "no-referrer" });
        } catch {
            return back("down");
        }
    }
}

export default {
    async fetch(request, env) {
        const stub = env.ISSUER.get(env.ISSUER.idFromName("members"));
        return stub.fetch(request);
    },
};
