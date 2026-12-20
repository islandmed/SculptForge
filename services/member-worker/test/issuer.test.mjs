// The member sign-in service (src/index.js) under plain Node: grants and their end dates, uniform signed refusals,
// installs, rate limits, the signed one-time enrol, the members' APK download, and what is (never) kept or logged.
import { test } from "node:test";
import assert from "node:assert/strict";
import { webcrypto } from "node:crypto";
import * as token from "../src/token.js";
import { normalizeCode, sha256Hex, MIN_TOKEN_MS, MAX_INSTALLS, MAX_REPLACED, REPLACED_KEEP_S, deviceLimit, derToRaw } from "../src/index.js";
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

async function rotate(env, code, customer = CUS) {
    const body = await enrolBody(env, { codeHash: await sha256Hex(normalizeCode(code)), customer, op: "rotate" });
    return (await env.issuer.fetch(post("/v1/enrol", body))).status;
}
const NOBODY = "AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA";
const NEW_CODE = "BBBBB-CCCCC-DDDDD-EEEEE-FFFFFF";
const NO_MEMBER = "0".repeat(32);
// /v1/devices/remove as `install` asks it, to sign `target` out.
function signOut(env, install, target, opts = {}) {
    const id = target.slice(0, 12);
    return env.issuer.fetch(post("/v1/devices/remove", deviceBody(env, { install, route: `remove:${id}`, extra: { remove: id }, ...opts })));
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
    await rotate(env, "BBBBB-CCCCC-DDDDD-EEEEE-FFFFFF"); // (so CODE is a replaced one)
    for (const code of ["BBBBB-CCCCC-DDDDD-EEEEE-FFFFFF", CODE, "AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA"]) {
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

test("a replaced code: its devices are refused with the member's id, the new code works at once with its own devices", async () => {
    const env = await setup();
    const installs = ["1", "2", "3"].map((c) => c.repeat(64));
    let member;
    for (const install of installs) {
        env.clock += 61000;
        member = (await ask(env, { install })).sub;
    }
    assert.equal(await rotate(env, NEW_CODE), 200);
    env.clock += 61000;
    for (const install of installs) {
        const t = await ask(env, { install });
        assert.equal(t.kind, token.KIND_REVOKED);
        assert.equal(t.signed, true);
        assert.equal(t.sub, member); // (the app ends a pass only on its own member's id)
        assert.equal(t.install, install);
        assert.equal(t.exp, t.iat);
        // Right after, the same device signs in with the new code (not "too many tries"): all three, a fresh list.
        const again = await ask(env, { install, code: NEW_CODE });
        assert.equal(again.kind, token.KIND_GRANT);
        assert.equal(again.sub, member);
    }
    // Those old devices asking did not get their address blocked, however often.
    for (let i = 0; i < 8; ++i) {
        env.clock += 61000;
        assert.equal((await ask(env, { install: installs[0] })).kind, token.KIND_REVOKED);
    }
    env.clock += 61000;
    assert.equal((await ask(env, { install: installs[0], code: NEW_CODE })).kind, token.KIND_GRANT);
    // Nothing of the devices stays with the old code, and it can't be registered again, not even for its member.
    const old = env.storage.map.get(`c:${await sha256Hex(normalizeCode(CODE))}`);
    assert.deepEqual(Object.keys(old).sort(), ["replaced", "sub", "until"]);
    assert.equal(await rotate(env, CODE), 409);
    assert.equal(await rotate(env, CODE, "cus_Other0001"), 409);
});

test("a replaced code's refusal looks like an unknown one's, and the download and sign-out refuse it the same way", async () => {
    const env = await setup({ releases: RELEASES });
    await ask(env);
    await rotate(env, NEW_CODE);
    const raw = async (code, signer) => {
        env.clock += 61000;
        const res = await env.issuer.fetch(post("/v1/token", deviceBody(env, { code, signer })));
        return { status: res.status, headers: [...res.headers], length: (await res.text()).length };
    };
    assert.deepEqual(await raw(CODE), await raw(NOBODY));
    assert.deepEqual(await raw(CODE, "b".repeat(64)), await raw(NOBODY, "b".repeat(64))); // (not signed by its key)
    // Without the proof of a key it is an unknown code in every way: no member id.
    env.clock += 61000;
    assert.equal((await ask(env, { signer: "b".repeat(64) })).sub, NO_MEMBER);
    const download = async (code) => {
        env.clock += 61000;
        const res = await env.issuer.fetch(form(code));
        return [res.status, res.headers.get("Location")];
    };
    assert.deepEqual(await download(CODE), await download(NOBODY));
    env.clock += 2 * 86400 * 1000; // (those failures blocked the address for a day)
    const remove = async (code) => {
        env.clock += 61000;
        const res = await signOut(env, "b".repeat(64), "a".repeat(64), { code });
        return [res.status, await res.text()];
    };
    assert.deepEqual(await remove(CODE), await remove(NOBODY));
    assert.equal(env.calls.filter((c) => c.url.startsWith("https://api.github.com/")).length, 0);
});

test("replaced codes are bounded per member and swept", async () => {
    const env = await setup();
    const codes = [CODE];
    for (let i = 0; i < MAX_REPLACED + 2; ++i) {
        codes.push(`CCCCC-CCCCC-CCCCC-CCCCC-CCCCC${i}`);
        env.clock += 61000; // (the address's requests a minute)
        assert.equal(await rotate(env, codes.at(-1)), 200);
    }
    const records = () => [...env.storage.map.keys()].filter((k) => k.startsWith("c:"));
    assert.equal(records().length, MAX_REPLACED + 1); // (the current code and the last replaced ones)
    env.clock += 61000;
    assert.equal((await ask(env, { code: codes[0] })).sub, NO_MEMBER); // (too old: unknown again)
    env.clock += 61000;
    assert.notEqual((await ask(env, { code: codes.at(-2) })).sub, NO_MEMBER);
    env.clock += REPLACED_KEEP_S * 1000;
    assert.equal((await ask(env, { code: codes.at(-2) })).sub, NO_MEMBER); // (past its end, even before the sweep)
    await env.issuer.alarm();
    assert.deepEqual(records(), [`c:${await sha256Hex(normalizeCode(codes.at(-1)))}`]);
    env.clock += 61000;
    env.subs[CUS] = [sub({ current_period_end: T + 60 * DAY })]; // (a month on: still a member)
    assert.equal((await ask(env, { code: codes.at(-1), install: "d".repeat(64) })).kind, token.KIND_GRANT);
});

test("a signed-out device can't sign another out; the weekly report counts sign-outs", async () => {
    const env = await setup();
    const [a, b, c, d] = ["1", "2", "3", "4"].map((x) => x.repeat(64));
    for (const install of [a, b, c]) {
        env.clock += 61000;
        await ask(env, { install });
    }
    env.clock += 61000;
    assert.equal((await signOut(env, d, a)).status, 200);
    env.clock += 61000;
    assert.equal((await ask(env, { install: d })).kind, token.KIND_GRANT);
    env.clock += 61000;
    const refused = await signOut(env, a, b);
    const unknown = await signOut(env, a, b, { code: NOBODY });
    assert.deepEqual([refused.status, await refused.text()], [unknown.status, await unknown.text()]);
    assert.equal(refused.status, 404);
    env.clock += 61000;
    assert.equal((await ask(env, { install: b })).kind, token.KIND_GRANT); // (still in)
    env.clock += 61000;
    assert.equal((await ask(env, { install: a })).kind, token.KIND_REVOKED); // (still out)
    const report = async () => (await env.issuer.fetch(post("/v1/report", await opBody(env, "report")))).json();
    assert.deepEqual((await report()).sign_outs, { [CUS]: 1 });
    env.clock += 9 * 86400 * 1000;
    await env.issuer.alarm();
    assert.deepEqual((await report()).sign_outs, {});
    assert.ok(![...env.storage.map.keys()].some((k) => k.startsWith("s:")));
});

test("a later charge doesn't hide a refund or dispute in the current period; an older one is over", async () => {
    const start = T - 10 * DAY;
    const ok = (created) => ({ created, refunded: false, amount_refunded: 0, disputed: false });
    for (const subscription of [sub({ current_period_start: start }),
        { status: "active", cancel_at_period_end: false, items: { data: [{ current_period_start: start, current_period_end: T + 20 * DAY }] } }]) {
        const env = await setup({ subs: { [CUS]: [subscription] } });
        for (const bad of [{ refunded: true }, { amount_refunded: 500 }, { disputed: true }]) {
            for (const created of [start - 60, start + DAY]) { // (the period's own payment, and one during it)
                env.clock += 61000;
                env.charges[CUS] = [ok(T - DAY), { ...ok(created), ...bad }];
                assert.equal((await ask(env)).kind, token.KIND_REVOKED, JSON.stringify([bad, created - start]));
            }
            env.clock += 61000;
            env.charges[CUS] = [ok(start), { ...ok(start - 30 * DAY), ...bad }];
            assert.equal((await ask(env)).kind, token.KIND_GRANT, JSON.stringify(bad));
        }
        assert.ok(env.calls.some((c) => c.url.includes("/v1/charges?") && c.url.endsWith("limit=10")));
    }
});

test("a lowered device limit: those signed in all stay, a new one signs out until there is a free place", async () => {
    const env = await setup();
    const [a, b, c, d] = ["1", "2", "3", "4"].map((x) => x.repeat(64));
    const at = async (install) => {
        env.clock += 61000;
        return ask(env, { install });
    };
    for (const install of [a, b, c]) await at(install);
    env.MAX_DEVICES = 2;
    for (const install of [a, b, c]) assert.equal((await at(install)).kind, token.KIND_GRANT); // (nobody is evicted)
    // As the app does it: ask, sign one out, ask again at once, twice over.
    let full = await at(d);
    assert.equal(full.status, 409);
    assert.equal(full.devices.length, 3);
    assert.equal((await signOut(env, d, a)).status, 200);
    full = await ask(env, { install: d });
    assert.equal(full.status, 409);
    assert.deepEqual(full.devices.map((x) => x.id), [b, c].map((x) => x.slice(0, 12)));
    assert.equal((await signOut(env, d, b)).status, 200);
    assert.equal((await ask(env, { install: d })).kind, token.KIND_GRANT);
    assert.equal((await at(c)).kind, token.KIND_GRANT);
    assert.equal((await at(a)).kind, token.KIND_REVOKED);
});

test("the device limit: MAX_DEVICES 1 to 10, missing or bad means 3", async () => {
    for (const [value, limit] of [[1, 1], ["2", 2], [10, 10], [undefined, 3], ["", 3], [0, 3], [11, 3], [-1, 3], [2.5, 3], ["two", 3],
        [" 2", 3], [true, 3], [null, 3]])
        assert.equal(deviceLimit({ MAX_DEVICES: value }), limit, JSON.stringify(value));
    const env = await setup();
    env.MAX_DEVICES = "lots";
    for (const c of ["1", "2", "3"]) {
        env.clock += 61000;
        assert.equal((await ask(env, { install: c.repeat(64) })).kind, token.KIND_GRANT);
    }
    env.clock += 61000;
    assert.equal((await ask(env, { install: "4".repeat(64) })).status, 409);
});

test("what happens while Stripe is being asked is not written over: a sign-out, another device, a new code", async () => {
    const env = await setup();
    const [a, b, c, d, e] = ["1", "2", "3", "4", "5"].map((x) => x.repeat(64));
    const at = async (install) => {
        env.clock += 61000;
        return ask(env, { install });
    };
    const stripe = env.issuer.fetchImpl;
    const meanwhile = (during) => { // runs `during` while the next check waits for Stripe
        let ran = false;
        env.issuer.fetchImpl = async (...args) => {
            env.issuer.fetchImpl = stripe;
            if (!ran) {
                ran = true; // (a check asks Stripe twice through the same function)
                await during();
            }
            return stripe(...args);
        };
    };
    for (const install of [a, b, c]) await at(install);
    meanwhile(async () => assert.equal((await signOut(env, d, a)).status, 200));
    assert.equal((await at(a)).kind, token.KIND_REVOKED);
    assert.equal((await at(a)).kind, token.KIND_REVOKED); // (and stays out)
    // Two new devices at once for one free place: one gets it, the other the list.
    meanwhile(async () => assert.equal((await ask(env, { install: e })).kind, token.KIND_GRANT));
    assert.equal((await at(d)).status, 409);
    meanwhile(async () => assert.equal(await rotate(env, NEW_CODE), 200));
    assert.equal((await at(b)).kind, token.KIND_REVOKED);
    const old = env.storage.map.get(`c:${await sha256Hex(normalizeCode(CODE))}`);
    assert.equal(old.replaced, true);
    assert.equal((await at(b)).kind, token.KIND_REVOKED);
});
