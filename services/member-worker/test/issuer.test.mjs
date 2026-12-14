// The member sign-in service (src/index.js) under plain Node: grants and their end dates, uniform signed refusals,
// installs, rate limits, the signed one-time enrol, the members' APK download, and what is (never) kept or logged.
import { test } from "node:test";
import assert from "node:assert/strict";
import { webcrypto } from "node:crypto";
import * as token from "../src/token.js";
import { normalizeCode, sha256Hex, MIN_TOKEN_MS, MAX_INSTALLS, KEEPER_MAX_PAGES, KEEPER_STRIPE_VERSION, derToRaw } from "../src/index.js";
import { fakeEnv, enrolBody, device, opBody } from "./fake-env.mjs";

const DAY = 86400;
const T = 1800000000;
const CODE = "7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1";
const CUS = "cus_TestMember01";
const IP = "203.0.113.7";
const hexOf = (n) => Buffer.from(webcrypto.getRandomValues(new Uint8Array(32))).toString("hex").slice(0, n);
const sub = (o = {}) => ({ status: "active", cancel_at_period_end: false, cancel_at: null, current_period_end: T + 20 * DAY, ...o });

function post(path, body, headers = {}) {
    return new Request(`https://member.sculptforge.app${path}`, { method: "POST", body, headers: { "CF-Connecting-IP": IP, ...headers } });
}
async function setup(opts = {}) {
    const env = await fakeEnv({ subs: { [CUS]: [sub()] }, ...opts });
    const res = await env.issuer.fetch(post("/v1/enrol", await enrolBody(env, { codeHash: await sha256Hex(normalizeCode(CODE)), customer: CUS })));
    assert.equal(res.status, 200);
    return env;
}
function deviceBody(env, { code = CODE, install = "a".repeat(64), route = "token", ts = Math.floor(env.clock / 1000), signer = install, name = "Pixel 10", extra = {} } = {}) {
    const d = device(install), s = device(signer);
    return JSON.stringify({ code, install_hash: install, app_version: "0.16.0", device_key: d.key, device_name: name, ts, sig: s.sign(route, ts), ...extra });
}
async function ask(env, { ip = IP, ...opts } = {}) {
    const res = await env.issuer.fetch(post("/v1/token", deviceBody(env, opts), { "CF-Connecting-IP": ip }));
    if (res.status === 409) return { status: 409, devices: (await res.json()).devices };
    if (res.status !== 200) return { status: res.status };
    const bytes = Buffer.from(await res.text(), "base64url");
    const payload = bytes.subarray(0, token.PAYLOAD_BYTES);
    const domain = new TextEncoder().encode("sculptforge-member-token-v1\0");
    const ok = await webcrypto.subtle.verify("Ed25519", env.signing.publicKey, bytes.subarray(token.PAYLOAD_BYTES), Buffer.concat([domain, payload]));
    const v = new DataView(payload.buffer, payload.byteOffset);
    return {
        status: 200, signed: ok, kind: payload[6], flags: payload[7], sub: Buffer.from(payload.subarray(8, 24)).toString("hex"),
        install: Buffer.from(payload.subarray(24, 56)).toString("hex"), iat: Number(v.getBigInt64(56, true)), exp: Number(v.getBigInt64(64, true)),
    };
}

test("an active renewing member gets a signed 14-day grant bound to the install", async () => {
    const env = await setup();
    const t = await ask(env);
    assert.equal(t.signed, true);
    assert.equal(t.kind, token.KIND_GRANT);
    assert.equal(t.flags, token.FLAG_RENEWING);
    assert.equal(t.install, "a".repeat(64));
    assert.equal(t.iat, T);
    assert.equal(t.exp, T + 14 * DAY);
    assert.notEqual(t.sub, "0".repeat(32));
    // The code is read as typed: case, dashes, spaces, O for 0.
    env.clock += 61000;
    const again = await ask(env, { code: CODE.toLowerCase().replace(/-/g, " ").replace("0", "O") });
    assert.equal(again.kind, token.KIND_GRANT);
    assert.equal(again.sub, t.sub);
});

test("cancelled ends at the period end, past due at period end + 3 days, ended gets a refusal", async () => {
    const env = await setup();
    env.subs[CUS] = [sub({ cancel_at_period_end: true, current_period_end: T + 5 * DAY })];
    let t = await ask(env);
    assert.equal(t.exp, T + 5 * DAY);
    assert.equal(t.flags, 0);
    env.clock += 61000;
    env.subs[CUS] = [sub({ status: "past_due", current_period_end: T - DAY })];
    t = await ask(env);
    assert.equal(t.exp, T - DAY + 3 * DAY);
    assert.equal(t.flags, token.FLAG_RENEWING | token.FLAG_PAST_DUE);
    env.clock += 61000;
    // Newer Stripe API: the period end on the subscription's items.
    env.subs[CUS] = [{ status: "active", cancel_at_period_end: false, items: { data: [{ current_period_end: T + 30 * DAY }] } }];
    t = await ask(env);
    assert.equal(t.kind, token.KIND_GRANT);
    for (const s of [sub({ status: "canceled" }), sub({ status: "unpaid" }), sub({ status: "incomplete_expired" }), sub({ current_period_end: T - 1 })]) {
        env.clock += 61000;
        env.subs[CUS] = [s];
        t = await ask(env);
        assert.equal(t.kind, token.KIND_REVOKED, JSON.stringify(s));
        assert.equal(t.signed, true);
    }
});

