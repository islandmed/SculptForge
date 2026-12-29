// One-time codes (ONE_TIME = "1"): one new device per code, an end date, the list the onboarding tool mails from, and the way back.
// Every member here is made up.
import { test } from "node:test";
import assert from "node:assert/strict";
import { webcrypto } from "node:crypto";
import * as token from "../src/token.js";
import { normalizeCode, sha256Hex, CODE_LIFE_S, OLD_CODE_LIFE_S, MAIL_GAP_S, MAIL_MAX, MAX_CODES, MIN_TOKEN_MS } from "../src/index.js";
import { fakeEnv, enrolBody, device, opBody } from "./fake-env.mjs";

const T = 1800000000, DAY = 86400;
const CUS = "cus_TestMember01", IP = "203.0.113.7", NOBODY = "0".repeat(32);
const OLD = "7K3M9-QXW2R-HT5VB-8NC4D-ZJ6FG1", UNKNOWN = "AAAAA-AAAAA-AAAAA-AAAAA-AAAAAA";
const code = (n) => `BBBBB-CCCCC-DDDDD-EEEEE-FFFF${String(n).padStart(2, "0")}`;
const [A, B, C, D] = ["1", "2", "3", "4"].map((c) => c.repeat(64));
const pass = (env, s = 61) => (env.clock += s * 1000);
const hash = (c) => sha256Hex(normalizeCode(c));
const rec = async (env, c) => env.storage.map.get(`c:${await hash(c)}`);

function post(path, body, headers = {}) {
    return new Request(`https://member.sculptforge.app${path}`, { method: "POST", body, headers: { "CF-Connecting-IP": IP, ...headers } });
}
function body(env, { code: c, install, route = "token", name = "Pixel 10", signer = install, extra = {} }) {
    const ts = Math.floor(env.clock / 1000);
    return JSON.stringify({ code: c, install_hash: install, app_version: "0.16.0", device_key: device(signer).key, device_name: name, ts, sig: device(signer).sign(route, ts), ...extra });
}
// { status, kind, sub } of a sign-in; the raw answer's length too, so two refusals can be compared.
async function ask(env, c, install, { ip = IP, ...o } = {}) {
    const res = await env.issuer.fetch(post("/v1/token", body(env, { code: c, install, ...o }), { "CF-Connecting-IP": ip }));
    const raw = await res.text();
    if (res.status !== 200) return { status: res.status };
    const b = Buffer.from(raw, "base64url");
    return { status: 200, kind: b[6], sub: b.subarray(8, 24).toString("hex"), flags: b[7], length: raw.length, type: res.headers.get("Content-Type") };
}
const granted = async (...a) => assert.equal((await ask(...a)).kind, token.KIND_GRANT);
async function refusedAsUnknown(env, c, install, o) {
    const got = await ask(env, c, install, o);
    const other = await ask(env, UNKNOWN, webcrypto.randomUUID().replace(/-/g, "").repeat(2), { ip: "198.51.100.77" });
    assert.deepEqual(got, other);
    assert.equal(got.kind, token.KIND_REVOKED);
    assert.equal(got.sub, NOBODY);
}
async function enrol(env, c, op = "enrol", customer = CUS) {
    return (await env.issuer.fetch(post("/v1/enrol", await enrolBody(env, { codeHash: await hash(c), customer, op })))).status;
}
async function op(env, name, more) {
    const res = await env.issuer.fetch(post("/v1/report", await opBody(env, name, more)));
    return res.status === 200 ? res.json() : res.status;
}
const signOut = async (env, c, install, target, o = {}) => (await env.issuer.fetch(post("/v1/devices/remove",
    body(env, { code: c, install, route: `remove:${target.slice(0, 12)}`, extra: { remove: target.slice(0, 12) }, ...o })))).status;
async function fresh(ONE_TIME = "1") {
    const env = await fakeEnv({ subs: { [CUS]: [{ status: "active", cancel_at_period_end: false, cancel_at: null, current_period_end: T + 400 * DAY }] } });
    env.ONE_TIME = ONE_TIME;
    return env;
}
// A member from before: a lasting code, signed in on `installs`, then the switch.
async function before(...installs) {
    const env = await fresh("0");
    assert.equal(await enrol(env, OLD), 200);
    for (const i of installs) { await granted(env, OLD, i); pass(env); }
    env.ONE_TIME = "1";
    return env;
}

