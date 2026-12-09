#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/ios-testflight-group.py against a fake App Store Connect on 127.0.0.1 (no Apple, no secrets): the token's signature is
# verified with the key's public half, a first run creates the "Core team" group, adds the testers (an unknown user is logged and
# skipped), answers export compliance, writes What to test and adds the build; a second run writes nothing; an INVALID build and a
# build that never leaves PROCESSING fail with their own exit codes; nothing printed holds the issuer id, the key or the token.
import importlib.util
import io
import json
import os
import re
import subprocess
import sys
import tempfile
import threading
from contextlib import redirect_stderr, redirect_stdout
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("tfg", os.path.join(HERE, "..", "scripts", "ios-testflight-group.py"))
tfg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tfg)

ISSUER = "69a6de70-03db-47e3-e053-5b8c7c11a4d1"
KEY_ID = "ABCDE12345"
APP = "6843905496"
work = tempfile.mkdtemp()


def sh(*cmd, **kw):
    return subprocess.run(cmd, check=True, capture_output=True, **kw).stdout


key = os.path.join(work, "AuthKey.p8")
sh("openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", os.path.join(work, "ec.pem"))
sh("openssl", "pkcs8", "-topk8", "-nocrypt", "-in", os.path.join(work, "ec.pem"), "-out", key)
pub = os.path.join(work, "pub.pem")
sh("openssl", "ec", "-in", key, "-pubout", "-out", pub)
KEY_TEXT = open(key).read()


def raw_to_der(raw):
    def i(b):
        b = b.lstrip(b"\0") or b"\0"
        b = (b"\0" + b) if b[0] & 0x80 else b
        return bytes([2, len(b)]) + b
    body = i(raw[:32]) + i(raw[32:])
    return bytes([0x30, len(body)]) + body


