// SculptForge member sign-in service (Cloudflare Worker). Design: docs/design/member-signin.md. Three routes:
//
//   POST /v1/token  {"code","install_hash","app_version","device_key","device_name","ts","sig"}  (JSON, 1 KB max)
//        -> 200 text/plain: a signed member token (src/token.js), a grant, "the app is yours" or a refusal, for that install;
//           409 {"devices":[{id,name,last_seen}]}: the membership is at the device limit (MAX_DEVICES, 2 by default), sign
//           one out first; 423: this member's code was used on MAX_NEW_DEVICES new devices in 90 days, no new one signs in now
//   POST /v1/devices/remove  the same fields + "remove" (a device id from the 409): signs that device out
//   POST /v1/report {"payload","sig"}  (the onboarding tool, weekly): attempts past the device limit and sign-outs per customer, 7 days;
//        op "yearly": records who has paid for a year, a batch at a time (a dry run unless "apply" is true); counts only;
//        ops "due", "told", "codes", "signins", "end": one-time codes (below)
//   POST /v1/enrol  {"payload","sig"}  (the onboarding tool registers a member's code: a signed, fresh, one-time request)
//        -> 200 {"ok":true}; op "next": one more code, every device and every code still good stays
//   POST /v1/apk    form field "code"  (the members page of the website)
//        -> 303 to a 5-minute signed link of ours (GET /v1/apk/file, the APK from R2: binding APKS), or without R2 to
//           GitHub's short-lived download URL on the latest members' release; or back to the page with ?e=
//
// One-time codes (ONE_TIME = "1"): a code opens ONE new device, within CODE_LIFE_S; a device signed in goes on with the code it
// holds. A used or expired code on a new device is an unknown code in answer, time and limits, and the member is put on the
// list the onboarding tool reads (op "due"): it makes a new code and mails it to the address on record. No answer to an app
// ever says so. A code from before (no `end`) opens one more device in OLD_CODE_LIFE_S and can't sign anybody out.
//
// Every refusal of a code (unknown, inactive, replaced, device signed out) is the same signed refusal after the same
// minimum time (a known code's also carries the member's opaque id: that is what ends a pass). Errors on our side (Stripe
// or GitHub down) are 503, which the app treats as offline. Nothing is logged: no code, hash, install, token, Stripe id or IP; the only record is hourly counts. Rate-limit keys are HMAC(daily salt,
// IP), and the salts go after two days. State lives in one Durable Object (strongly consistent), not KV.
import * as token from "./token.js";

export const MAX_BODY = 1024;
export const MIN_TOKEN_MS = 600;          // every /v1/token answer takes at least this long (same timing for every refusal)
export const MAX_INSTALLS = 2;            // the device limit when MAX_DEVICES (wrangler.toml) is missing or bad
// New devices per member (the customer, so a new code doesn't start the count again) over a rolling NEW_DEVICES_S. Past it
// no new device signs in; those signed in go on. It bounds what signing out and in again can pass around.
export const MAX_NEW_DEVICES = 6;
export const NEW_DEVICES_S = 90 * 86400;
export const MAX_REMOVED = 32;            // signed-out devices remembered per code (they get the refusal)
export const MAX_REPLACED = 8;            // replaced codes remembered per member (they get the refusal with the member's id)
export const REPLACED_KEEP_S = 100 * 86400; // ...this long: everything made with one has run out by then (token.OWN_LIFETIME)
export const CODE_LIFE_S = 7 * 86400;     // one-time codes: how long a new one opens a device
export const OLD_CODE_LIFE_S = 30 * 86400; // ...and one from before them, from the moment ONE_TIME was first "1"
export const MAIL_GAP_S = 86400;          // ...a member is mailed one code in this time, while the last one is unused
export const MAIL_MAX = 5;                // ...and at most this many in MAIL_WINDOW_S
export const MAIL_WINDOW_S = 30 * 86400;
export const WANTED_KEEP_S = 14 * 86400;  // ...a request for one that nobody answered is dropped after this
export const MAX_CODES = 16;              // codes remembered per member (used up and expired ones too: typing one brings a new one)
export const MAX_NOTICES = 8;             // sign-ins the member hasn't been told about yet
export const CHARGE_SLACK_S = 300;        // a period's first charge may be stamped this far before the period starts
export const TS_SKEW_S = 600;             // a device's signed request time may be this far off
export const OVER_LIMIT_KEEP_S = 8 * 86400; // per-day counts (over the device limit, sign-outs), for the weekly private report
export const ENROL_SKEW_S = 300;
export const NONCE_TTL_S = 900;          // (longer than the whole +-ENROL_SKEW_S window)
export const LIMITS = {
    ipMinute: [10, 60], ipDay: [100, 86400], codeDay: [30, 86400], installMinute: [1, 60],
    failHour: [10, 3600], apkCodeDay: [5, 86400], removeCodeDay: [10, 86400],
    enrolDay: [200, 86400], linkFetch: [20, 86400],
};
// More than failHour wrong codes from one address in an hour: it waits this long, and again after each further one. A code is
// 128 random bits, so this only keeps noise down: it may be short, and it never meets a code that exists (Issuer.known).
export const FAIL_BLOCK_S = 900;
export const APK_OBJECT = "android/SculptForge-android-arm64-v8a.apk"; // (the release uploads the members' APK here, metadata version)
export const APK_LINK_S = 300;
// "Yearly members keep the app" (yearlyPayments, Issuer.ownsApp).
export const YEARLY_STRIPE_VERSION = "2025-02-24.acacia"; // (these requests only: invoice.charge and line.price)
export const YEARLY_MAX_PAGES = 5;      // of 100 invoices; more and no answer yet = unreadable
export const YEARLY_TIMEOUT_MS = 4000;  // for all its requests together (the app gives a request 10 s)
export const YEARLY_PRICE_ID = /^(price|prod)_[A-Za-z0-9]{4,64}$/;
export const YEARLY_BATCH = 10;         // members per op "yearly" (a Worker may make 50 requests per call)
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