test("a new code opens one device, then no other; the device goes on with it, long after its end", async () => {
    const env = await fresh();
    assert.equal(await enrol(env, code(1)), 200);
    await granted(env, code(1), A);
    pass(env);
    await refusedAsUnknown(env, code(1), B);
    for (let i = 0; i < 40; ++i) { pass(env, 10 * DAY); await granted(env, code(1), A); if (env.clock / 1000 > T + 380 * DAY) break; }
    assert.equal((await rec(env, code(1))).installs.length, 1);
});

test("a code nobody used ends after 7 days", async () => {
    const env = await fresh();
    await enrol(env, code(1));
    await enrol(env, code(2), "next");
    pass(env, CODE_LIFE_S - 1);
    await granted(env, code(1), A);
    pass(env, 1);
    await refusedAsUnknown(env, code(2), B);
});

test("only a sign-in uses it up: not Stripe being down, an ended membership, the device limit or the new-device limit", async () => {
    const env = await fresh();
    await enrol(env, code(1));
    env.stripeDown = true;
    assert.equal((await ask(env, code(1), A)).status, 503);
    env.stripeDown = false;
    pass(env);
    const paid = env.subs[CUS];
    env.subs[CUS] = [];
    assert.equal((await ask(env, code(1), A)).kind, token.KIND_REVOKED);
    env.subs[CUS] = paid;
    pass(env);
    await granted(env, code(1), A);
    for (const [n, i] of [[2, B], [3, C]]) { pass(env); assert.equal(await enrol(env, code(n), "next"), 200); if (n === 2) await granted(env, code(n), i); }
    pass(env);
    assert.equal((await ask(env, code(3), C)).status, 409); // (all their codes' devices count)
    assert.equal((await rec(env, code(3))).spent, undefined);
    assert.equal(await signOut(env, code(3), C, A), 200);
    await granted(env, code(3), C);
    pass(env);
    assert.equal((await ask(env, code(1), A)).kind, token.KIND_REVOKED); // (the one signed out, on another code)
    const cust = env.storage.map.get(`u:${CUS}`).sub;
    pass(env);
    assert.equal((await ask(env, code(1), A)).sub, cust);   // (with the member's id: it ends that pass)
});

test("the same device asking again after an answer that got lost is in, and is no second device", async () => {
    const env = await fresh();
    await enrol(env, code(1));
    await env.issuer.fetch(post("/v1/token", body(env, { code: code(1), install: A }))); // (its answer never arrives)
    pass(env);
    await granted(env, code(1), A);
    assert.equal((await rec(env, code(1))).installs.length, 1);
    pass(env);
    assert.equal((await ask(env, code(1), A, { signer: B })).status, 403); // (a copied install id with another key isn't that device)
});

test("two new devices at the same moment: one gets in", async () => {
    const env = await fresh();
    await enrol(env, code(1));
    const real = env.issuer.fetchImpl;
    let other;
    env.issuer.fetchImpl = async (...a) => { // while Stripe is asked for A, B signs in
        env.issuer.fetchImpl = real;
        other ??= await ask(env, code(1), B);
        return real(...a);
    };
    const first = await ask(env, code(1), A);
    assert.equal(other.kind, token.KIND_GRANT);
    assert.deepEqual([first.kind, first.sub], [token.KIND_REVOKED, NOBODY]);
    assert.deepEqual((await rec(env, code(1))).installs.map((i) => i.h), [B]);
});

test("used, expired and unknown: the same answer, the same least time, the same limits", async () => {
    const env = await fresh();
    await enrol(env, code(1));
    await enrol(env, code(2), "next");
    await granted(env, code(1), A);
    pass(env, CODE_LIFE_S);
    await refusedAsUnknown(env, code(1), B);
    await refusedAsUnknown(env, code(2), C);
    const statuses = async (c, ip) => {
        const out = [];
        for (let i = 0; i < 14; ++i) { if (i % 5 === 0) pass(env); out.push((await ask(env, c, String(i % 10).repeat(63) + "f", { ip })).status); }
        return out.join();
    };
    const unknown = await statuses(UNKNOWN, "198.51.100.1");
    assert.match(unknown, /429/);
    assert.equal(await statuses(code(1), "198.51.100.2"), unknown);
    pass(env, DAY);
    assert.equal(await statuses(code(2), "198.51.100.3"), unknown);
    // The member's own device isn't held back by such an address.
    pass(env);
    await granted(env, code(1), A, { ip: "198.51.100.2" });
    delete env.NO_PAD;
    env.issuer.now = () => Date.now();
    for (const c of [code(1), UNKNOWN]) {
        const started = Date.now();
        await env.issuer.fetch(post("/v1/token", body(env, { code: c, install: D })));
        assert.ok(Date.now() - started >= MIN_TOKEN_MS - 5);
    }
});

