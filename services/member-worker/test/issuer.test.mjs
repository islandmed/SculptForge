// The member sign-in service (src/index.js) under plain Node: grants and their end dates, uniform signed refusals,
// installs, rate limits, the signed one-time enrol, the members' APK download, and what is (never) kept or logged.
import { test } from "node:test";
import assert from "node:assert/strict";
import { webcrypto } from "node:crypto";
import * as token from "../src/token.js";
import { normalizeCode, sha256Hex, MIN_TOKEN_MS, MAX_INSTALLS, MAX_REPLACED, REPLACED_KEEP_S, deviceLimit, derToRaw, MAX_NEW_DEVICES, NEW_DEVICES_S, yearlyPrices } from "../src/index.js";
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
    env.MAX_DEVICES = 3;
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
    env.MAX_DEVICES = 3;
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

const formFrom = (code, ip) => post("/v1/apk", new URLSearchParams({ code }).toString(),
    { Origin: "https://sculptforge.app", "Content-Type": "application/x-www-form-urlencoded", "CF-Connecting-IP": ip });
const wrongCode = (i) => `AAAAA-AAAAA-AAAAA-AAAAA-AAA${String(i).padStart(3, "0")}`;
// n wrong codes from `ip` in well under an hour, never more than ten a minute.
async function guess(env, ip, n, from = 0) {
    for (let i = from; i < from + n; ++i) {
        env.clock += 61000;
        await ask(env, { code: wrongCode(i), install: hexOf(64), ip });
    }
}

test("rate limits: one per install per minute; unknown codes ten per address per minute", async () => {
    const env = await setup();
    assert.equal((await ask(env)).status, 200);
    assert.equal((await ask(env)).status, 429);
    env.clock += 61000;
    const statuses = [];
    for (let i = 0; i < 12; ++i) statuses.push((await ask(env, { code: NOBODY, install: hexOf(64), ip: "198.51.100.1" })).status);
    assert.deepEqual(statuses, [...Array(10).fill(200), 429, 429]); // (200: the signed refusal)
});

test("more than ten wrong codes in an hour: the address waits 15 minutes, and again after each further one", async () => {
    const env = await setup();
    const ip = "198.51.100.2";
    await guess(env, ip, 10);
    const wrong = (i) => ask(env, { code: wrongCode(i), install: hexOf(64), ip }).then((r) => r.status);
    env.clock += 61000;
    assert.equal(await wrong(10), 200); // the 11th is still answered
    assert.equal(await wrong(11), 429);
    env.clock += 14 * 60 * 1000;
    assert.equal(await wrong(12), 429);
    env.clock += 61000;
    assert.equal(await wrong(13), 200); // 15 minutes on: a normal answer...
    assert.equal(await wrong(14), 429); // ...and the wait starts again, the hour's count goes on
    env.clock += 3600 * 1000;
    assert.equal(await wrong(15), 200);
    assert.equal(await wrong(16), 200); // (a new hour)
});

for (const [what, block] of [
    ["with 11 wrong codes", (env, ip) => guess(env, ip, 11)],
    ["over a hundred requests a day", async (env, ip) => {
        for (let i = 0; i < 101; ++i) {
            if (i % 9 === 0) env.clock += 61000;
            await env.issuer.fetch(post("/v1/token", "{}", { "CF-Connecting-IP": ip }));
        }
    }],
])
    test(`a member's own code is never held back by its address (${what}): sign-in, sign-out, download`, async () => {
        const env = await setup({ releases: RELEASES });
        const ip = "198.51.100.3", [a, b] = ["1".repeat(64), "2".repeat(64)];
        assert.equal((await ask(env, { install: a })).kind, token.KIND_GRANT);
        await block(env, ip);
        const from = { "CF-Connecting-IP": ip };
        assert.equal((await ask(env, { code: NOBODY, install: hexOf(64), ip })).status, 429); // (the address is held back)
        assert.equal((await env.issuer.fetch(formFrom(NOBODY, ip))).headers.get("Location"), `${env.APK_PAGE}?e=wait`);
        assert.equal((await ask(env, { install: b, ip })).kind, token.KIND_GRANT);
        const id = a.slice(0, 12);
        const out = await env.issuer.fetch(post("/v1/devices/remove", deviceBody(env, { install: b, route: `remove:${id}`, extra: { remove: id } }), from));
        assert.equal(out.status, 200);
        const to = (await env.issuer.fetch(formFrom(CODE, ip))).headers.get("Location");
        assert.ok(to && !to.includes("?e="), to);
        // Its own limits stay.
        assert.equal((await ask(env, { install: b, ip })).status, 200); // (the sign-out let this device ask again at once)
        assert.equal((await ask(env, { install: b, ip })).status, 429);
    });