// The device limit per membership: MAX_DEVICES, an integer 1-10 (MAX_INSTALLS when missing or anything else). A new device
// at or over it gets the list to sign one out (409); devices already signed in all stay, also above a lowered limit.
export function deviceLimit(env) {
    const v = String(env.MAX_DEVICES);
    return /^([1-9]|10)$/.test(v) ? Number(v) : MAX_INSTALLS;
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
        const periodStart = s.current_period_start ?? Math.max(0, ...items.map((i) => i.current_period_start || 0));
        if (s.cancel_at) periodEnd = Math.min(periodEnd, s.cancel_at);
        const renewing = !s.cancel_at_period_end && !s.cancel_at;
        let c = null;
        if ((s.status === "active" || s.status === "trialing") && periodEnd > now) c = { active: true, renewing, pastDue: false, periodStart, periodEnd };
        else if (s.status === "past_due" && periodEnd + token.PAST_DUE_EXTRA > now) c = { active: true, renewing, pastDue: true, periodStart, periodEnd };
        if (c && (!best || (best.pastDue && !c.pastDue) || (best.pastDue === c.pastDue && c.periodEnd > best.periodEnd))) best = c;
    }
    if (!best) return { active: false };
    // A refund or a dispute ends it too: on the latest charge, or on any charge of the current period (a later charge must
    // not hide it). One from before the current period with a charge since is finished business.
    const cres = await fetchImpl("https://api.stripe.com/v1/charges?" + new URLSearchParams({ customer, limit: "10" }),
        { headers: { Authorization: `Bearer ${env.STRIPE_KEY}` } });
    if (!cres.ok) throw new Error(`stripe ${cres.status}`);
    const charges = (await cres.json()).data || []; // (newest first)
    const since = best.periodStart ? best.periodStart - CHARGE_SLACK_S : Infinity;
    const returned = (c) => c.refunded || c.amount_refunded > 0 || c.disputed;
    if (charges.some((c, i) => (i === 0 || c.created >= since) && returned(c))) return { active: false };
    return best;
}

// The prices and products that are the yearly membership: YEARLY_PRICES (a secret: price_... and prod_... ids, comma
// separated). Empty or with anything else in it: null, and nobody's year can be read.
export function yearlyPrices(env) {
    const ids = String(env.YEARLY_PRICES ?? "").split(",").map((x) => x.trim()).filter(Boolean);
    return ids.length && ids.every((x) => YEARLY_PRICE_ID.test(x)) ? new Set(ids) : null;
}

const sum = (list) => (list || []).reduce((n, x) => n + (x.amount || 0), 0);
const discountOn = (o) => !!(o.discount || o.discounts?.length || sum(o.discount_amounts) > 0 || sum(o.total_discount_amounts) > 0);

// The money that came in for a Stripe invoice and stayed: { cash, clean }, or null when none did (a free trial, $0, marked
// paid by hand, a failed or test payment). `returned`: any refund or credit note after it, in part too.
function moneyFor(inv) {
    const charge = inv.charge;
    if (typeof charge === "string") throw new Error("charge not expanded");
    if (inv.status !== "paid" || inv.paid_out_of_band || !charge) return null;
    if (charge.status !== "succeeded" || !charge.captured || !charge.livemode || charge.currency !== inv.currency) return null;
    const cash = Math.min(inv.amount_paid, charge.amount_captured);
    if (!(cash > 0)) return null;
    const returned = !!charge.refunded || charge.amount_refunded > 0 || inv.post_payment_credit_notes_amount > 0;
    const discounted = discountOn(inv) || inv.lines.data.some(discountOn);
    // All of it money: nothing taken from the account's balance, a credit grant or a credit note before it was paid.
    const whole = cash >= inv.total && !(sum(inv.total_pretax_credit_amounts) > 0);
    return { cash, returned, discounted, whole, disputed: !!charge.disputed };
}

// The payment for a year of the membership, from a Stripe invoice, or null when it didn't pay for one (moneyFor, a monthly
// plan, another product, a proration, a one-off item): { pay: the charge's id, at, returned, disputed, less, credit }.
// `less`: money was paid, but not the plan's full price: a coupon or discount anywhere on it, account credit, a line below
// its price. It earns nothing (counted for the owner: op "yearly"). `credit`: the full price less this much for the unused
// time of an earlier plan (monthly to yearly), which has to have been paid itself (yearlyPayments).
export function yearlyPayment(inv, prices) {
    const money = moneyFor(inv);
    if (!money) return null;
    let year = 0, others = 0, credit = 0, below = false;
    for (const l of inv.lines.data) {
        const price = l.price, product = typeof price?.product === "string" ? price.product : price?.product?.id;
        if (l.type === "subscription" && !l.proration && price?.recurring?.interval === "year" && l.amount > 0 &&
            (prices.has(price.id) || prices.has(product))) {
            year += l.amount;
            if (l.currency !== inv.currency) below = true;
            if (price.currency === l.currency && Number.isInteger(price.unit_amount) && l.amount < price.unit_amount * (l.quantity ?? 1)) below = true;
        } else if (l.amount > 0) {
            others += l.amount;
        } else if (l.type === "subscription" && l.proration) {
            credit -= l.amount;
        }
    }
    if (!year || money.cash <= others) return null;
    const less = below || money.discounted || !money.whole || money.cash < year + others - credit;
    return { pay: inv.charge.id, at: inv.charge.created, returned: money.returned, disputed: money.disputed, less, credit };
}