test("refusals are signed; an unknown code's carries no member id, a known code's carries the member's; Stripe down is 503", async () => {
    const env = await setup();
    const granted = await ask(env);
    env.clock += 61000;
    const unknown = await ask(env, { code: "AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA" });
    env.clock += 61000;
    env.subs[CUS] = [];
    const inactive = await ask(env);
    for (const r of [unknown, inactive]) {
        assert.equal(r.signed, true);
        assert.equal(r.kind, token.KIND_REVOKED);
        assert.equal(r.flags, 0);
        assert.equal(r.exp, r.iat);
    }
    assert.equal(unknown.sub, "0".repeat(32)); // (the app applies it only when it holds no pass)
    assert.equal(inactive.sub, granted.sub);   // (the app applies it only to this member's pass)
    env.clock += 61000;
    env.stripeDown = true;
    assert.equal((await ask(env)).status, 503);
});

test("every token answer takes at least the same minimum time", async () => {
    const env = await setup();
    delete env.NO_PAD;
    env.NOW = () => Date.now();
    env.issuer.now = env.NOW;
    for (const code of [CODE, "AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA"]) {
        const started = Date.now();
        await env.issuer.fetch(post("/v1/token", deviceBody(env, { code, install: hexOf(64).padEnd(64, "0") })));
        assert.ok(Date.now() - started >= MIN_TOKEN_MS - 5);
    }
});

test("malformed requests are 400 and never reach Stripe", async () => {
    const env = await setup();
    const good = JSON.parse(deviceBody(env));
    const bad = [
        "", "not json", "[]", JSON.stringify({ code: CODE }), JSON.stringify({ ...good, code: "short" }),
        JSON.stringify({ ...good, install_hash: "A".repeat(64) }), JSON.stringify({ ...good, app_version: "x y" }),
        JSON.stringify({ ...good, more: 1 }), JSON.stringify({ ...good, device_name: "x".repeat(41) }),
        JSON.stringify({ ...good, device_name: "Pixel\n10" }), JSON.stringify({ ...good, ts: "1" }), JSON.stringify({ ...good, sig: "%%" }),
        deviceBody(env, { ts: T - 601 }), "x".repeat(2000),
    ];
    for (const body of bad) {
        env.clock += 61000;
        const res = await env.issuer.fetch(post("/v1/token", body));
        assert.equal(res.status, 400, body.slice(0, 40));
    }
    assert.equal(env.calls.length, 0);
    assert.equal((await env.issuer.fetch(new Request("https://member.sculptforge.app/v1/token"))).status, 405);
    assert.equal((await env.issuer.fetch(post("/v1/other", "{}"))).status, 404);
});

test("three devices per membership: a 4th gets the list, signs one out, and that one is refused", async () => {
    const env = await setup();
    const installs = ["1", "2", "3", "4"].map((c) => c.repeat(64));
    for (const install of installs.slice(0, 3)) {
        env.clock += 61000;
        assert.equal((await ask(env, { install, name: `Tablet ${install[0]}` })).kind, token.KIND_GRANT);
    }
    env.clock += 61000;
    const full = await ask(env, { install: installs[3] });
    assert.equal(full.status, 409);
    assert.deepEqual(full.devices.map((d) => d.name), ["Tablet 1", "Tablet 2", "Tablet 3"]);
    assert.equal(full.devices[0].id, installs[0].slice(0, 12));
    assert.equal(full.devices[0].last_seen % 86400, 0); // (a day, not a time)
    // Nobody was signed out by the attempt: the three still renew.
    env.clock += 61000;
    assert.equal((await ask(env, { install: installs[0] })).kind, token.KIND_GRANT);
    // Sign out device 2 from the new one, then the new one gets in and device 2 gets the refusal.
    const ts = Math.floor(env.clock / 1000);
    const remove = (opts) => env.issuer.fetch(post("/v1/devices/remove", deviceBody(env, { install: installs[3], route: `remove:${installs[1].slice(0, 12)}`, ts, extra: { remove: installs[1].slice(0, 12) }, ...opts })));
    assert.equal((await remove({ signer: installs[0] })).status, 403); // (not signed by the device asking)
    assert.equal((await remove({ code: "AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA" })).status, 404);
    assert.equal((await remove()).status, 200);
    assert.equal((await remove()).status, 404); // (already gone)
    // The new device asks again at once (the app does): not held back by the one-a-minute limit.
    assert.equal((await ask(env, { install: installs[3] })).kind, token.KIND_GRANT);
    env.clock += 61000;
    assert.equal((await ask(env, { install: installs[1] })).kind, token.KIND_REVOKED);
});