test("the download: only a known code is counted per day, its sixth try is `busy`; a replaced code is an unknown one", async () => {
    const env = await setup({ releases: RELEASES });
    const counted = () => [...env.storage.map.keys()].filter((k) => k.startsWith("r:apkCodeDay:"));
    const where = async (code) => {
        env.clock += 61000;
        return (await env.issuer.fetch(form(code))).headers.get("Location");
    };
    assert.equal(await where(NOBODY), `${env.APK_PAGE}?e=code`);
    assert.deepEqual(counted(), []);
    for (let i = 0; i < 5; ++i) assert.ok(!(await where(CODE)).includes("?e="));
    assert.equal(await where(CODE), `${env.APK_PAGE}?e=busy`);
    assert.equal(counted().length, 1);
    await rotate(env, NEW_CODE);
    assert.equal(await where(CODE), `${env.APK_PAGE}?e=code`);
    assert.ok(!(await where(NEW_CODE)).includes("?e="));
});

test("a good signed request gets through from an address held back; a repeated, stale or badly signed one doesn't", async () => {
    const env = await setup();
    const ip = "198.51.100.5", from = { "CF-Connecting-IP": ip };
    const send = async (path, body) => (await env.issuer.fetch(post(path, await body, from))).status;
    const codeHash = await sha256Hex(normalizeCode(NEW_CODE));
    await guess(env, ip, 11);
    const good = await enrolBody(env, { codeHash, customer: "cus_TestMember02" });
    assert.equal(await send("/v1/enrol", good), 200);
    assert.equal(await send("/v1/report", opBody(env, "report")), 200);
    assert.equal(await send("/v1/enrol", good), 429); // (repeated)
    assert.equal(await send("/v1/enrol", enrolBody(env, { codeHash, customer: "cus_TestMember02", ts: env.clock / 1000 - 301 })), 429);
    assert.equal(await send("/v1/enrol", enrolBody(env, { codeHash, customer: "cus_TestMember02", key: env.signing.privateKey })), 429);
    assert.equal(await send("/v1/enrol", "{}"), 429);
});

test("bad signed requests count as wrong tries: more than ten in an hour and the address waits", async () => {
    const env = await setup();
    const ip = "198.51.100.6", from = { "CF-Connecting-IP": ip };
    const good = await enrolBody(env, { codeHash: await sha256Hex(normalizeCode(NEW_CODE)), customer: "cus_TestMember02" });
    const send = async (body) => (await env.issuer.fetch(post("/v1/enrol", body, from))).status;
    assert.equal(await send(good), 200);
    for (const [body, status] of [[good, 403], ["{}", 400]])
        for (let i = 0; i < (status === 403 ? 5 : 6); ++i) {
            env.clock += 20000;
            assert.equal(await send(body), status);
        }
    assert.equal(await send("{}"), 429);
});