class Fake(BaseHTTPRequestHandler):
    state = None

    def log_message(self, *a):
        pass

    def send(self, code, obj=None):
        data = json.dumps(obj).encode() if obj is not None else b""
        self.send_response(code)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def authorized(self):
        auth = self.headers.get("Authorization", "")
        m = re.fullmatch(r"Bearer ([\w-]+)\.([\w-]+)\.([\w-]+)", auth)
        if not m:
            return False
        pad = lambda s: s + "=" * (-len(s) % 4)
        import base64
        head, body = (json.loads(base64.urlsafe_b64decode(pad(x))) for x in m.groups()[:2])
        sig = base64.urlsafe_b64decode(pad(m.group(3)))
        if head != {"alg": "ES256", "kid": KEY_ID, "typ": "JWT"} or body["iss"] != ISSUER or body["aud"] != "appstoreconnect-v1" or body["exp"] - body["iat"] > 1200 or len(sig) != 64:
            return False
        msg, sigfile = os.path.join(work, "msg"), os.path.join(work, "sig")
        open(msg, "wb").write(f"{m.group(1)}.{m.group(2)}".encode())
        open(sigfile, "wb").write(raw_to_der(sig))
        return subprocess.run(["openssl", "dgst", "-sha256", "-verify", pub, "-signature", sigfile, msg], capture_output=True).returncode == 0

    def handle_any(self, method):
        s = Fake.state
        u = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        n = int(self.headers.get("Content-Length") or 0)
        body = json.loads(self.rfile.read(n)) if n else None
        if not self.authorized():
            return self.send(401, {"errors": [{"title": "Authentication credentials are missing or invalid."}]})
        s["calls"].append((method, u.path))
        p = u.path
        if method == "GET" and p == "/v1/apps":
            return self.send(200, {"data": [{"type": "apps", "id": APP}] if q.get("filter[bundleId]") == "app.sculptforge.ipad" else []})
        if method == "GET" and p == "/v1/builds":
            b = s["build"]
            ok = b and q.get("filter[app]") == APP and q.get("filter[version]") == b["attributes"]["version"]
            if ok and s["processing_polls"] > 0:
                s["processing_polls"] -= 1
                b["attributes"]["processingState"] = "PROCESSING"
            elif ok:
                b["attributes"]["processingState"] = s["final_state"]
            return self.send(200, {"data": [b] if ok else []})
        m = re.fullmatch(r"/v1/builds/(\w+)", p)
        if m and method == "PATCH":
            s["build"]["attributes"].update(body["data"]["attributes"])
            return self.send(200, {"data": s["build"]})
        if method == "GET" and p == f"/v1/apps/{APP}/betaGroups" and s.get("redirect"):
            self.send_response(302)
            self.send_header("Location", s["redirect"])
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if method == "GET" and p == f"/v1/apps/{APP}/betaGroups" and s.get("foreign_next"):
            return self.send(200, {"data": [], "links": {"next": s["foreign_next"]}})
        if method == "GET" and p == f"/v1/apps/{APP}/betaGroups":
            return self.send(200, {"data": list(s["groups"].values())})
        if method == "POST" and p == "/v1/betaGroups":
            a = body["data"]["attributes"]
            assert a == {"name": "Core team", "isInternalGroup": True, "hasAccessToAllBuilds": True}, a
            s["groups"]["g1"] = {"type": "betaGroups", "id": "g1", "attributes": dict(a)}
            return self.send(201, {"data": s["groups"]["g1"]})
        m = re.fullmatch(r"/v1/betaGroups/(\w+)", p)
        if m and method == "PATCH":
            s["groups"][m.group(1)]["attributes"].update(body["data"]["attributes"])
            return self.send(200, {"data": s["groups"][m.group(1)]})
        m = re.fullmatch(r"/v1/betaGroups/(\w+)/(betaTesters|builds)", p)
        if m and method == "GET" and m.group(2) == "builds" and s.get("auto_add_after") is not None:  # (Apple adds it to an all-builds group by itself, a while later)
            s["auto_add_after"] -= 1
            if s["auto_add_after"] < 0:
                s["group_builds"].add("b1")
        if m and method == "GET":
            return self.send(200, {"data": [{"type": "betaTesters", "id": t, "attributes": {"email": t}} for t in s["members"]] if m.group(2) == "betaTesters"
                                   else [{"type": "builds", "id": i} for i in s["group_builds"]]})
        if method == "GET" and p == "/v1/users":
            if getattr(Fake, "no_users", False):
                return self.send(403, {"errors": [{"title": "forbidden"}]})
            return self.send(200, {"data": [{"type": "users", "id": "u1", "attributes": {"username": "Admin@example.org"}}]})
        if method == "GET" and p == "/v1/betaTesters":
            e = q["filter[email]"]
            return self.send(200, {"data": [{"type": "betaTesters", "id": e, "attributes": {"email": e}}] if e in s["testers"] else []})
        if method == "POST" and p == "/v1/betaTesters":
            e = body["data"]["attributes"]["email"]
            if e in s["not_users"]:
                return self.send(409, {"errors": [{"title": "There is a problem with the request entity", "detail": "no such user"}]})
            s["testers"].add(e)
            s["members"].add(e)
            return self.send(201, {"data": {"type": "betaTesters", "id": e}})
        m = re.fullmatch(r"/v1/betaGroups/(\w+)/relationships/(betaTesters|builds)", p)
        if m and method == "POST" and m.group(2) == "builds" and s.get("refuse_add"):
            return self.send(s["refuse_add"][0], {"errors": [{"title": "The provided entity includes a relationship with an invalid value", "detail": s["refuse_add"][1]}]})
        if m and method == "POST":
            for d in body["data"]:
                (s["members"] if m.group(2) == "betaTesters" else s["group_builds"]).add(d["id"])
            return self.send(204)
        m = re.fullmatch(r"/v1/builds/(\w+)/betaBuildLocalizations", p)
        if m and method == "GET":
            return self.send(200, {"data": list(s["locs"].values())})
        if method == "POST" and p == "/v1/betaBuildLocalizations":
            s["locs"]["l1"] = {"type": "betaBuildLocalizations", "id": "l1", "attributes": body["data"]["attributes"]}
            return self.send(201, {"data": s["locs"]["l1"]})
        m = re.fullmatch(r"/v1/betaBuildLocalizations/(\w+)", p)
        if m and method == "PATCH":
            s["locs"][m.group(1)]["attributes"].update(body["data"]["attributes"])
            return self.send(200, {"data": s["locs"][m.group(1)]})
        raise AssertionError(f"unexpected request {method} {self.path}")

    do_GET = lambda self: self.handle_any("GET")
    do_POST = lambda self: self.handle_any("POST")
    do_PATCH = lambda self: self.handle_any("PATCH")