test("each device proves it holds its key: a copied install id can't refresh elsewhere", async () => {
    const env = await setup();
    assert.equal((await ask(env, { install: "a".repeat(64) })).kind, token.KIND_GRANT);
    env.clock += 61000;
    // Someone with the install hash but another key (their own device) is refused before anything else.
    assert.equal((await ask(env, { install: "a".repeat(64), signer: "b".repeat(64) })).status, 403);
    env.clock += 61000;
    const body = JSON.parse(deviceBody(env, { install: "a".repeat(64) }));
    body.device_key = JSON.parse(deviceBody(env, { install: "b".repeat(64) })).device_key; // (their key in place of ours)
    body.sig = device("b".repeat(64)).sign("token", body.ts);
    assert.equal((await env.issuer.fetch(post("/v1/token", JSON.stringify(body)))).status, 403);
    // A signature for another route doesn't pass.
    env.clock += 61000;
    assert.equal((await ask(env, { route: "remove:aaaaaaaaaaaa" })).status, 403);
    // DER parsing: junk refused.
    assert.equal(derToRaw(new Uint8Array([0x30, 2, 2, 0])), null);
    assert.equal(derToRaw(new Uint8Array(70)), null);
});

test("a refund or a dispute on the latest charge ends the membership at the next check", async () => {
    const env = await setup();
    assert.equal((await ask(env)).kind, token.KIND_GRANT);
    for (const c of [{ refunded: true }, { amount_refunded: 500 }, { disputed: true }]) {
        env.clock += 61000;
        env.charges[CUS] = [{ refunded: false, amount_refunded: 0, disputed: false, ...c }];
        assert.equal((await ask(env)).kind, token.KIND_REVOKED, JSON.stringify(c));
    }
    env.clock += 61000;
    env.charges[CUS] = [{ refunded: false, amount_refunded: 0, disputed: false }]; // (paid again)
    assert.equal((await ask(env)).kind, token.KIND_GRANT);
});

test("the weekly report: 4th-device attempts per customer, signed requests only", async () => {
    const env = await setup();
    for (const c of ["1", "2", "3", "4", "4", "5"]) {
        env.clock += 61000;
        await ask(env, { install: c.repeat(64) });
    }
    const res = await env.issuer.fetch(post("/v1/report", await opBody(env, "report")));
    assert.equal(res.status, 200);
    assert.deepEqual((await res.json()).over_limit, { [CUS]: 3 });
    assert.equal((await env.issuer.fetch(post("/v1/report", await enrolBody(env, { codeHash: "0".repeat(64), customer: CUS })))).status, 400); // (an enrol is not a report)
    env.clock += 9 * 86400 * 1000;
    await env.issuer.alarm();
    const later = await env.issuer.fetch(post("/v1/report", await opBody(env, "report")));
    assert.deepEqual((await later.json()).over_limit, {});
});

test("rate limits: one per install per minute, ten per IP per minute, a block after five unknown codes", async () => {
    const env = await setup();
    assert.equal((await ask(env)).status, 200);
    assert.equal((await ask(env)).status, 429);
    env.clock += 61000;
    let statuses = [];
    for (let i = 0; i < 12; ++i) statuses.push((await ask(env, { install: String(i % 10).repeat(64), ip: "198.51.100.1" })).status);
    assert.deepEqual(statuses.slice(10), [429, 429]);
    assert.ok(statuses.slice(0, 10).every((x) => x === 200 || x === 409));
    env.clock += 61000;
    const ip = "198.51.100.2";
    for (let i = 0; i < 6; ++i) {
        env.clock += 61000;
        await ask(env, { code: `AAAAA-AAAAA-AAAAA-AAAAA-AAAAA${i}`, install: String(i).repeat(64), ip });
    }
    env.clock += 3600 * 1000;
    assert.equal((await ask(env, { ip, install: "e".repeat(64) })).status, 429); // blocked for a day
    env.clock += 86400 * 1000;
    assert.notEqual((await ask(env, { ip, install: "e".repeat(64) })).status, 429); // (unblocked: here the 3-device list)
});

test("enrol: signed, fresh, one-time; one code per customer, so rotating refuses the old code", async () => {
    const env = await setup();
    const NEW = "BBBBB-CCCCC-DDDDD-EEEEE-FFFFFF";
    const newHash = await sha256Hex(normalizeCode(NEW));
    const body = await enrolBody(env, { codeHash: newHash, customer: CUS, op: "rotate" });
    assert.equal((await env.issuer.fetch(post("/v1/enrol", body))).status, 200);
    assert.equal((await env.issuer.fetch(post("/v1/enrol", body))).status, 403); // replayed
    assert.equal((await ask(env, { code: NEW })).kind, token.KIND_GRANT);
    env.clock += 61000;
    assert.equal((await ask(env)).kind, token.KIND_REVOKED); // the old code
    const stale = await enrolBody(env, { codeHash: newHash, customer: CUS, ts: T - 301 });
    assert.equal((await env.issuer.fetch(post("/v1/enrol", stale))).status, 403);
    const other = await webcrypto.subtle.generateKey({ name: "Ed25519" }, true, ["sign"]);
    const forged = await enrolBody(env, { codeHash: newHash, customer: "cus_Attacker01", key: other.privateKey });
    assert.equal((await env.issuer.fetch(post("/v1/enrol", forged))).status, 403);
    const stolen = await enrolBody(env, { codeHash: newHash, customer: "cus_Other0001" });
    assert.equal((await env.issuer.fetch(post("/v1/enrol", stolen))).status, 409); // a code hash already someone else's
    for (const junk of ["", "{}", '{"payload":"x","sig":"y"}', "z".repeat(5000)])
        assert.ok([400, 403].includes((await env.issuer.fetch(post("/v1/enrol", junk))).status));
});