test("the enrol key's own bound: 200 enrol and rotate a day over all addresses, reports not counted", async () => {
    const env = await setup(); // (the 1st)
    const body = async (i) => enrolBody(env, { codeHash: await sha256Hex(`code ${i}`), customer: CUS, op: i % 2 ? "rotate" : "enrol" });
    for (let i = 2; i <= 201; ++i) {
        const res = await env.issuer.fetch(post("/v1/enrol", await body(i), { "CF-Connecting-IP": `198.51.100.${i % 50}` }));
        assert.equal(res.status, i <= 200 ? 200 : 429, `request ${i}`);
    }
    assert.equal((await env.issuer.fetch(post("/v1/report", await opBody(env, "report")))).status, 200);
    env.clock += 86400 * 1000;
    assert.equal((await env.issuer.fetch(post("/v1/enrol", await body(202)))).status, 200);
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
        assert.deepEqual(withCustomer.sort(), ["c", "d", "u"]);
        // The sweep drops expired limits, nonces and salts.
        env.clock += 3 * 86400 * 1000;
        await env.issuer.alarm();
        assert.ok([...env.storage.map.keys()].every((k) => /^(c|u|m|d):/.test(k)));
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
    // An address held back for wrong codes still gets the file with a good link, and nothing with a bad one.
    const there = "198.51.100.4";
    await guess(env, there, 11);
    const fresh = (await env.issuer.fetch(formFrom(CODE, there))).headers.get("Location");
    const from = (path) => env.issuer.fetch(new Request(`https://member.sculptforge.app${path}`, { headers: { "CF-Connecting-IP": there } }));
    assert.equal((await from(fresh)).status, 200);
    assert.equal((await from(`${fresh}x`)).status, 429);
    for (let i = 2; i <= 20; ++i) assert.equal((await from(fresh)).status, 200);
    assert.equal((await from(fresh)).status, 429); // (the 21st)
    env.clock += 301 * 1000;
    assert.equal((await from(fresh)).status, 429); // (expired: the address's limits again)
    assert.equal((await get(link)).status, 403); // (expired)
    // An unknown code never gets a link; an empty bucket says so.
    assert.equal((await env.issuer.fetch(form("AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA"))).headers.get("Location"), "https://sculptforge.app/android-members.html?e=code");
    objects.clear();
    env.clock += 61000;
    assert.equal((await env.issuer.fetch(form(CODE))).headers.get("Location"), "https://sculptforge.app/android-members.html?e=none");
});