test("a code from before: its devices go on, it opens one more and then none, and the member is due a new one", async () => {
    const env = await before(A);
    await granted(env, OLD, A);
    assert.deepEqual((await op(env, "due")).due, []); // (nobody is mailed for nothing)
    pass(env);
    await granted(env, OLD, B, { name: "Tab S9" });
    assert.deepEqual(await op(env, "due"), { due: [{ customer: CUS, code: true, owned: false, devices: [{ name: "Tab S9", day: T - (T % DAY) }] }], capped: [] });
    pass(env);
    await refusedAsUnknown(env, OLD, C);
    pass(env);
    await granted(env, OLD, A);
    await granted(env, OLD, B);
});

test("a code from before opens nothing 30 days after the switch; its devices still go on", async () => {
    const env = await before(A);
    await granted(env, OLD, A);
    pass(env, OLD_CODE_LIFE_S);
    await refusedAsUnknown(env, OLD, B);
    pass(env);
    await granted(env, OLD, A);
    assert.equal((await op(env, "due")).due[0].code, true);
});

test("a code from before can't sign anybody out, nor show who is signed in; a device signed in can", async () => {
    const env = await before(A, B);
    const asked = env.calls.length;
    await refusedAsUnknown(env, OLD, C);         // (at the limit: no list)
    assert.equal(env.calls.length, asked);        // (and Stripe isn't asked, which would take longer)
    assert.equal(await signOut(env, OLD, C, A), 404);
    assert.equal(await signOut(env, OLD, A, B, { signer: C }), 403);
    assert.equal((await rec(env, OLD)).installs.length, 2);
    assert.equal(await enrol(env, code(1), "next"), 200);
    pass(env);
    assert.equal((await ask(env, code(1), C)).status, 409);
    assert.equal(await signOut(env, code(1), C, A), 200);
    await granted(env, code(1), C);
    pass(env);
    assert.equal(await signOut(env, code(1), D, B), 404); // (used up)
    assert.equal(await signOut(env, OLD, B, C), 200);
});

test("asking for another code leaves the one already mailed good", async () => {
    const env = await before(A);
    await granted(env, OLD, B);
    assert.equal(await enrol(env, code(1), "next"), 200);
    for (let day = 0; day < 3; ++day) { // a stranger with the old code keeps asking
        pass(env, DAY);
        await ask(env, OLD, D, { ip: "198.51.100.9" });
        assert.equal((await op(env, "due")).due[0].code, true);
        assert.equal(await enrol(env, code(2 + day), "next"), 200);
    }
    pass(env);
    assert.equal(await signOut(env, code(1), C, A), 200);
    await granted(env, code(1), C);
});

test("mails: one a day, five in 30 days, then a person is told; a request nobody answered is dropped", async () => {
    const env = await before(A, B);
    let n = 0;
    for (let days = 0; days < 12; ++days) {
        await ask(env, OLD, D);
        const { due } = await op(env, "due");
        if (due[0]?.code) assert.equal(await enrol(env, code(++n), "next"), 200);
        pass(env, 61);
        await ask(env, OLD, D);
        assert.ok(!(await op(env, "due")).due.some((d) => d.code)); // (not twice a day)
        pass(env, DAY);
    }
    assert.equal(n, MAIL_MAX);
    assert.deepEqual((await op(env, "due")).capped, [CUS]);
    pass(env, 31 * DAY);
    assert.deepEqual(await op(env, "due"), { due: [], capped: [] });
    assert.equal(MAIL_GAP_S, DAY);
});

test("the first evening: a code used up is followed by the next at once; one still unused holds the next for a day", async () => {
    const env = await fresh();
    await enrol(env, code(1)); // (the welcome's)
    await granted(env, code(1), A);
    pass(env);
    await refusedAsUnknown(env, code(1), B);
    assert.equal((await op(env, "due")).due[0].code, true);
    assert.equal(await enrol(env, code(2), "next"), 200);
    pass(env);
    await refusedAsUnknown(env, code(1), B); // (typed again before the mail was read)
    assert.equal((await op(env, "due")).due[0].code, false);
    pass(env);
    await granted(env, code(2), B);
    assert.equal((await op(env, "due")).due[0].code, true); // (used now)
    for (const n of [3, 4, 5]) {
        assert.equal(await enrol(env, code(n), "next"), 200);
        assert.equal(await signOut(env, code(n), n % 2 ? C : D, (await op(env, "signins", { customer: CUS })).devices[0].id.padEnd(64, "0")), 200);
        pass(env);
        await granted(env, code(n), n % 2 ? C : D);
        pass(env);
        await ask(env, code(n), "9".repeat(64));
    }
    const { due, capped } = await op(env, "due"); // (five in 30 days all the same)
    assert.deepEqual([due[0].code, capped], [false, [CUS]]);
});