const RELEASES = [
    { draft: false, prerelease: true, assets: [{ id: 99, name: "SculptForge-0.17.0-beta.1-android-arm64-v8a.apk" }] },
    { draft: false, prerelease: false, assets: [{ id: 41, name: "SculptForge-0.16.0-android-x86_64.apk" }, { id: 42, name: "SculptForge-0.16.0-android-arm64-v8a.apk" }] },
    { draft: false, prerelease: false, assets: [{ id: 31, name: "SculptForge-0.15.9-android-arm64-v8a.apk" }] },
];
const form = (code, origin = "https://sculptforge.app") =>
    post("/v1/apk", new URLSearchParams({ code }).toString(), { Origin: origin, "Content-Type": "application/x-www-form-urlencoded" });

test("APK: an active member is sent to GitHub's signed URL for the latest members' release, never proxied", async () => {
    const env = await setup({ releases: RELEASES });
    const res = await env.issuer.fetch(form(CODE));
    assert.equal(res.status, 303);
    assert.equal(res.headers.get("Location"), "https://objects.githubusercontent.com/signed/42?X-Amz-Expires=300");
    assert.equal(res.headers.get("Cache-Control"), "no-store");
    assert.equal(await res.text(), "");
    const gh = env.calls.filter((c) => c.url.startsWith("https://api.github.com/"));
    assert.ok(gh.every((c) => c.url.startsWith("https://api.github.com/repos/sculptforge/sculptforge-insiders/")));
    assert.equal(gh.at(-1).init.redirect, "manual");
});

test("APK: wrong origin, unknown or inactive code, the daily limit and no release all refuse", async () => {
    const env = await setup({ releases: RELEASES });
    assert.equal((await env.issuer.fetch(form(CODE, "https://evil.example"))).status, 403);
    const page = "https://sculptforge.app/android-members.html";
    assert.equal((await env.issuer.fetch(form("AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA"))).headers.get("Location"), `${page}?e=code`);
    assert.equal((await env.issuer.fetch(form("nonsense"))).headers.get("Location"), `${page}?e=code`);
    for (let i = 0; i < 4; ++i) assert.equal((await env.issuer.fetch(form(CODE))).status, 303);
    assert.equal((await env.issuer.fetch(form(CODE))).headers.get("Location").startsWith("https://objects."), true); // the fifth
    env.clock += 61000;
    assert.equal((await env.issuer.fetch(form(CODE))).headers.get("Location"), `${page}?e=busy`); // the sixth today
    const env2 = await setup({ releases: [RELEASES[0]] });
    assert.equal((await env2.issuer.fetch(form(CODE))).headers.get("Location"), `${page}?e=none`);
    env2.subs[CUS] = [sub({ status: "canceled" })];
    assert.equal((await env2.issuer.fetch(form(CODE))).headers.get("Location"), `${page}?e=code`);
});

test("nothing kept names the code, the IP or the customer outside its own record, and nothing is logged", async () => {
    const logged = [];
    const saved = { log: console.log, error: console.error, warn: console.warn, info: console.info };
    for (const k of Object.keys(saved)) console[k] = (...a) => logged.push(a);
    try {
        const env = await setup({ releases: RELEASES });
        await ask(env);
        await ask(env, { code: "AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA", install: "b".repeat(64) });
        await env.issuer.fetch(form(CODE));
        const dump = JSON.stringify([...env.storage.map]);
        assert.ok(!dump.includes(normalizeCode(CODE)) && !dump.includes(CODE) && !dump.includes(IP));
        const withCustomer = [...env.storage.map].filter(([k, v]) => JSON.stringify([k, v]).includes(CUS)).map(([k]) => k[0]);
        assert.deepEqual(withCustomer.sort(), ["c", "u"]);
        // The sweep drops expired limits, nonces and salts.
        env.clock += 3 * 86400 * 1000;
        await env.issuer.alarm();
        assert.ok([...env.storage.map.keys()].every((k) => /^(c|u|m):/.test(k)));
    } finally {
        Object.assign(console, saved);
    }
    assert.deepEqual(logged, []);
});