test("a replaced code: its devices are refused with the member's id, the new code works at once with its own devices", async () => {
    const env = await setup();
    env.MAX_DEVICES = 3;
    const installs = ["1", "2", "3"].map((c) => c.repeat(64));
    let member;
    assert.ok(REPLACED_KEEP_S > token.OWN_LIFETIME); // (longer than anything made with the old code lasts)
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
    env.clock += 2 * 86400 * 1000;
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
    env.subs[CUS] = [sub({ current_period_end: T + 160 * DAY })]; // (months on: still a member)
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
    env.MAX_DEVICES = 3;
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

test("the device limit: MAX_DEVICES 1 to 10, missing or bad means 2", async () => {
    for (const [value, limit] of [[1, 1], ["2", 2], [10, 10], [undefined, 2], ["", 2], [0, 2], [11, 2], [-1, 2], [2.5, 2], ["two", 2],
        [" 3", 2], [true, 2], [null, 2]])
        assert.equal(deviceLimit({ MAX_DEVICES: value }), limit, JSON.stringify(value));
    const env = await setup();
    env.MAX_DEVICES = "lots";
    for (const c of ["1", "2"]) {
        env.clock += 61000;
        assert.equal((await ask(env, { install: c.repeat(64) })).kind, token.KIND_GRANT);
    }
    env.clock += 61000;
    assert.equal((await ask(env, { install: "4".repeat(64) })).status, 409);
});

test("six new devices per member in 90 days: a 7th is turned away, also across a code change; those signed in go on", async () => {
    assert.equal(MAX_NEW_DEVICES, 6);
    const env = await setup();
    env.MAX_DEVICES = 2;
    const d = ["1", "2", "3", "4", "5", "6", "7"].map((x) => x.repeat(64));
    const at = (install, code = CODE) => { env.clock += 61000; return ask(env, { install, code }); };
    const start = env.clock;
    assert.equal((await at(d[0])).kind, token.KIND_GRANT);
    assert.equal((await at(d[1])).kind, token.KIND_GRANT);
    for (const [now, out] of [[2, 0], [3, 1]]) { // (passed around: one out, one in)
        assert.equal((await at(d[now])).status, 409);
        assert.equal((await signOut(env, d[now], d[out])).status, 200);
        assert.equal((await ask(env, { install: d[now] })).kind, token.KIND_GRANT);
    }
    assert.equal(await rotate(env, NEW_CODE), 200); // a new code empties the list of devices, not the count
    assert.equal((await at(d[4], NEW_CODE)).kind, token.KIND_GRANT);
    assert.equal((await at(d[5], NEW_CODE)).kind, token.KIND_GRANT);
    assert.equal((await at(d[6], NEW_CODE)).status, 423); // (told so at once: nobody is signed out for nothing)
    assert.equal((await at(d[4], NEW_CODE)).kind, token.KIND_GRANT); // signed in: goes on
    assert.equal((await signOut(env, d[3], d[5], { code: NEW_CODE })).status, 200);
    assert.equal((await at(d[3], NEW_CODE)).kind, token.KIND_GRANT); // one of the six again: not a new one
    assert.equal((await signOut(env, d[6], d[4], { code: NEW_CODE })).status, 200);
    assert.equal((await at(d[6], NEW_CODE)).status, 423); // (a free place doesn't help)
    env.clock = start + NEW_DEVICES_S * 1000 + 62000; // the first one is 90 days old
    env.subs[CUS] = [sub({ current_period_end: T + 400 * DAY })];
    assert.equal((await at(d[6], NEW_CODE)).kind, token.KIND_GRANT);
    const listed = () => env.storage.map.get(`d:${CUS}`).list.map((x) => x.h);
    await env.issuer.alarm();
    assert.equal(listed().includes(d[0]), false); // (each one is forgotten after its own 90 days)
    assert.equal(listed().includes(d[6]), true);
    env.clock += 200 * DAY * 1000;
    await env.issuer.alarm();
    assert.equal([...env.storage.map.keys()].some((k) => k.startsWith("d:")), false); // (kept 90 days, not longer)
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

// --- "Yearly members keep the app" (KEEPER) ---

let serial = 0;
const PRICES = { month: "price_month1", year: "price_year1" };
// A line of a plan (the yearly membership unless told otherwise).
const line = (interval, amount, o = {}) => ({ type: "subscription", proration: false, currency: "usd", quantity: 1, amount,
    price: { id: PRICES[interval], product: "prod_member", currency: "usd", recurring: { interval, interval_count: 1 } }, ...o });
// A paid Stripe invoice for one period of a plan, as the pinned API version lists it.
function invoice(interval, { amount = 4800, at = T - 40 * DAY, charge = {}, lines, ...o } = {}) {
    const n = ++serial;
    const paid = o.amount_paid ?? amount;
    return {
        id: `in_${n}`, status: "paid", currency: "usd", paid_out_of_band: false, amount_paid: paid, total: paid, post_payment_credit_notes_amount: 0,
        charge: paid > 0 ? { id: `ch_${n}`, created: at, status: "succeeded", currency: "usd", captured: true, livemode: true, amount_captured: paid,
            amount_refunded: 0, refunded: false, disputed: false, ...charge } : null,
        lines: { has_more: false, data: lines || [line(interval, amount)] },
        ...o,
    };
}
const ENDED = [sub({ status: "canceled", current_period_end: T - DAY })];
async function yearlyEnv(invoices, { subs = ENDED, on = "1" } = {}) {
    const env = await setup();
    env.KEEPER = on;
    env.YEARLY_PRICES = PRICES.year;
    env.subs[CUS] = subs;
    env.invoices[CUS] = invoices;
    return env;
}
const next = (env, o) => { env.clock += 61000; return ask(env, o); };
const onRecord = (env) => env.storage.map.get(`y:${CUS}`);
const theirs = (t) => t.kind === token.KIND_OWN || (t.kind === token.KIND_GRANT && (t.flags & token.FLAG_OWNED) !== 0);

test("yearly paid: a member's grant says the app is theirs, and it stays theirs after the plan's end, 90 days at a time", async () => {
    const inv = invoice("year");
    const env = await yearlyEnv([inv], { subs: [sub()] });
    let t = await ask(env);
    assert.equal(t.kind, token.KIND_GRANT);
    assert.equal(t.flags, token.FLAG_RENEWING | token.FLAG_OWNED);
    assert.deepEqual(onRecord(env), { pay: inv.charge.id, at: inv.charge.created }); // (the payment and its date, nothing more)
    env.subs[CUS] = [sub({ cancel_at_period_end: true })];
    assert.equal((await next(env)).flags, token.FLAG_OWNED);
    env.subs[CUS] = ENDED;
    t = await next(env);
    assert.equal(t.kind, token.KIND_OWN);
    assert.equal(t.signed, true);
    assert.equal(t.flags, 0);
    assert.equal(token.OWN_LIFETIME, 90 * DAY);
    assert.equal(t.exp - t.iat, token.OWN_LIFETIME);
    env.subs[CUS] = []; // (years later: nothing left but the payment)
    env.clock += 900 * DAY * 1000;
    assert.equal((await next(env)).kind, token.KIND_OWN);
});

test("a yearly trial, a $0 or credit-covered year, a hand-marked or test payment and a monthly plan earn nothing", async () => {
    const year = line("year", 4800);
    const cases = {
        trial: invoice("year", { amount: 0 }),
        free: invoice("year", { amount_paid: 0 }),
        credit: invoice("year", { amount_paid: 500, lines: [year, { type: "invoiceitem", proration: false, amount: 500, price: {} }] }),
        byHand: invoice("year", { paid_out_of_band: true }),
        testMode: invoice("year", { charge: { livemode: false } }),
        failed: invoice("year", { charge: { status: "failed" } }),
        monthly: invoice("month", { amount: 500 }),
        shop: invoice("year", { lines: [{ type: "invoiceitem", proration: false, amount: 4800, price: { recurring: null } }] }),
        proration: invoice("year", { lines: [{ ...year, proration: true }] }),
    };
    for (const [name, inv] of Object.entries(cases)) {
        const env = await yearlyEnv([inv]);
        assert.equal((await ask(env)).kind, token.KIND_REVOKED, name);
        assert.equal(onRecord(env), undefined, name);
    }
    const env = await yearlyEnv(Array.from({ length: 12 }, () => invoice("month", { amount: 500 })), { subs: [sub()] });
    assert.equal((await ask(env)).flags, token.FLAG_RENEWING | token.FLAG_NOT_OWNED); // (twelve paid months are no year)
});

test("less than the full price in money earns nothing: coupons, balance, credit grants, a lower line, an unpaid credit", async () => {
    const year = line("year", 4800), credit = line("month", -300, { proration: true });
    const cases = {
        coupon100: [invoice("year", { amount_paid: 0, total_discount_amounts: [{ amount: 4800 }] }), 0],
        coupon: [invoice("year", { amount_paid: 2400, total_discount_amounts: [{ amount: 2400 }] }), 1],
        couponId: [invoice("year", { discounts: ["di_1"] }), 1],
        oldCoupon: [invoice("year", { discount: { id: "di_1" } }), 1],
        lineCoupon: [invoice("year", { lines: [{ ...year, discount_amounts: [{ amount: 1 }] }] }), 1],
        balance: [invoice("year", { amount_paid: 100, total: 4800 }), 1],
        balanceHiddenByTax: [invoice("year", { amount_paid: 4800, total: 5280 }), 1],
        creditGrant: [invoice("year", { total_pretax_credit_amounts: [{ amount: 4700, type: "credit_balance_transaction" }] }), 1],
        lowered: [invoice("year", { amount: 100, lines: [line("year", 100, { price: { ...year.price, unit_amount: 4800 } })] }), 1],
        otherCurrency: [invoice("year", { lines: [{ ...year, currency: "jpy" }] }), 1],
        manualCredit: [invoice("year", { amount_paid: 100, lines: [year, { type: "invoiceitem", proration: false, amount: -4700, price: {} }] }), 1],
        creditFromNowhere: [invoice("year", { amount_paid: 4500, lines: [credit, year] }), 1],
    };
    for (const [name, [inv, counted]] of Object.entries(cases)) {
        const env = await yearlyEnv([inv]);
        const dry = await (await env.issuer.fetch(post("/v1/report", await opBody(env, "yearly")))).json();
        assert.deepEqual([dry.earned, dry.none, dry.discounted], [0, 1, counted], name);
        assert.equal((await ask(env)).kind, token.KIND_REVOKED, name);
        assert.equal(onRecord(env), undefined, name);
    }
    // The credit of an earlier plan that was itself discounted or returned is no money either.
    for (const bad of [{ discounts: ["di_1"] }, { charge: { amount_refunded: 500 } }, { amount_paid: 200 }]) {
        const env = await yearlyEnv([invoice("year", { amount_paid: 4500, lines: [credit, year] }), invoice("month", { amount: 500, at: T - 60 * DAY, ...bad })]);
        assert.equal((await ask(env)).kind, token.KIND_REVOKED, JSON.stringify(bad));
    }
    const taxed = await yearlyEnv([invoice("year", { amount_paid: 5280 })]); // (tax on top is fine)
    assert.equal((await ask(taxed)).kind, token.KIND_OWN);
});

test("only the membership's own yearly prices count; without a good list nothing can be read", async () => {
    const other = invoice("year", { lines: [line("year", 4800, { price: { id: "price_other1", product: "prod_other", currency: "usd", recurring: { interval: "year", interval_count: 1 } } })] });
    const env = await yearlyEnv([other]);
    assert.equal((await ask(env)).kind, token.KIND_REVOKED);
    env.YEARLY_PRICES = "price_x001, prod_other"; // (by product too)
    assert.equal((await next(env)).kind, token.KIND_OWN);
    for (const list of [undefined, "", " , ", "price_year1,oops", "cus_TestMember01"]) {
        const bad = await yearlyEnv([invoice("year")]);
        bad.YEARLY_PRICES = list;
        assert.equal(yearlyPrices(bad), null);
        assert.equal((await ask(bad)).status, 503, String(list));
        assert.equal(onRecord(bad), undefined);
    }
});

test("any refund or credit note takes it back, in part too, unless another paid year remains", async () => {
    const first = invoice("year", { at: T - 500 * DAY }), second = invoice("year", { at: T - 100 * DAY });
    const env = await yearlyEnv([second, first]);
    assert.equal((await ask(env)).kind, token.KIND_OWN);
    assert.equal(onRecord(env).pay, first.charge.id);
    first.charge.amount_refunded = 1;
    assert.equal((await next(env)).kind, token.KIND_OWN);
    assert.equal(onRecord(env).pay, second.charge.id);
    second.post_payment_credit_notes_amount = 1;
    assert.equal((await next(env)).kind, token.KIND_REVOKED);
    assert.equal(onRecord(env), undefined);
    const whole = await yearlyEnv([invoice("year", { charge: { refunded: true } })]);
    assert.equal((await ask(whole)).kind, token.KIND_REVOKED);
});

test("a chargeback: it doesn't count while open or once lost, also when it did before; won, it counts again", async () => {
    const inv = invoice("year");
    const env = await yearlyEnv([inv]);
    assert.equal((await ask(env)).kind, token.KIND_OWN);
    inv.charge.disputed = true;
    for (const [states, kind] of [[["needs_response"], token.KIND_REVOKED], [["won"], token.KIND_OWN], [["won", "under_review"], token.KIND_REVOKED],
        [["won", "lost"], token.KIND_REVOKED], [[], token.KIND_REVOKED], [["warning_closed"], token.KIND_OWN], [["lost"], token.KIND_REVOKED]]) {
        env.disputes[inv.charge.id] = states.map((status) => ({ status }));
        assert.equal((await next(env)).kind, kind, states.join());
        assert.equal(!!onRecord(env), kind === token.KIND_OWN);
    }
});

test("monthly to yearly and back: the paid year counts, whatever the plan is now", async () => {
    const month = invoice("month", { amount: 500, at: T - 60 * DAY });
    const env = await yearlyEnv([month], { subs: [sub()] });
    assert.equal(theirs(await ask(env)), false);
    const credit = line("month", -300, { proration: true });
    const year = line("year", 4800);
    env.invoices[CUS] = [invoice("year", { amount_paid: 4500, lines: [credit, year] }), month];
    assert.equal(theirs(await next(env)), true);
    env.invoices[CUS] = [invoice("month", { amount: 500, amount_paid: 0 }), ...env.invoices[CUS]]; // (the month after, from credit)
    assert.equal(theirs(await next(env)), true);
    env.subs[CUS] = ENDED;
    assert.equal((await next(env)).kind, token.KIND_OWN);
});

test("asked again, or first asked after everything happened: the same answer and the same record", async () => {
    const lost = invoice("year", { at: T - 300 * DAY, charge: { refunded: true } }), kept = invoice("year", { at: T - 200 * DAY });
    const late = await yearlyEnv([kept, lost]);
    const early = await yearlyEnv([{ ...lost, charge: { ...lost.charge, refunded: false } }]);
    assert.equal((await ask(early)).kind, token.KIND_OWN);
    early.invoices[CUS] = [lost, kept]; // (and in another order)
    for (const env of [late, early]) {
        assert.equal((await next(env)).kind, token.KIND_OWN);
        assert.equal((await next(env)).kind, token.KIND_OWN);
        assert.deepEqual(onRecord(env), { pay: kept.charge.id, at: kept.charge.created });
    }
});

test("an error is neither yes nor no: a member's grant says unchecked, anyone else hears 503, on record or not", async () => {
    for (const fail of [500, 403, 429]) {
        for (const known of [true, false]) {
            const env = await yearlyEnv([invoice("year")]);
            if (known) assert.equal((await ask(env)).kind, token.KIND_OWN);
            env.invoicesFail = fail;
            assert.equal((await next(env)).status, 503, `ended, ${fail}`); // (the record never renews what may have been returned)
            env.subs[CUS] = [sub()];
            assert.equal((await next(env)).flags, token.FLAG_RENEWING | token.FLAG_OWN_UNCHECKED);
            assert.equal(!!onRecord(env), known);
        }
    }
    const cut = await yearlyEnv([invoice("month")]);
    cut.invoices[CUS][0].lines = { has_more: true, data: [] };
    assert.equal((await ask(cut)).status, 503);
    // A whole history without a good year is a no, whatever the record says.
    const env = await yearlyEnv([invoice("year")]);
    assert.equal((await ask(env)).kind, token.KIND_OWN);
    env.invoices[CUS] = [];
    assert.equal((await next(env)).kind, token.KIND_REVOKED);
    assert.equal(onRecord(env), undefined);
});

test("a year past the first page is found; past the last page it is unreadable, not no", async () => {
    const months = (n) => Array.from({ length: n }, () => invoice("month", { amount: 500 }));
    const env = await yearlyEnv([...months(150), invoice("year")]);
    assert.equal((await ask(env)).kind, token.KIND_OWN);
    assert.equal((await ask(await yearlyEnv([...months(501), invoice("year")]))).status, 503);
});

test("nothing the app sends earns it, and the device limit holds for owners too", async () => {
    const env = await yearlyEnv([]);
    const res = await env.issuer.fetch(post("/v1/token", deviceBody(env, { extra: { yearly: true } })));
    assert.equal(res.status, 400);
    env.MAX_DEVICES = 1;
    env.invoices[CUS] = [invoice("year")];
    assert.equal((await next(env)).kind, token.KIND_OWN);
    assert.equal((await next(env, { install: "b".repeat(64) })).status, 409);
});

test("KEEPER off: nothing is read or recorded, answers are the membership's; a record made before says unread", async () => {
    const env = await yearlyEnv([invoice("year")], { on: "0", subs: [sub()] });
    assert.equal((await ask(env)).flags, token.FLAG_RENEWING);
    env.subs[CUS] = ENDED;
    assert.equal((await next(env)).kind, token.KIND_REVOKED);
    assert.equal(onRecord(env), undefined);
    assert.equal(env.calls.some((c) => c.url.includes("/v1/invoices")), false);
    env.storage.map.set(`y:${CUS}`, { pay: "ch_x", at: T });
    assert.equal((await next(env)).status, 503);
    env.subs[CUS] = [sub()];
    assert.equal((await next(env)).flags, token.FLAG_RENEWING | token.FLAG_OWN_UNCHECKED);
});

test("op yearly: signed only, a dry run writes nothing, applying records it, and only counts come back", async () => {
    const env = await yearlyEnv([invoice("year")]);
    const monthly = "cus_TestMember02";
    await env.issuer.fetch(post("/v1/enrol", await enrolBody(env, { codeHash: await sha256Hex(normalizeCode(NEW_CODE)), customer: monthly })));
    env.invoices[monthly] = [invoice("month", { amount: 500 })];
    const run = async (more) => {
        const res = await env.issuer.fetch(post("/v1/report", await opBody(env, "yearly", more)));
        assert.equal(res.status, 200);
        const body = await res.text();
        assert.equal(/cus_|ch_|in_/.test(body), false);
        return JSON.parse(body);
    };
    const counts = { members: 2, checked: 2, already: 0, earned: 1, removed: 0, none: 1, unreadable: 0, discounted: 0, prices: 1, next: null };
    assert.deepEqual(await run({}), { applied: false, ...counts });
    assert.deepEqual(await run({ apply: "yes" }), { applied: false, ...counts });
    assert.equal(onRecord(env), undefined);
    assert.deepEqual(await run({ apply: true }), { applied: true, ...counts });
    assert.ok(onRecord(env));
    assert.deepEqual(await run({ apply: true }), { applied: true, ...counts, already: 1, earned: 0 });
    assert.deepEqual(await run({ from: 2 }), { applied: false, ...counts, checked: 0, earned: 0, none: 0 });
    assert.equal((await env.issuer.fetch(post("/v1/report", '{"op":"yearly","apply":true}'))).status, 400);
    env.invoicesFail = 403;
    assert.equal((await run({})).unreadable, 2);
    const report = await (await env.issuer.fetch(post("/v1/report", await opBody(env, "report")))).json();
    assert.equal(report.yearly_denied, 2);
    assert.equal(report.yearly_unread, undefined);
});

test("an unreadable yearly answer is counted on its own, apart from a refused key, and keeps its answer", async () => {
    const report = async (env) => (await env.issuer.fetch(post("/v1/report", await opBody(env, "report")))).json();
    const env = await yearlyEnv([invoice("year")], { subs: [sub()] });
    env.invoicesFail = 500; // (any Stripe error but 401 / 403)
    assert.equal((await ask(env)).flags, token.FLAG_RENEWING | token.FLAG_OWN_UNCHECKED);
    env.YEARLY_PRICES = ""; // (no prices: nobody can be read)
    assert.equal((await next(env)).flags, token.FLAG_RENEWING | token.FLAG_OWN_UNCHECKED);
    const r = await report(env);
    assert.equal(r.yearly_unread, 2);
    assert.equal(r.yearly_denied, undefined);
    env.invoicesFail = 0;
    env.YEARLY_PRICES = PRICES.year;
    assert.equal((await next(env)).flags, token.FLAG_RENEWING | token.FLAG_OWNED);
    assert.equal((await report(env)).yearly_unread, 2); // (a good read adds nothing)
});

test("the APK download stays open to a yearly member after the plan ends, and to nobody else", async () => {
    const page = (env) => env.issuer.fetch(post("/v1/apk", new URLSearchParams({ code: CODE }).toString(),
        { Origin: "https://sculptforge.app", "Content-Type": "application/x-www-form-urlencoded" }));
    const releases = [{ assets: [{ id: 7, name: "SculptForge-0.16.0-android-arm64-v8a.apk" }] }];
    for (const [invoices, ok] of [[[invoice("year")], true], [[invoice("month")], false]]) {
        const env = await yearlyEnv(invoices);
        env.releases = releases;
        const to = (await page(env)).headers.get("Location");
        assert.equal(to.startsWith("https://objects.githubusercontent.com/"), ok, to);
    }
});