for (const ONE_TIME of ["0", "1"])
    test(`a signed-in device's later check saves its name and day, switch ${ONE_TIME}`, async () => {
        const env = await fresh(ONE_TIME);
        await enrol(env, code(1));
        await granted(env, code(1), A);
        const first = (await rec(env, code(1))).installs[0].t;
        pass(env, 3 * DAY);
        await granted(env, code(1), A, { name: "Pixel 11" });
        assert.deepEqual((await rec(env, code(1))).installs.map((i) => [i.h, i.n, i.t - first >= 3 * DAY]), [[A, "Pixel 11", true]]);
        // ...also when it types another code of the member: it moves there, and its next check is saved there
        if (ONE_TIME === "1") {
            assert.equal(await enrol(env, code(2), "next"), 200);
            pass(env, DAY);
            await granted(env, code(2), A, { name: "Pixel 12" });
            pass(env, DAY);
            await granted(env, code(2), A, { name: "Pixel 13" });
            assert.equal((await rec(env, code(1))).installs.length, 0);
            assert.deepEqual((await rec(env, code(2))).installs.map((i) => [i.h, i.n, i.t - first >= 5 * DAY]), [[A, "Pixel 13", true]]);
        }
        // What a full member's list shows a new device (409) and the signed list says
        const { devices } = await op(env, "signins", { customer: CUS });
        assert.deepEqual(devices.map((d) => [d.name, d.last_seen >= first + (ONE_TIME === "1" ? 4 : 2) * DAY]), [[ONE_TIME === "1" ? "Pixel 13" : "Pixel 11", true]]);
    });

test("told: what the member was told about goes, what came since stays; drop ends the request", async () => {
    const env = await before(A);
    await granted(env, OLD, B, { name: "Tab S9" });
    assert.equal((await op(env, "told", { customer: CUS, count: 1 })).ok, true);
    let { due } = await op(env, "due");
    assert.deepEqual([due[0].code, due[0].devices], [true, []]);
    await op(env, "told", { customer: CUS, count: 0, drop: true });
    assert.deepEqual((await op(env, "due")).due, []);
    assert.equal(await op(env, "told", { customer: "cus_Nobody001", count: 1 }), 400);
    assert.equal(await op(env, "told", { customer: CUS, count: -1 }), 400);
});

test("next: only with the switch on and for a member of ours; it takes nothing over from anybody", async () => {
    const env = await before(A);
    assert.equal(await enrol(env, code(1), "next", "cus_Stranger01"), 409);
    assert.equal(await enrol(env, OLD, "next", "cus_Stranger01"), 409);
    assert.equal(await enrol(env, code(1), "next"), 200);
    env.ONE_TIME = "0";
    assert.equal(await enrol(env, code(2), "next"), 409);
    assert.deepEqual((await op(env, "due")).due, []);
});

test("rotate still ends everything: every code and every device, and the old codes are refused with the member's id", async () => {
    const env = await before(A);
    await enrol(env, code(1), "next");
    await granted(env, code(1), B);
    assert.equal(await enrol(env, code(2), "rotate"), 200);
    pass(env);
    const sub = env.storage.map.get(`u:${CUS}`).sub;
    for (const [c, i] of [[OLD, A], [code(1), B]]) assert.deepEqual([(await ask(env, c, i)).sub], [sub]);
    assert.equal((await op(env, "signins", { customer: CUS })).devices.length, 0);
    await granted(env, code(2), A);
});

test("a device that types a newer code of its member moves to it and uses nothing up", async () => {
    const env = await before(A);
    await enrol(env, code(1), "next");
    pass(env);
    await granted(env, code(1), A);
    assert.equal((await rec(env, code(1))).spent, undefined);
    assert.equal((await rec(env, OLD)).installs.length, 0);
    pass(env);
    await granted(env, code(1), B);
    pass(env);
    await refusedAsUnknown(env, code(1), C);
});