test("grantExp follows the owner's rules", () => {
    assert.equal(token.grantExp({ iat: T, renewing: true, pastDue: false, periodEnd: T + DAY }), T + 14 * DAY);
    assert.equal(token.grantExp({ iat: T, renewing: false, pastDue: false, periodEnd: T + DAY }), T + DAY);
    assert.equal(token.grantExp({ iat: T, renewing: false, pastDue: false, periodEnd: T + 40 * DAY }), T + 14 * DAY);
    assert.equal(token.grantExp({ iat: T, renewing: true, pastDue: true, periodEnd: T - DAY }), T + 2 * DAY);
});

test("APK from R2: a 5-minute signed link of ours, then the file; tampered, late or early links get nothing", async () => {
    const env = await setup({ releases: RELEASES });
    const bytes = "PK\u0003\u0004 apk bytes";
    const objects = new Map([["android/SculptForge-android-arm64-v8a.apk", { body: bytes, size: bytes.length, customMetadata: { version: "0.16.0" } }]]);
    env.APKS = { head: async (k) => objects.get(k) || null, get: async (k) => objects.get(k) || null };
    const res = await env.issuer.fetch(form(CODE));
    assert.equal(res.status, 303);
    const link = res.headers.get("Location");
    assert.match(link, /^\/v1\/apk\/file\?e=\d+&s=[A-Za-z0-9_-]{43}$/);
    assert.ok(!env.calls.some((c) => c.url.startsWith("https://api.github.com/"))); // (R2 first: no GitHub at all)
    const get = (path) => env.issuer.fetch(new Request(`https://member.sculptforge.app${path}`, { headers: { "CF-Connecting-IP": IP } }));
    const file = await get(link);
    assert.equal(file.status, 200);
    assert.equal(await file.text(), bytes);
    assert.equal(file.headers.get("Content-Disposition"), 'attachment; filename="SculptForge-0.16.0-android-arm64-v8a.apk"');
    assert.equal(file.headers.get("Cache-Control"), "no-store");
    const [, e, s] = link.match(/e=(\d+)&s=(.+)$/);
    assert.equal((await get(`/v1/apk/file?e=${Number(e) + 1}&s=${s}`)).status, 403); // (the end time is signed)
    assert.equal((await get(`/v1/apk/file?e=${e}&s=${s.slice(0, -1)}${s.endsWith("A") ? "B" : "A"}`)).status, 403); // (a changed last character: not "A" again, 1 in 16 links ended in it)
    assert.equal((await get(`/v1/apk/file?e=${e}`)).status, 403);
    assert.equal((await get(`/v1/apk/file?e=${Number(e) + 400}&s=${s}`)).status, 403); // (more than 5 minutes out: never ours)
    env.clock += 301 * 1000;
    assert.equal((await get(link)).status, 403); // (expired)
    // An unknown code never gets a link; an empty bucket says so.
    assert.equal((await env.issuer.fetch(form("AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA"))).headers.get("Location"), "https://sculptforge.app/android-members.html?e=code");
    objects.clear();
    env.clock += 61000;
    assert.equal((await env.issuer.fetch(form(CODE))).headers.get("Location"), "https://sculptforge.app/android-members.html?e=none");
});

// --- "The app is yours" (KEEPER = "1"): paid months or a paid year, counted from paid invoices on every request. ---

const MONTH = 30 * DAY;
let invoiceNo = 0;
// A subscription's line for one period; `ago` periods before the current one.
function line({ ago = 0, interval = "month", amount = 1000, start, ...rest } = {}) {
    const length = interval === "year" ? 365 * DAY : MONTH;
    const from = start ?? T - (ago + 1) * length + DAY;
    return { type: "subscription", proration: false, amount, discount_amounts: [], period: { start: from, end: from + length },
             price: { recurring: { interval, interval_count: 1 } }, ...rest };
}
// A paid invoice as Stripe answers it at KEEPER_STRIPE_VERSION, its charge expanded.
function invoice({ lines, paid, charge = {}, ...rest } = {}) {
    lines = lines || [line(rest)];
    const sum = lines.reduce((n, l) => n + l.amount, 0);
    const money = paid ?? sum;
    return {
        id: `in_${++invoiceNo}`, status: "paid", paid_out_of_band: false, amount_paid: money, total: money, discount: null, discounts: [],
        total_discount_amounts: [], pre_payment_credit_notes_amount: 0, post_payment_credit_notes_amount: 0,
        charge: charge && { status: "succeeded", captured: true, refunded: false, amount_refunded: 0, disputed: false, amount_captured: money, ...charge },
        lines: { has_more: false, data: lines }, ...rest,
    };
}
const months = (n, more = {}) => Array.from({ length: n }, (_, ago) => invoice({ ago, ...more }));
const year = (more = {}) => invoice({ interval: "year", amount: 10000, ...more });
const ENDED = [sub({ status: "canceled" })];