def fresh(**kw):
    s = {"calls": [], "groups": {}, "members": set(), "group_builds": set(), "testers": set(), "not_users": {"outsider@example.com"},
         "locs": {}, "processing_polls": 2, "final_state": "VALID",
         "build": {"type": "builds", "id": "b1", "attributes": {"version": "57", "processingState": "PROCESSING", "usesNonExemptEncryption": None}}}
    s.update(kw)
    Fake.state = s
    return s


srv = HTTPServer(("127.0.0.1", 0), Fake)
threading.Thread(target=srv.serve_forever, daemon=True).start()
base = f"http://127.0.0.1:{srv.server_port}"
tfg._sleep = lambda _s: None
os.environ["ASC_KEY_ID"], os.environ["ASC_ISSUER_ID"] = KEY_ID, ISSUER
fails = []


def go(*extra, build=57):
    out, err = io.StringIO(), io.StringIO()
    with redirect_stdout(out), redirect_stderr(err):
        code = tfg.main(["--key", key, "--build", str(build), "--version", "0.15.8", "--sha", "0123456789abcdef", "--api-base", base, *extra])
    text = out.getvalue() + err.getvalue()
    for secret in ("@example.", ISSUER, KEY_TEXT.splitlines()[1], "Bearer", "eyJ"):
        if secret in text:
            fails.append(f"output holds a secret-looking value ({secret[:6]})")
    return code, text


def check(cond, what):
    if not cond:
        fails.append(what)


def writes(s):
    return [c for c in s["calls"] if c[0] != "GET"]


# 1. First run: everything is created, the unknown user is skipped
s = fresh()
code, text = go("--testers", "core@example.org, outsider@example.com, Core@example.org")
check(code == 0, f"first run exit {code}: {text}")
check(s["build"]["attributes"]["usesNonExemptEncryption"] is False, "export compliance not answered")
check(s["groups"]["g1"]["attributes"]["name"] == "Core team", "group missing")
check(s["members"] == {"core@example.org"}, f"members {s['members']}")
check("tester 2 of 2 is not an App Store Connect user" in text, "unknown user not logged")
check(s["locs"]["l1"]["attributes"] == {"locale": "en-US", "whatsNew": "SculptForge 0.15.8 (0123456)"}, f"what to test {s['locs']}")
check(s["group_builds"] == {"b1"}, "build not in the group")
check(text.count("build 57: PROCESSING") == 1, "polling is not quiet")

# 2. Second run, same build: no write at all
s["calls"].clear()
s["processing_polls"] = 0
code, text = go("--testers", "core@example.org,outsider@example.com")
check(code == 0, f"rerun exit {code}: {text}")
w = writes(s)
check([c for c in w if c != ("POST", "/v1/betaTesters")] == [], f"rerun wrote {w}")  # (the unknown user is retried: Apple may know them by now)
check("already in" in text and "already set" in text and "already answered" in text, "rerun did not say it changed nothing")

# 3. An existing group that is not all-builds is switched on, never recreated; no list = the team's admins
s = fresh(groups={"g9": {"type": "betaGroups", "id": "g9", "attributes": {"name": "Core team", "isInternalGroup": True, "hasAccessToAllBuilds": False}}})
os.environ.pop("TESTFLIGHT_TESTERS", None)
code, text = go()
check(code == 0 and list(s["groups"]) == ["g9"] and s["groups"]["g9"]["attributes"]["hasAccessToAllBuilds"] is True, f"existing group: {code} {text}")
check(s["members"] == {"admin@example.org"}, f"admin fallback missing: {s['members']}")
check(not [c for c in s["calls"] if c[0] == "DELETE"], "deleted something")