test("signins and end: a person sees the devices of a member and signs one out", async () => {
    const env = await before(A);
    await granted(env, OLD, B, { name: "Tab S9" });
    const { devices } = await op(env, "signins", { customer: CUS });
    assert.deepEqual(devices.map((d) => [d.id, d.name, d.last_seen % DAY]), [[A.slice(0, 12), "Pixel 10", 0], [B.slice(0, 12), "Tab S9", 0]]);
    assert.equal((await op(env, "end", { customer: CUS, device: B.slice(0, 12) })).ok, true);
    assert.equal(await op(env, "end", { customer: CUS, device: B.slice(0, 12) }), 404);
    assert.equal(await op(env, "end", { customer: CUS, device: "x" }), 400);
    pass(env);
    assert.equal((await ask(env, OLD, B)).kind, token.KIND_REVOKED);
    await granted(env, OLD, A);
});

test("the count holds numbers only, and works before the switch", async () => {
    const env = await before(A);
    env.ONE_TIME = "0";
    assert.deepEqual(await op(env, "codes"), { one_time: false, members: 1, devices: 1, old: 1, good: 0, used: 0, expired: 0 });
    assert.equal(env.storage.map.has("onetime"), false); // (the old codes' 30 days start with the switch, not with the count)
    env.ONE_TIME = "1";
    await granted(env, OLD, B);
    await enrol(env, code(1), "next");
    assert.deepEqual(await op(env, "codes"), { one_time: true, members: 1, devices: 2, old: 0, good: 1, used: 1, expired: 0 });
    pass(env, CODE_LIFE_S);
    const out = await op(env, "codes");
    assert.equal(out.expired, 1);
    assert.ok(Object.values(out).every((v) => typeof v === "number" || typeof v === "boolean"));
    const res = await env.issuer.fetch(post("/v1/report", await enrolBody(env, { codeHash: "0".repeat(64), customer: CUS, op: "codes", key: env.signing.privateKey })));
    assert.equal(res.status, 403);
});

test("a used or expired code still downloads the APK while the membership runs", async () => {
    const env = await fresh();
    env.releases = [{ draft: false, prerelease: false, assets: [{ id: 7, name: "SculptForge-0.16.0-android-arm64-v8a.apk" }] }];
    await enrol(env, code(1));
    await granted(env, code(1), A);
    const to = async (c) => (await env.issuer.fetch(post("/v1/apk", new URLSearchParams({ code: c }).toString(), { Origin: "https://sculptforge.app" }))).headers.get("Location");
    assert.ok(!(await to(code(1))).includes("?e="));
    pass(env, 30 * DAY);
    assert.ok(!(await to(code(1))).includes("?e="));
    env.subs[CUS] = [];
    assert.ok((await to(code(1))).endsWith("?e=code"));
    assert.equal((await rec(env, code(1))).installs.length, 1);
});

test("the way back: with the switch off again nobody is signed out and every code opens devices as before", async () => {
    const env = await before(A);
    await granted(env, OLD, B);
    await enrol(env, code(1), "next");
    env.ONE_TIME = "0";
    pass(env, 40 * DAY);
    await granted(env, OLD, A);
    await granted(env, OLD, B);
    assert.equal((await ask(env, OLD, C)).status, 409);
    assert.equal(await signOut(env, OLD, C, A), 200);
    await granted(env, OLD, C);
    env.ONE_TIME = "1";
    pass(env);
    await granted(env, OLD, C);
});

test("codes are bounded per member; one that holds a device or still opens one is never dropped", async () => {
    const env = await before(A);
    for (let n = 1; n <= MAX_CODES + 6; ++n) {
        await enrol(env, code(n), "next");
        pass(env, 2 * DAY);
    }
    const cust = env.storage.map.get(`u:${CUS}`);
    assert.ok(cust.codes.length <= MAX_CODES);
    assert.equal([...env.storage.map.keys()].filter((k) => k.startsWith("c:")).length, cust.codes.length);
    await granted(env, OLD, A);
    await granted(env, code(MAX_CODES + 5), B);
});

test("what is kept names no code, address or IP", async () => {
    const env = await before(A);
    await granted(env, OLD, B);
    await ask(env, OLD, C);
    const all = JSON.stringify([...env.storage.map]);
    for (const secret of [OLD, normalizeCode(OLD), IP, "@"]) assert.ok(!all.includes(secret), secret);
});