async function keeperSetup(invoices = [], opts = {}) {
    const env = await setup(opts);
    env.KEEPER = "1";
    env.invoices[CUS] = invoices;
    return env;
}
// The answers for these invoices to an active member (their grant's flags) and to an ended one (the kind).
async function both(invoices) {
    const env = await keeperSetup(invoices);
    const active = await ask(env);
    env.clock += 61000;
    env.subs[CUS] = ENDED;
    const ended = await ask(env);
    return { active, ended };
}
async function qualifies(invoices, what) {
    const { active, ended } = await both(invoices);
    assert.equal(active.kind, token.KIND_GRANT, what);
    assert.equal(active.flags, token.FLAG_RENEWING | token.FLAG_OWNED, what);
    assert.equal(ended.kind, token.KIND_OWN, what);
}
async function doesNot(invoices, what) {
    const { active, ended } = await both(invoices);
    assert.equal(active.kind, token.KIND_GRANT, what);
    assert.equal(active.flags, token.FLAG_RENEWING, what);
    assert.equal(ended.kind, token.KIND_REVOKED, what);
}

test("keeper off (anything but \"1\"): no invoice is read and every answer is the membership's alone", async () => {
    for (const value of [undefined, "0", "", "true", "on", 1]) {
        const env = await setup();
        env.KEEPER = value;
        env.invoices[CUS] = [...months(12), year()];
        const active = await ask(env);
        assert.equal(active.flags, token.FLAG_RENEWING, `${value}`);
        assert.equal(active.exp, T + 14 * DAY);
        env.clock += 61000;
        env.subs[CUS] = ENDED;
        assert.equal((await ask(env)).kind, token.KIND_REVOKED, `${value}`);
        assert.ok(!env.calls.some((c) => c.url.includes("/v1/invoices")), `${value}`);
    }
});

test("keeper: four paid months or one paid year", async () => {
    await doesNot([], "nothing paid");
    await doesNot(months(3), "3 months");
    await qualifies(months(4), "4 months");
    await qualifies([year()], "1 year");
    await doesNot([year({ charge: { refunded: true } }), ...months(3)], "3 months and a refunded year are not added up");
});

test("keeper: the Own token is 90 days, not a grant, and says nothing but whose and where", async () => {
    const env = await keeperSetup(months(4));
    const granted = await ask(env);
    assert.equal(granted.exp, T + 14 * DAY); // (the membership's own end is unchanged)
    env.clock += 61000;
    env.subs[CUS] = ENDED;
    const own = await ask(env);
    assert.equal(own.signed, true);
    assert.equal(own.kind, token.KIND_OWN);
    assert.equal(own.flags, 0);
    assert.equal(own.sub, granted.sub);
    assert.equal(own.install, "a".repeat(64));
    assert.equal(own.exp - own.iat, 90 * DAY);
});

test("keeper: a refunded (also partly), disputed or unpaid period drops out", async () => {
    for (const charge of [{ refunded: true }, { amount_refunded: 1 }, { disputed: true }, { status: "failed" }, { captured: false }]) {
        await doesNot([...months(3), invoice({ ago: 3, charge })], JSON.stringify(charge));
        const five = [...months(4), invoice({ ago: 4, charge })];
        await qualifies(five, `5 paid, 1 ${JSON.stringify(charge)}`);
        await doesNot([invoice({ ago: 0, charge }), ...five.slice(1)], `5 paid, 2 ${JSON.stringify(charge)}`);
    }
    for (const rest of [{ status: "void" }, { status: "open" }, { post_payment_credit_notes_amount: 100 }, { pre_payment_credit_notes_amount: 100 }])
        await doesNot([...months(3), invoice({ ago: 3, ...rest })], JSON.stringify(rest));
});

test("keeper: only money really paid counts (no trial, $0, coupon, discount, account credit or hand-marked invoice)", async () => {
    const off = [{ amount: 100 }];
    const cases = {
        trial: invoice({ ago: 3, amount: 0, charge: null }),
        zero: invoice({ ago: 3, amount: 0 }),
        coupon: invoice({ ago: 3, paid: 500, discount: { coupon: { id: "x" } }, total_discount_amounts: [{ amount: 500 }], discounts: ["di_x"] }),
        lineDiscount: invoice({ lines: [line({ ago: 3, discount_amounts: off })] }),
        invoiceDiscount: invoice({ ago: 3, total_discount_amounts: off }),
        partCredit: invoice({ ago: 3, paid: 200, total: 1000 }),
        allCredit: invoice({ ago: 3, paid: 0, total: 1000, charge: null }),
        negativeItem: invoice({ paid: 800, lines: [line({ ago: 3 }), { type: "invoiceitem", proration: false, amount: -200, period: { start: T, end: T }, price: {} }] }),
        outOfBand: invoice({ ago: 3, paid_out_of_band: true }),
        noCharge: invoice({ ago: 3, charge: null }),
        partCaptured: invoice({ ago: 3, charge: { amount_captured: 200 } }),
    };
    for (const [what, inv] of Object.entries(cases)) await doesNot([...months(3), inv], what);
});

test("keeper: shop charges and other products never count", async () => {
    const item = (ago) => invoice({ lines: [{ type: "invoiceitem", proration: false, amount: 3000, discount_amounts: [],
        period: line({ ago }).period, price: { recurring: null } }] });
    await doesNot([...months(3), item(3), item(4)], "one-off items");
    await doesNot([...months(3), invoice({ lines: [line({ ago: 3, price: { recurring: { interval: "week", interval_count: 1 } } })] })], "weekly");
    await doesNot([...months(3), invoice({ lines: [line({ ago: 3, price: { recurring: { interval: "month", interval_count: 3 } } })] })], "quarterly");
});