// Every payment for a year this customer ever made, read from Stripe's own records (never from anything the app sends):
// { pays: [{ pay, at, good, less }], complete }. `good`: it earns the year: the full price in money, none of it returned, and
// no dispute but one that was won. null = couldn't be read (any error, no YEARLY_PRICES); "denied" = the key may not read it
// (401/403: counted, so it shows). It never throws and the membership never depends on it.
export async function yearlyPayments(env, customer, fetchImpl = fetch, timeoutMs = YEARLY_TIMEOUT_MS) {
    const prices = yearlyPrices(env);
    if (!prices || !CUSTOMER.test(customer)) return null;
    try {
        const headers = { Authorization: `Bearer ${env.STRIPE_KEY}`, "Stripe-Version": YEARLY_STRIPE_VERSION };
        const signal = AbortSignal.timeout(timeoutMs);
        const get = (path, query) => fetchImpl(`https://api.stripe.com/v1/${path}?${new URLSearchParams(query)}`, { headers, signal });
        const pays = [], paid = [];
        let after = null, complete = false, cut = false;
        for (let page = 0; page < YEARLY_MAX_PAGES && !complete; ++page) {
            const res = await get("invoices", { customer, status: "paid", limit: "100", "expand[]": "data.charge", ...(after && { starting_after: after }) });
            if (!res.ok) return res.status === 401 || res.status === 403 ? "denied" : null;
            const body = await res.json();
            for (const inv of body.data) {
                if (inv.lines.has_more) cut = true; // (lines we haven't seen could be the year)
                const m = moneyFor(inv);
                if (m && m.whole && !m.discounted && !m.returned && !m.disputed) paid.push({ at: inv.charge.created, cash: m.cash });
                const p = yearlyPayment(inv, prices);
                if (p) pays.push(p);
            }
            complete = !body.has_more;
            after = body.data.at(-1)?.id;
        }
        for (const p of pays) {
            // Credit for an earlier plan counts as money only when one earlier full-price payment, still kept, covers it.
            if (p.credit > 0 && !paid.some((e) => e.at < p.at && e.cash >= p.credit)) p.less = true;
            p.good = !p.less && !p.returned;
            if (!p.good || !p.disputed) continue;
            const res = await get("disputes", { charge: p.pay, limit: "10" });
            if (!res.ok) return res.status === 401 || res.status === 403 ? "denied" : null;
            const list = await res.json();
            p.good = !list.has_more && list.data.length > 0 && list.data.every((d) => d.status === "won" || d.status === "warning_closed");
        }
        return { pays: pays.map(({ pay, at, good, less, returned }) => ({ pay, at, good, less: less && !returned })), complete: complete && !cut };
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
        for (const prefix of ["r:", "n:", "b:", "salt:", "m:", "o:", "s:", "t:", "d:", "c:"]) { // (c: only replaced codes have an end)
            const all = await this.ctx.storage.list({ prefix });
            const gone = [...all].filter(([, v]) => v && v.until !== undefined && v.until <= now).map(([k]) => k);
            for (let i = 0; i < gone.length; i += 128) await this.ctx.storage.delete(gone.slice(i, i + 128));
        }
        for (const [k, v] of await this.ctx.storage.list({ prefix: "d:" })) { // (each device leaves the list after its own 90 days)
            const list = v.list.filter((d) => d.t > now - NEW_DEVICES_S);
            if (list.length < v.list.length) await this.ctx.storage.put(k, { ...v, list });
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
    // Per-day counts per member for the weekly report: add one, and sum the last days'.
    async bump(prefix, customer) {
        const k = `${prefix}${new Date(this.now()).toISOString().slice(0, 10)}:${customer}`;
        const v = (await this.ctx.storage.get(k)) || { n: 0, until: this.nowS() + OVER_LIMIT_KEEP_S };
        v.n += 1;
        await this.ctx.storage.put(k, v);
    }
    async tally(prefix, since) {
        const sums = {};
        for (const [k, v] of await this.ctx.storage.list({ prefix })) {
            const [, day, cus] = k.split(":");
            if (day >= since && v.until > this.nowS()) sums[cus] = (sums[cus] || 0) + v.n;
        }
        return sums;
    }
    // The record of a member's present code, or null: unknown, replaced and unreadable are one and the same. A known code has
    // its own limits (codeDay, installMinute, apkCodeDay, removeCodeDay) and is never held back by its address, which it may
    // share with somebody who mistypes or guesses.
    async known(codeHash) {
        const rec = codeHash ? await this.getLive(`c:${codeHash}`) : null;
        return rec && !rec.replaced ? rec : null;
    }
    oneTime() { return this.env.ONE_TIME === "1"; }
    // Every code of a member that isn't replaced: [[hash, record]], the present one last. The devices signed in are on the
    // record of the code each one holds; the limits count them all.
    async codesOf(customer) {
        const cust = await this.ctx.storage.get(`u:${customer}`);
        const out = [];
        for (const h of new Set([...(cust?.codes || []).filter((h) => h !== cust.code), ...(cust?.code ? [cust.code] : [])])) {
            const rec = await this.getLive(`c:${h}`);
            if (rec && !rec.replaced && rec.cus === customer) out.push([h, rec]);
        }
        return out;
    }
    // May this code open a new device now? One made before one-time codes has no `end`.
    async opens(rec) {
        if (!this.oneTime()) return true;
        if (rec.spent) return false;
        return this.nowS() < (rec.end ?? ((await this.ctx.storage.get("onetime"))?.since ?? this.nowS()) + OLD_CODE_LIFE_S);
    }
    isOld(rec) { return this.oneTime() && rec.end === undefined; }
    // What a code and a device are to each other: { rec, codes, home: [hash, record] this device is signed in on, opens }, or
    // null for a code that is unknown to this device: never made, replaced, or used up or expired and not this device's.
    async meet(codeHash, install) {
        const rec = await this.known(codeHash);
        if (!rec) return null;
        // (storage hands out copies: `rec` itself stands in the list, or what is changed through `home` is lost when `rec` is saved)
        const codes = (await this.codesOf(rec.cus)).map(([h, c]) => [h, h === codeHash ? rec : c]);
        const home = codes.find(([, c]) => c.installs.some((i) => i.h === install)) || null;
        const opens = await this.opens(rec);
        return home || opens || rec.removed.includes(install) ? { rec, codes, home, opens } : null;
    }
    // A member's own code was typed where it opens nothing (any more): they need a new one by mail. Quiet: the answer is an unknown code's.
    async wanted(codeHash) {
        const rec = this.oneTime() && (await this.known(codeHash));
        if (!rec) return;
        const key = `u:${rec.cus}`, cust = await this.ctx.storage.get(key);
        await this.count(rec.spent ? "code_used" : "code_expired");
        await this.bump("t:", rec.cus);
        if (cust && !this.wants(cust)) await this.ctx.storage.put(key, { ...cust, want: this.nowS() });
    }
    wants(cust) { return cust.want !== undefined && cust.want > this.nowS() - WANTED_KEEP_S; }
    mailed(cust) { return (cust.mailed || []).filter((t) => t > this.nowS() - MAIL_WINDOW_S); }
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
        if (this.oneTime() && !(await this.ctx.storage.get("onetime"))) await this.ctx.storage.put("onetime", { since: this.nowS() });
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

    // Is the app this customer's? true, false, null (couldn't be read), or undefined (KEEPER off: not looked at). One year paid in full earns it, also after the
    // membership (yearlyPayments), and it is worked out from Stripe's whole history each time, so there is no event to miss,
    // replay or get out of order: a refund, in part too, or a chargeback takes it away at the next check, unless another good
    // year remains. y:<customer> = { pay, at } (the payment's id and date, nothing else) only says who had it. It never
    // answers for Stripe: a "yes" is good for OWN_LIFETIME, and one made from the record would renew a returned payment.
    // KEEPER anything but "1": nothing new is read or written, and whoever is on record is "couldn't be read".
    async ownsApp(customer, opts) {
        return (await this.yearly(customer, opts)).owns;
    }
    async yearly(customer, { write = true } = {}) {
        const key = `y:${customer}`;
        const rec = await this.ctx.storage.get(key);
        if (this.env.KEEPER !== "1") return { owns: rec ? null : undefined };
        const seen = await yearlyPayments(this.env, customer, this.fetchImpl, this.env.YEARLY_TIMEOUT_MS);
        // (Counted apart: Stripe refused the key (yearly_denied), or the answer couldn't be read: a timeout, another error, an
        // empty or bad YEARLY_PRICES, a history cut short (yearly_unread). Either way the member's app says it hasn't been told yet.)
        if (seen === "denied") await this.count("yearly_denied");
        else if (!seen) await this.count("yearly_unread");
        if (!seen || seen === "denied") return { owns: null };
        const good = seen.pays.filter((p) => p.good).sort((a, b) => a.at - b.at || (a.pay < b.pay ? -1 : 1));
        if (good.length) {
            if (write && !good.some((p) => p.pay === rec?.pay)) await this.ctx.storage.put(key, { pay: good[0].pay, at: good[0].at });
            return { owns: true };
        }
        if (!seen.complete) {
            await this.count("yearly_unread");
            return { owns: null };
        }
        if (rec && write) await this.ctx.storage.delete(key);
        return { owns: false, less: seen.pays.some((p) => p.less) };
    }

    // The devices that signed in with this customer's codes for the first time in the last NEW_DEVICES_S: d:<customer> =
    // { list: [{ h: install hash, t }], until }.
    async newDevices(customer) {
        const list = (await this.getLive(`d:${customer}`))?.list || [];
        return list.filter((d) => d.t > this.nowS() - NEW_DEVICES_S);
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
        const r = this.deviceRequest(await readBody(request, MAX_BODY));
        const codeHash = r && (await sha256Hex(r.code));
        if (!(r && (await this.meet(codeHash, r.install))) && (await this.ipLimited(ipk))) return this.count("limited").then(() => pad(text(429)));
        if (!r) return pad(text(400));
        const { install } = r;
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
        let rec = await this.getLive(`c:${codeHash}`);
        // A replaced code (no devices, no sign-ins) is still the member's: its refusal carries their id, so a device holding a
        // pass made with it ends that pass now. Only for a request that proves a key, which is their own old device as a
        // rule: no mark against its IP, and it may ask again at once (with the new code). Otherwise it is an unknown code.
        if (rec?.replaced && (await deviceSigned(r.key, r.sig, "token", install, r.ts))) {
            await this.ctx.storage.delete(`r:installMinute:${install}`);
            return refuse(unhex(rec.sub));
        }
        const unknown = async () => {
            await this.wanted(codeHash);
            await this.noteFailure(ipk);
            return refuse();
        };
        let met = await this.meet(codeHash, install);
        if (!met) return unknown();
        rec = met.rec;
        const devicesOf = (codes) => codes.flatMap(([, c]) => c.installs);
        // A code from before one-time codes never gets the list of devices to sign out: whoever holds it may not be the member.
        // (Asked before Stripe is, so the answer takes no longer than an unknown code's.)
        const shut = (m) => !m.home && !m.rec.removed.includes(install) && this.isOld(m.rec) && devicesOf(m.codes).length >= deviceLimit(this.env);
        if (shut(met)) return unknown();
        // The device proves it holds its key: the one it registered with, or (a new device) the one it brings.
        const deviceKey = met.home?.[1].installs.find((i) => i.h === install).k ?? r.key;
        if (!(await deviceSigned(deviceKey, r.sig, "token", install, r.ts))) return pad(text(403));
        if (rec.removed.includes(install)) return refuse(unhex(rec.sub));
        const member = unhex(rec.sub);
        // Both at once, so the second adds no time to a member's answer and, failing, changes nothing about the membership.
        const owning = this.ownsApp(rec.cus);
        let status;
        try {
            status = await stripeStatus(this.env, rec.cus, this.fetchImpl, now);
        } catch {
            await owning;
            return pad(text(503));
        }
        const owned = await owning;
        const memberUntil = status.active ? token.grantExp({ iat: now, renewing: status.renewing, pastDue: status.pastDue, periodEnd: status.periodEnd }) : 0;
        if (memberUntil <= now && !owned) {
            if (owned === null) return pad(text(503)); // (neither a refusal nor a renewal we can't back: what the device holds runs on)
            return refuse(member);
        }
        // Other requests ran while Stripe was asked (a new code, a sign-out, another device): go on from the record as it is
        // now, so nothing they did is written over.
        rec = await this.getLive(`c:${codeHash}`);
        if (!rec || rec.replaced || rec.removed.includes(install)) return refuse(member);
        met = await this.meet(codeHash, install);
        if (!met || shut(met)) return unknown(); // (another device used the code up meanwhile)
        rec = met.rec;
        const known = met.home?.[1].installs.find((i) => i.h === install);
        const recent = await this.newDevices(rec.cus);
        const counted = !!known || recent.some((d) => d.h === install);
        if (known && known.k !== deviceKey) return pad(text(403)); // (the same install, first seen with another key meanwhile)
        if (known) {
            known.t = now;
            if (r.name) known.n = r.name;
            if (met.home[0] !== codeHash) { // (it holds another code of this member now: it stands on that one's record. No code is used up)
                const from = met.home[1];
                from.installs = from.installs.filter((i) => i !== known);
                await this.ctx.storage.put(`c:${met.home[0]}`, from);
                rec.installs.push(known);
            }
        } else if (!counted && recent.length >= MAX_NEW_DEVICES) {
            // One new device too many for this member in 90 days: it isn't signed in, nor asked to sign another out for nothing.
            await this.bump("o:", rec.cus);
            await this.count("new_devices");
            return pad(text(423));
        } else if (devicesOf(met.codes).length >= deviceLimit(this.env)) {
            // A new device past the device limit (MAX_DEVICES, 2 by default): nobody is signed out, the member picks one (409, unsigned: it can only show a list, never lock).
            await this.bump("o:", rec.cus);
            await this.count("full");
            const devices = devicesOf(met.codes).map((i) => ({ id: i.h.slice(0, 12), name: i.n || "", last_seen: i.t - (i.t % 86400) }));
            return pad(text(409, JSON.stringify({ devices }), { "Content-Type": "application/json" }));
        } else {
            rec.installs.push({ h: install, t: now, k: r.key, n: r.name });
            if (this.oneTime()) { // used up in the same write that lists the device: an answer lost on the way costs nothing
                rec.spent = now;
                const cust = await this.ctx.storage.get(`u:${rec.cus}`);
                const notices = [...(cust.notices || []), { n: r.name, t: now - (now % 86400) }].slice(-MAX_NOTICES);
                await this.ctx.storage.put(`u:${rec.cus}`, { ...cust, notices, ...(this.isOld(rec) && !this.wants(cust) && { want: now }) });
            }
            if (!counted) await this.ctx.storage.put(`d:${rec.cus}`, { list: [...recent, { h: install, t: now }], until: now + NEW_DEVICES_S });
        }
        await this.ctx.storage.put(`c:${codeHash}`, rec);
        await this.count("granted");
        const flags = (status.renewing ? token.FLAG_RENEWING : 0) | (status.pastDue ? token.FLAG_PAST_DUE : 0) |
            (owned === null ? token.FLAG_OWN_UNCHECKED : owned ? token.FLAG_OWNED : owned === false ? token.FLAG_NOT_OWNED : 0);
        const answer = memberUntil > now ? await this.answer(token.KIND_GRANT, { sub: member, installHash, flags, exp: memberUntil })
            : await this.answer(token.KIND_OWN, { sub: member, installHash, exp: now + token.OWN_LIFETIME });
        return pad(text(200, answer, { "Content-Type": "text/plain" }));
    }

    // "Sign out" one of the member's devices from a new one (the 409's list): the code and the new device's signature over
    // the device id. The signed-out device gets the refusal at its next check and can't sign others out (a reinstall makes it
    // a new device).
    async removeRoute(request) {
        const ipk = await this.ipKey(request.headers.get("CF-Connecting-IP"));
        const raw = await readBody(request, MAX_BODY);
        const r = this.deviceRequest(raw, ["remove"]);
        const codeHash = r && (await sha256Hex(r.code));
        let met = r && (await this.meet(codeHash, r.install));
        // A new device needs a code that opens one, and not one from before one-time codes.
        const may = (m) => !!m && !m.rec.removed.includes(r.install) && (!!m.home || !this.isOld(m.rec));
        if (!may(met) && !(met && !this.oneTime()) && (await this.ipLimited(ipk))) return text(429);
        let remove = null;
        try {
            remove = JSON.parse(raw || "null")?.remove;
        } catch {}
        if (typeof remove !== "string" || !DEVICE_ID.test(remove)) return text(400);
        if (!r || Math.abs(this.nowS() - r.ts) > TS_SKEW_S) return text(400);
        if (await this.over("removeCodeDay", codeHash)) return text(429);
        met = await this.meet(codeHash, r.install);
        if (!may(met)) { // (one answer for all: unknown, replaced, used up, signed out itself)
            await this.noteFailure(ipk);
            return text(404);
        }
        const own = met.home?.[1].installs.find((i) => i.h === r.install);
        if (!(await deviceSigned(own?.k ?? r.key, r.sig, `remove:${remove}`, r.install, r.ts))) return text(403);
        if (!(await this.signOut(met.rec.cus, remove))) return text(404);
        await this.ctx.storage.delete(`r:installMinute:${r.install}`); // (the new device asks again at once: not "too many tries")
        return text(200, '{"ok":true}', { "Content-Type": "application/json" });
    }

    // Takes the device with this id (the first 12 digits of its install hash) off the member's list: the refusal at its next check.
    async signOut(customer, id) {
        const at = (await this.codesOf(customer)).flatMap(([h, c]) => c.installs.filter((i) => i.h.startsWith(id)).map((i) => [h, c, i]));
        if (at.length !== 1) return false;
        const [h, rec, gone] = at[0];
        rec.installs = rec.installs.filter((i) => i !== gone);
        rec.removed = [gone.h, ...rec.removed.filter((x) => x !== gone.h)].slice(0, MAX_REMOVED);
        await this.ctx.storage.put(`c:${h}`, rec);
        await this.bump("s:", customer);
        return true;
    }

    // The weekly private report (the onboarding tool's abuse-report.py): per customer, attempts past the device limit and
    // sign-outs in the last 7 days. Signed like an enrol (op "report"); counts only, flags only.
    async reportRoute(request) {
        const p = await this.signedOp(request, ["report", "yearly", "due", "told", "codes", "signins", "end"]);
        if (p instanceof Response) return p;
        if (p.op === "yearly") return this.yearlyBatch(p);
        if (p.op !== "report") return this.codeOps(p);
        const since = new Date(this.now() - 7 * 86400 * 1000).toISOString().slice(0, 10);
        const report = { since, over_limit: await this.tally("o:", since), sign_outs: await this.tally("s:", since) };
        const used = await this.tally("t:", since); // (a used or expired code typed on a new device)
        if (Object.keys(used).length) report.used_codes = used;
        // (KEEPER on, but the Stripe key may not read invoices: only when it happened)
        let denied = 0, unread = 0;
        for (const [k, v] of await this.ctx.storage.list({ prefix: "m:" }))
            if (Number(k.slice(2)) * 3600 >= this.nowS() - 7 * 86400) denied += v.yearly_denied || 0, unread += v.yearly_unread || 0;
        if (denied) report.yearly_denied = denied;
        if (unread) report.yearly_unread = unread;
        return text(200, JSON.stringify(report), { "Content-Type": "application/json" });
    }

    // One-time codes, for the onboarding tool:
    //   due                      who is to be mailed: { due: [{ customer, code: a new code too, owned, devices: [{ name, day }] }], capped:
    //                            [customers who want one although they had MAIL_MAX already: a person looks] }
    //   told    customer, count  they were mailed about the first `count` devices (and, "drop": true, they get no code)
    //   codes                    counts only: { one_time, members, devices, old, good, used, expired }
    //   signins customer         their devices: { devices: [{ id, name, last_seen }] }
    //   end     customer, device signs that one out (every one, and every code: op "rotate")
    async codeOps(p) {
        const json = (o) => text(200, JSON.stringify(o), { "Content-Type": "application/json" });
        const day = (t) => t - (t % 86400);
        if (p.op === "due" || p.op === "codes") {
            const out = { one_time: this.oneTime(), members: 0, devices: 0, old: 0, good: 0, used: 0, expired: 0 }, due = [];
            const capped = [];
            for (const [k, cust] of await this.ctx.storage.list({ prefix: "u:" })) {
                const customer = k.slice(2);
                if (p.op === "due") {
                    if (!this.oneTime()) continue;
                    const sent = this.mailed(cust), full = sent.length >= MAIL_MAX;
                    // (The gap holds only while the last code made is still unused: a second device on the first evening gets its own at once.)
                    const waiting = sent.some((t) => t > this.nowS() - MAIL_GAP_S) && !(await this.known(cust.code))?.spent;
                    const code = this.wants(cust) && !full && !waiting;
                    if (this.wants(cust) && full) capped.push(customer);
                    const devices = (cust.notices || []).map((d) => ({ name: d.n || "", day: d.t }));
                    if ((code || devices.length) && due.length < 20) due.push({ customer, code, owned: !!(await this.ctx.storage.get(`y:${customer}`)), devices });
                    continue;
                }
                out.members += 1;
                for (const [, c] of await this.codesOf(customer)) {
                    out.devices += c.installs.length;
                    out[c.spent ? "used" : !(await this.opens(c)) ? "expired" : c.end === undefined ? "old" : "good"] += 1;
                }
            }
            return json(p.op === "due" ? { due, capped } : out);
        }
        const key = `u:${p.customer}`, cust = CUSTOMER.test(p.customer || "") ? await this.ctx.storage.get(key) : null;
        if (!cust) return text(400);
        if (p.op === "signins")
            return json({ devices: (await this.codesOf(p.customer)).flatMap(([, c]) => c.installs).map((i) => ({ id: i.h.slice(0, 12), name: i.n || "", last_seen: day(i.t) })) });
        if (p.op === "end") return DEVICE_ID.test(p.device || "") ? ((await this.signOut(p.customer, p.device)) ? json({ ok: true }) : text(404)) : text(400);
        if (!Number.isInteger(p.count) || p.count < 0) return text(400); // (told)
        const { want, ...rest } = cust;
        await this.ctx.storage.put(key, { ...rest, notices: (cust.notices || []).slice(p.count), ...(want !== undefined && p.drop !== true && { want }) });
        return json({ ok: true });
    }

    // Everyone with a code, past members included, YEARLY_BATCH at a time from number `from`: who has paid for a year. It
    // writes nothing unless `apply` is true, and answers with counts and the next `from` only. `discounted` (also in none or
    // removed): paid for a year, but less than its full price, so it earned nothing: the owner decides those. `prices`: how
    // many ids YEARLY_PRICES holds (0: every member is unreadable). (Not needed for anyone to get
    // what is theirs, the next sign-in or check does the same: it puts it on record before a payment history can go missing.)
    async yearlyBatch(p) {
        const from = p.from ?? 0;
        if (this.env.KEEPER !== "1") return text(409);
        if (!Number.isInteger(from) || from < 0) return text(400);
        const all = [...(await this.ctx.storage.list({ prefix: "u:" })).keys()].map((k) => k.slice(2));
        const out = { applied: p.apply === true, members: all.length, checked: 0, already: 0, earned: 0, removed: 0, none: 0, unreadable: 0, discounted: 0,
            prices: yearlyPrices(this.env)?.size || 0 };
        const batch = all.slice(from, from + YEARLY_BATCH);
        for (const customer of batch) {
            const had = !!(await this.ctx.storage.get(`y:${customer}`));
            const { owns, less } = await this.yearly(customer, { write: out.applied });
            out.checked += 1;
            out[owns === null ? "unreadable" : owns ? (had ? "already" : "earned") : had ? "removed" : "none"] += 1;
            if (less) out.discounted += 1;
        }
        out.next = from + batch.length < all.length ? from + batch.length : null;
        return text(200, JSON.stringify(out), { "Content-Type": "application/json" });
    }

    // A request from the onboarding tool: Ed25519 over ENROL_DOMAIN || payload under the enrol key (its private half is the
    // owner's, on the onboarding machine), fresh (+-5 min), its nonce used once, `op` one of `ops`. The payload, or the
    // Response to answer with.
    async signedOp(request, ops) {
        const ipk = await this.ipKey(request.headers.get("CF-Connecting-IP"));
        // Anything not good (malformed, badly signed, stale, repeated) counts against the address, like an unknown code. A good
        // request never meets the address's limits: a member's new code has to get through while our own address waits.
        const refuse = async (status) => {
            if (await this.ipLimited(ipk)) return text(429);
            await this.noteFailure(ipk);
            return text(status);
        };
        const raw = await readBody(request, MAX_BODY);
        let outer;
        try {
            outer = JSON.parse(raw || "null");
        } catch {
            outer = null;
        }
        if (!outer || typeof outer.payload !== "string" || typeof outer.sig !== "string" || outer.payload.length > 700 || outer.sig.length > 100)
            return refuse(400);
        let payload, sig;
        try {
            payload = fromBase64url(outer.payload);
            sig = fromBase64url(outer.sig);
        } catch {
            return refuse(400);
        }
        const msg = new Uint8Array(ENROL_DOMAIN.length + payload.length);
        msg.set(ENROL_DOMAIN, 0);
        msg.set(payload, ENROL_DOMAIN.length);
        const pub = await crypto.subtle.importKey("raw", unhex(this.env.ENROL_PUBLIC_KEY), { name: "Ed25519" }, false, ["verify"]);
        if (sig.length !== 64 || !(await crypto.subtle.verify("Ed25519", pub, sig, msg))) return refuse(403);
        let p;
        try {
            p = JSON.parse(new TextDecoder().decode(payload));
        } catch {
            return refuse(400);
        }
        if (!p || !ops.includes(p.op) || !Number.isInteger(p.ts) || !HEX32.test(p.nonce || "")) return refuse(400);
        const now = this.nowS();
        if (Math.abs(now - p.ts) > ENROL_SKEW_S) return refuse(403);
        if (await this.getLive(`n:${p.nonce}`)) return refuse(403);
        await this.ctx.storage.put(`n:${p.nonce}`, { until: now + NONCE_TTL_S });
        // The key's own bound, over all addresses: what a stolen enrol key could do in a day.
        if ((p.op === "enrol" || p.op === "rotate" || p.op === "next") && (await this.over("enrolDay", "all"))) return text(429);
        return p;
    }

    // The onboarding tool registers or replaces a customer's code: one code per customer, so a new one replaces the old
    // (which is then refused, and can't be registered again while it is on record as replaced). A stolen enrol key can only
    // swap a real member's code, or with "next" add one for a member of ours, never mint a member. "next" (one-time codes only)
    // replaces nothing: devices stay signed in, and a code mailed before and not used stays good, or somebody holding an old
    // code could keep a member out by asking for new ones.
    async enrolRoute(request) {
        const p = await this.signedOp(request, ["enrol", "rotate", "next"]);
        if (p instanceof Response) return p;
        if (!HEX64.test(p.code_hash || "") || !CUSTOMER.test(p.customer || "")) return text(400);
        const taken = await this.getLive(`c:${p.code_hash}`);
        if (taken && (taken.replaced || taken.cus !== p.customer)) return text(409);
        const cust = (await this.ctx.storage.get(`u:${p.customer}`)) || { sub: hex(crypto.getRandomValues(new Uint8Array(16))) };
        const next = p.op === "next";
        if (next && (!this.oneTime() || !cust.code)) return text(409);
        const codes = (await this.codesOf(p.customer)).filter(([h]) => h !== p.code_hash);
        let keep = codes.map(([h]) => h);
        if (next) { // the oldest that open nothing and hold no device make room
            for (const [h, c] of codes) {
                if (keep.length < MAX_CODES) break;
                if (c.installs.length || (await this.opens(c))) continue;
                keep = keep.filter((x) => x !== h);
                await this.ctx.storage.delete(`c:${h}`);
            }
        } else if (codes.length) { // only the old codes' hashes, the member's id and an end stay; those with a device are the last to be forgotten
            for (const h of keep) await this.ctx.storage.put(`c:${h}`, { sub: cust.sub, replaced: true, until: this.nowS() + REPLACED_KEEP_S });
            const held = [...codes].reverse().sort((x, y) => !!y[1].installs.length - !!x[1].installs.length).map(([h]) => h);
            cust.old = [...held, ...(cust.old || []).filter((h) => !held.includes(h) && h !== p.code_hash)];
            for (const h of cust.old.splice(MAX_REPLACED)) await this.ctx.storage.delete(`c:${h}`);
            keep = [];
        }
        cust.code = p.code_hash;
        const now = this.nowS();
        if (this.oneTime()) {
            cust.mailed = [...this.mailed(cust), now];
            delete cust.want;
        }
        if (keep.length || cust.codes) cust.codes = [...keep, p.code_hash];
        await this.ctx.storage.put(`u:${p.customer}`, cust);
        if (!taken) await this.ctx.storage.put(`c:${p.code_hash}`, { cus: p.customer, sub: cust.sub, installs: [], removed: [], ...(this.oneTime() && { end: now + CODE_LIFE_S }) });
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
        // (A good link was made for a member's code: its address doesn't matter. Everything else counts against the address.)
        const refuse = async () => text((await this.ipLimited(await this.ipKey(request.headers.get("CF-Connecting-IP")))) ? 429 : 403);
        const q = new URL(request.url).searchParams;
        const e = q.get("e") || "", sig = q.get("s") || "";
        const exp = /^\d{1,12}$/.test(e) ? Number(e) : 0;
        const now = this.nowS();
        if (!this.env.APKS || exp <= now || exp > now + APK_LINK_S || sig.length !== 43) return refuse();
        const want = await this.apkLinkSig(exp);
        let diff = 0;
        for (let i = 0; i < want.length; ++i) diff |= want.charCodeAt(i) ^ sig.charCodeAt(i); // (constant time)
        if (diff !== 0) return refuse();
        if (await this.over("linkFetch", String(exp))) return text(429); // (one end time, one signature: members of the same second share it)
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
        const raw = await readBody(request, MAX_BODY);
        const code = raw === null ? null : normalizeCode(new URLSearchParams(raw).get("code") || "");
        const codeHash = code && (await sha256Hex(code));
        const rec = await this.known(codeHash);
        if (!rec && (await this.ipLimited(ipk))) return back("wait"); // (too many wrong tries from this address)
        if (!code) return back("code");
        if (!rec) {
            await this.noteFailure(ipk);
            return back("code");
        }
        if (await this.over("apkCodeDay", codeHash)) return back("busy"); // (this code's downloads today)
        let status;
        try {
            status = await stripeStatus(this.env, rec.cus, this.fetchImpl, this.nowS());
            // The app is theirs: so is its download, after the membership too.
            if (!status.active) {
                const owned = await this.ownsApp(rec.cus);
                if (owned === null) return back("down");
                if (!owned) return back("code");
            }
        } catch {
            return back("down");
        }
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