# 4. INVALID and never-finishing builds
s = fresh(final_state="INVALID")
code, text = go()
check(code == 5 and "INVALID" in text and not writes(s), f"invalid: {code} {text}")
clock = [0.0]
tfg._clock = lambda: clock[0]
tfg._sleep = lambda secs: clock.__setitem__(0, clock[0] + max(secs, 30))
s = fresh(processing_polls=10 ** 6)
code, text = go("--max-minutes", "5")
check(code == 6 and "still PROCESSING after 5 minutes" in text and not writes(s), f"timeout: {code} {text}")
s = fresh(build=None)
code, text = go("--max-minutes", "2")
check(code == 6 and "not listed yet" in text, f"never listed: {code} {text}")

# 5. A wrong key is refused by the fake (bad signature) and reported without the token
other = os.path.join(work, "other.p8")
sh("openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", os.path.join(work, "ec2.pem"))
sh("openssl", "pkcs8", "-topk8", "-nocrypt", "-in", os.path.join(work, "ec2.pem"), "-out", other)
s = fresh()
key, saved = other, key
code, text = go()
key = saved
check(code == 7 and "HTTP 401" in text, f"wrong key: {code} {text}")

# 5b. A key that may not list users: no tester configured = group only, still success
s = fresh()
Fake.no_users = True
code, text = go()
Fake.no_users = False
check(code == 0 and not s["members"] and "only the group is made" in text, f"no users: {code} {text}")

# 5c. The token goes to the API only: a foreign `links.next` is refused, a redirect is not followed
s = fresh(foreign_next="http://evil.example/v1/steal")
s["processing_polls"] = 0
code, text = go()
check(code == 7 and "refusing a URL outside" in text, f"foreign next: {code} {text}")
class Spy(BaseHTTPRequestHandler):
    hits = []
    def log_message(self, *a):
        pass
    def do_GET(self):
        Spy.hits.append(self.headers.get("Authorization"))
        self.send_response(200)
        self.send_header("Content-Length", "2")
        self.end_headers()
        self.wfile.write(b"{}")
spy = HTTPServer(("127.0.0.1", 0), Spy)
threading.Thread(target=spy.serve_forever, daemon=True).start()
s = fresh(redirect=f"http://127.0.0.1:{spy.server_port}/v1/steal")
s["processing_polls"] = 0
code, text = go()
check(code == 7 and "HTTP 302" in text and not Spy.hits, f"redirect: {code} {text} hits={Spy.hits}")

# 5d. An all-builds group: Apple refuses the manual add (422 "cannot be assigned"); the run waits for the build to show up there
msg = "Builds cannot be assigned to this internal group."
s = fresh(refuse_add=(422, msg), auto_add_after=2)
s["processing_polls"] = 0
code, text = go()
check(code == 0 and "has it by itself" in text, f"422 all-builds: {code} {text}")
check(s["group_builds"] == {"b1"} and s["calls"].count(("POST", "/v1/betaGroups/g1/relationships/builds")) == 1, "422 all-builds: wrote twice or never listed")
s = fresh(refuse_add=(422, msg))  # never shows up: a red step, not a silent pass
s["processing_polls"] = 0
code, text = go()
check(code == 7 and "not listed there" in text, f"422 never listed: {code} {text}")
s = fresh(refuse_add=(422, "Some other problem with the entity."))  # any other 422 still fails
s["processing_polls"] = 0
code, text = go()
check(code == 7 and "HTTP 422" in text and "by itself" not in text, f"other 422: {code} {text}")
s = fresh(refuse_add=(409, "already there"))  # the 409 branch is unchanged
s["processing_polls"] = 0
code, text = go()
check(code == 0 and "has it by itself" in text, f"409: {code} {text}")

# 6. Only the fake API may receive a token
code = tfg.main(["--key", key, "--build", "1", "--version", "1", "--sha", "abc", "--api-base", "https://example.com"])
check(code == 2, "a foreign api base was accepted")

if fails:
    print("\n".join("FAIL: " + f for f in fails))
    sys.exit(1)
print("ok: group step (create, testers, compliance, what to test, rerun, invalid, timeout, wrong key)")