test("keeper: proration, plan switches, retries and parallel subscriptions add nothing", async () => {
    // A mid-month switch: the unused time off, the rest of the month on. No new period.
    const window = { start: T - 10 * DAY, end: T + DAY };
    const switched = invoice({ paid: 600, lines: [{ ...line(), proration: true, type: "invoiceitem", amount: -400, period: window },
                                                  { ...line(), proration: true, type: "invoiceitem", amount: 1000, period: window }] });
    await doesNot([switched, ...months(3)], "proration");
    // A new billing date in the middle of a paid month (another monthly plan): the same month again.
    await doesNot([...months(3), invoice({ start: T - 5 * DAY, amount: 1900 })], "plan switch");
    await doesNot([...months(3), ...months(3)], "two subscriptions over the same months");
    await doesNot([...months(3), ...months(3).map((i) => (i.lines.data[0].period.start += 10 * DAY, i.lines.data[0].period.end += 10 * DAY, i))],
        "two subscriptions ten days apart are still three months, not six");
});

test("keeper: a switch to yearly counts when the unused time it was reduced by was itself paid", async () => {
    const window = { start: T - 10 * DAY, end: T - MONTH + DAY + MONTH };
    const upgrade = () => invoice({ paid: 9840, lines: [{ ...line(), proration: true, type: "invoiceitem", amount: -160, period: window },
                                                        line({ interval: "year", amount: 10000, start: window.start })] });
    await qualifies([upgrade(), invoice({ ago: 0 })], "paid month, then the year");
    await doesNot([upgrade(), invoice({ ago: 0, charge: { refunded: true } })], "the month refunded");
    await doesNot([upgrade()], "no paid month behind the credit (unpaid or trial)");
    const [switched, month] = [upgrade(), invoice({ ago: 0, charge: { refunded: true } })];
    for (const l of [...switched.lines.data, ...month.lines.data]) l.subscription = "sub_a";
    const other = invoice({ ago: 0, lines: [line({ subscription: "sub_b" })] });
    await doesNot([switched, month, other], "another subscription's month doesn't stand in for the refunded one");
});

test("keeper: amounts are compared only within their own invoice (any currency, any price)", async () => {
    await qualifies([year({ amount: 6900, currency: "cad" })], "CAD");
    await qualifies(months(4, { amount: 790, currency: "jpy" }), "JPY");
    await qualifies(months(4, { amount: 100 }), "an old, lower price");
});

test("keeper: invoices are paged, the pinned Stripe version goes with them only, and it stops once it knows", async () => {
    const env = await keeperSetup(months(4));
    env.pageSize = 2;
    assert.equal((await ask(env)).flags & token.FLAG_OWNED, token.FLAG_OWNED);
    const invoiceCalls = env.calls.filter((c) => c.url.includes("/v1/invoices"));
    assert.equal(invoiceCalls.length, 2);
    const first = new URL(invoiceCalls[0].url).searchParams;
    assert.deepEqual([first.get("customer"), first.get("status"), first.get("limit"), first.get("expand[]")], [CUS, "paid", "100", "data.charge"]);
    assert.equal(new URL(invoiceCalls[1].url).searchParams.get("starting_after"), env.invoices[CUS][1].id);
    for (const c of env.calls) assert.equal(c.init.headers["Stripe-Version"], c.url.includes("/v1/invoices") ? KEEPER_STRIPE_VERSION : undefined);
    env.clock += 61000;
    env.calls.length = 0;
    env.invoices[CUS] = [...months(4), ...months(8, { charge: { refunded: true } })];
    await ask(env);
    assert.equal(env.calls.filter((c) => c.url.includes("/v1/invoices")).length, 2); // (the first two pages were enough)
});

// The count can't be read: an active member keeps exactly today's grant (plus flag 16), an ended one gets 503, never a refusal.
async function unreadable(breakIt, what) {
    const env = await keeperSetup(months(12));
    breakIt(env);
    const active = await ask(env);
    assert.equal(active.kind, token.KIND_GRANT, what);
    assert.equal(active.flags, token.FLAG_RENEWING | token.FLAG_OWN_UNCHECKED, what);
    assert.equal(active.exp, T + 14 * DAY, what);
    env.clock += 61000;
    env.subs[CUS] = ENDED;
    assert.equal((await ask(env)).status, 503, what);
    const report = await (await env.issuer.fetch(post("/v1/report", await opBody(env, "report")))).json();
    return report.keeper_denied || 0; // (what the weekly report shows)
}

test("keeper unreadable: 401/403 (counted), 429, 5xx, timeout, network error, a junk answer", async () => {
    for (const status of [401, 403]) assert.equal(await unreadable((env) => (env.invoiceStatus = status), `${status}`), 2);
    for (const status of [400, 429, 500, 503]) assert.equal(await unreadable((env) => (env.invoiceStatus = status), `${status}`), 0);
    assert.equal(await unreadable((env) => Object.assign(env, { invoiceHang: true, KEEPER_TIMEOUT_MS: 20 }), "timeout"), 0);
    const faked = (answer) => (env) => {
        const real = env.FETCH;
        env.issuer.fetchImpl = async (url, init) => (url.includes("/v1/invoices") ? answer() : real(url, init));
    };
    assert.equal(await unreadable(faked(() => { throw new TypeError("network"); }), "network"), 0);
    assert.equal(await unreadable(faked(() => new Response("<html>")), "not JSON"), 0);
    assert.equal(await unreadable(faked(() => Response.json({})), "no list"), 0);
    assert.equal(await unreadable(faked(() => Response.json({ data: [{ ...invoice(), charge: "ch_unexpanded" }] })), "charge not expanded"), 0);
});

test("keeper unreadable: a bound hit before the answer is known is never \"no\"", async () => {
    const many = Array.from({ length: KEEPER_MAX_PAGES + 1 }, () => invoice({ ago: 0 }));
    await unreadable((env) => Object.assign(env, { pageSize: 1, invoices: { [CUS]: many } }), "too many pages");
    await unreadable((env) => (env.invoices[CUS] = [invoice({ ago: 0, lines: [line()] })].map((i) => (i.lines.has_more = true, i))), "too many lines");
});

test("keeper: the device limit and sign-out apply to Own tokens, the APK stays for members, nothing new is kept", async () => {
    const env = await keeperSetup(months(4), { releases: RELEASES });
    env.subs[CUS] = ENDED;
    const installs = ["1", "2", "3", "4"].map((c) => c.repeat(64));
    for (const install of installs.slice(0, 3)) {
        env.clock += 61000;
        assert.equal((await ask(env, { install })).kind, token.KIND_OWN);
    }
    env.clock += 61000;
    assert.equal((await ask(env, { install: installs[3] })).status, 409);
    const ts = Math.floor(env.clock / 1000);
    const id = installs[1].slice(0, 12);
    const res = await env.issuer.fetch(post("/v1/devices/remove", deviceBody(env, { install: installs[3], route: `remove:${id}`, ts, extra: { remove: id } })));
    assert.equal(res.status, 200);
    env.clock += 61000;
    assert.equal((await ask(env, { install: installs[3] })).kind, token.KIND_OWN);
    env.clock += 61000;
    assert.equal((await ask(env, { install: installs[1] })).kind, token.KIND_REVOKED); // (signed out: the refusal ends what it holds)
    assert.equal((await env.issuer.fetch(form(CODE))).headers.get("Location"), "https://sculptforge.app/android-members.html?e=code");
    for (const [k, v] of env.storage.map) {
        if (k.startsWith("c:")) assert.deepEqual(Object.keys(v).sort(), ["cus", "installs", "removed", "sub"]);
        if (k.startsWith("u:")) assert.deepEqual(Object.keys(v).sort(), ["code", "sub"]);
        assert.ok(!/invoice|keeper|own/i.test(JSON.stringify([k, v])), k);
    }
});

test("the device limit holds when many devices ask at the same moment", async () => {
    for (const ended of [false, true]) {
        const env = await keeperSetup(months(4));
        if (ended) env.subs[CUS] = ENDED;
        const answers = await Promise.all(["1", "2", "3", "4", "5", "6"].map((c) => ask(env, { install: c.repeat(64) })));
        assert.equal(answers.filter((a) => a.status === 200).length, MAX_INSTALLS);
        assert.equal(answers.filter((a) => a.status === 409).length, 6 - MAX_INSTALLS);
        const rec = [...env.storage.map].find(([k]) => k.startsWith("c:"))[1];
        assert.equal(rec.installs.length, MAX_INSTALLS);
    }
});

test("two first requests for one install with different keys: one token, and the winner's key is kept", async () => {
    for (const ended of [false, true]) {
        const env = await keeperSetup(months(4));
        if (ended) env.subs[CUS] = ENDED;
        // The one-a-minute limit per install usually stops the second; the device check must hold without it.
        const over = env.issuer.over.bind(env.issuer);
        env.issuer.over = async (name, key) => name !== "installMinute" && over(name, key);
        const install = "a".repeat(64);
        const ts = Math.floor(env.clock / 1000);
        const holders = ["first-key", "second-key"].map((holder) => device(install, holder));
        const res = await Promise.all(holders.map((d) => env.issuer.fetch(post("/v1/token", JSON.stringify(
            { code: CODE, install_hash: install, app_version: "0.16.0", device_key: d.key, device_name: "Pixel 10", ts, sig: d.sign("token", ts) })))));
        assert.deepEqual(res.map((r) => r.status).sort(), [200, 403]);
        const rec = [...env.storage.map].find(([k]) => k.startsWith("c:"))[1];
        assert.equal(rec.installs.length, 1);
        assert.equal(rec.installs[0].k, holders[res.findIndex((r) => r.status === 200)].key);
    }
});
