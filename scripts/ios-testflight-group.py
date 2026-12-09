#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# After scripts/ios-testflight.sh has uploaded a build: waits for App Store Connect to process it, answers the export compliance
# question, makes sure the internal TestFlight group "Core team" exists (every build goes to it by itself), adds the testers, and
# writes the build's "What to test". Standard library only (python3 + openssl, both on the macOS runner); the same App Store Connect
# API key the upload uses (ES256 token signed here with `openssl dgst`). Safe to run again: it reads before it writes, changes
# nothing that is already right, and never deletes a group, a tester or a build.
#
#   ios-testflight-group.py --key AuthKey.p8 --build N --version X.Y.Z --sha SHA [--testers a@x,b@y] [--max-minutes 40]
#
# Environment: ASC_KEY_ID, ASC_ISSUER_ID (the key's ids; never printed), TESTFLIGHT_TESTERS (comma list of e-mails; a secret of the
# testflight environment, never in the repo or a variable: variables are not masked). No address is ever printed: the Actions log of this public repository is public.
# Unset: the team's ADMIN users are the testers (when the key may list users), else only the group is made.
# Exit: 0 done, 2 usage, 5 Apple marked the build INVALID/FAILED, 6 still processing after --max-minutes, 7 the API refused a step.
# Nothing here prints the key, the token or the issuer id; an API error prints Apple's status and title only.
import argparse
import base64
import json
import os
import re
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

API = "https://api.appstoreconnect.apple.com"
BUNDLE_ID = "app.sculptforge.ipad"
GROUP = "Core team"
LOCALE = "en-US"

_sleep = time.sleep  # (the self-test replaces both: no real waiting)
_clock = time.monotonic


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    """A 3xx is an error here: urllib would re-send the Authorization header to the Location it names."""
    def redirect_request(self, *args, **kwargs):
        return None


_opener = urllib.request.build_opener(_NoRedirect)


class AscError(Exception):
    def __init__(self, method, path, status, title, detail=""):
        super().__init__(f"{method} {path.split('?')[0]}: HTTP {status} {title}")
        self.status = status
        self.detail = f"{title} {detail}"  # (matched by add_build, never printed: the message above is what the log shows)


class Failure(Exception):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(msg):
    print(msg, flush=True)


def b64u(raw):
    return base64.urlsafe_b64encode(raw).rstrip(b"=").decode()


def der_to_raw(der):
    """openssl's DER ECDSA signature (SEQUENCE of two INTEGERs) -> the 64 bytes r||s a JWT carries."""
    i = 2 if der[1] < 0x80 else 2 + (der[1] & 0x7F)
    parts = []
    for _ in range(2):
        n = der[i + 1]
        parts.append(int.from_bytes(der[i + 2:i + 2 + n], "big").to_bytes(32, "big"))
        i += 2 + n
    return b"".join(parts)


def make_token(key_file, key_id, issuer, now=None):
    now = int(now if now is not None else time.time())
    head = b64u(json.dumps({"alg": "ES256", "kid": key_id, "typ": "JWT"}, separators=(",", ":")).encode())
    body = b64u(json.dumps({"iss": issuer, "iat": now, "exp": now + 1200, "aud": "appstoreconnect-v1"}, separators=(",", ":")).encode())
    msg = f"{head}.{body}".encode()
    done = subprocess.run(["openssl", "dgst", "-sha256", "-sign", key_file], input=msg, capture_output=True)
    if done.returncode != 0 or not done.stdout:
        raise Failure(7, "openssl could not sign with the App Store Connect key (is ASC_KEY_P8 the .p8 text?)")
    return f"{head}.{body}.{b64u(der_to_raw(done.stdout))}"


class Client:
    def __init__(self, key_file, key_id, issuer, base=API):
        self.key_file, self.key_id, self.issuer, self.base = key_file, key_id, issuer, base
        self.token, self.token_time = None, 0.0

    def _auth(self):
        if self.token is None or _clock() - self.token_time > 900:  # (a token lives 20 min; the wait is longer)
            self.token, self.token_time = make_token(self.key_file, self.key_id, self.issuer), _clock()
        return f"Bearer {self.token}"

    def call(self, method, path, params=None, body=None):
        url = path if path.startswith("http") else self.base + path
        if url != self.base and not url.startswith(self.base + "/"):  # (a `links.next` Apple sent: the token goes to the API only)
            raise Failure(7, f"refusing a URL outside the App Store Connect API ({urllib.parse.urlsplit(url).netloc or 'no host'}): the token is not sent there")
        if params:
            url += ("&" if "?" in url else "?") + urllib.parse.urlencode(params)
        data = json.dumps(body).encode() if body is not None else None
        for attempt in range(4):
            req = urllib.request.Request(url, data=data, method=method, headers={
                "Authorization": self._auth(), "Content-Type": "application/json", "Accept": "application/json"})
            try:
                with _opener.open(req, timeout=60) as r:
                    text = r.read().decode()
                    return json.loads(text) if text.strip() else {}
            except urllib.error.HTTPError as e:
                if e.code in (429, 500, 502, 503, 504) and attempt < 3:
                    _sleep(5 * (attempt + 1))
                    continue
                try:
                    errs = json.loads(e.read().decode()).get("errors") or [{}]
                    title = "; ".join(str(x.get("title", ""))[:120] for x in errs[:3])
                    detail = " ".join(str(x.get("detail", ""))[:200] for x in errs[:3])
                except Exception:
                    title = detail = ""
                raise AscError(method, path, e.code, title, detail)
            except urllib.error.URLError as e:
                if attempt < 3:
                    _sleep(5 * (attempt + 1))
                    continue
                raise Failure(7, f"{method} {path.split('?')[0]}: no answer from App Store Connect ({e.reason})")

    def get(self, path, params=None):
        return self.call("GET", path, params)

    def get_all(self, path, params=None):
        out, page = [], self.get(path, dict(params or {}, limit=200))
        while True:
            out += page.get("data", [])
            nxt = (page.get("links") or {}).get("next")
            if not nxt:
                return out
            page = self.get(nxt)


def wait_for_build(c, app, build, max_minutes, poll):
    """The uploaded build (CFBundleVersion = the run's build number): found, then out of PROCESSING."""
    deadline = _clock() + max_minutes * 60
    last = None
    while True:
        found = c.get("/v1/builds", {"filter[app]": app, "filter[version]": str(build), "limit": 10}).get("data", [])
        state = found[0]["attributes"].get("processingState") if found else "not listed yet"
        if state != last:
            say(f"build {build}: {state}")
            last = state
        if found and state in ("INVALID", "FAILED"):
            raise Failure(5, f"App Store Connect marked build {build} {state}: open the build in App Store Connect > TestFlight for Apple's reason")
        if found and state == "VALID":
            return found[0]
        if _clock() >= deadline:
            raise Failure(6, f"build {build} is still {state} after {max_minutes:g} minutes: run the iPad workflow's TestFlight step again later (it changes nothing that is done)")
        _sleep(poll)


def export_compliance(c, build):
    """Info.plist says ITSAppUsesNonExemptEncryption=false (packaging/ios/Info.plist.in), so Apple normally has the answer already."""
    if build["attributes"].get("usesNonExemptEncryption") is not None:
        say("export compliance: already answered")
        return
    try:
        c.call("PATCH", f"/v1/builds/{build['id']}", body={"data": {
            "type": "builds", "id": build["id"], "attributes": {"usesNonExemptEncryption": False}}})
        say("export compliance: no non-exempt encryption (answered)")
    except AscError as e:
        say(f"export compliance: could not answer ({e}); TestFlight may ask once in the website")


def ensure_group(c, app):
    groups = c.get_all(f"/v1/apps/{app}/betaGroups")
    for g in groups:
        if g["attributes"].get("name") == GROUP and g["attributes"].get("isInternalGroup"):
            if not g["attributes"].get("hasAccessToAllBuilds"):
                try:
                    c.call("PATCH", f"/v1/betaGroups/{g['id']}", body={"data": {
                        "type": "betaGroups", "id": g["id"], "attributes": {"hasAccessToAllBuilds": True}}})
                    say(f'group "{GROUP}": every new build now goes to it')
                except AscError as e:
                    say(f'group "{GROUP}": could not turn on all builds ({e}); adding each build by hand')
            else:
                say(f'group "{GROUP}": exists')
            return g["id"]
    made = c.call("POST", "/v1/betaGroups", body={"data": {
        "type": "betaGroups",
        "attributes": {"name": GROUP, "isInternalGroup": True, "hasAccessToAllBuilds": True},
        "relationships": {"app": {"data": {"type": "apps", "id": app}}}}})
    say(f'group "{GROUP}": created (every new build goes to it)')
    return made["data"]["id"]


def admin_emails(c):
    try:
        users = c.get_all("/v1/users", {"filter[roles]": "ADMIN"})
    except AscError as e:
        say(f"testers: TESTFLIGHT_TESTERS is not set and the key may not list users ({e}); only the group is made")
        return []
    return [u["attributes"]["username"].lower() for u in users if u["attributes"].get("username")]


def add_testers(c, gid, emails):
    if not emails:
        emails = admin_emails(c)
    have = {(t["attributes"].get("email") or "").lower() for t in c.get_all(f"/v1/betaGroups/{gid}/betaTesters")}
    for n, email in enumerate(emails, 1):
        if email in have:
            say(f"tester {n}: already in the group")
            continue
        try:
            known = c.get("/v1/betaTesters", {"filter[email]": email}).get("data", [])
            if known:
                c.call("POST", f"/v1/betaGroups/{gid}/relationships/betaTesters", body={"data": [{"type": "betaTesters", "id": known[0]["id"]}]})
            else:
                c.call("POST", "/v1/betaTesters", body={"data": {
                    "type": "betaTesters", "attributes": {"email": email},
                    "relationships": {"betaGroups": {"data": [{"type": "betaGroups", "id": gid}]}}}})
            say(f"tester {n}: added")
        except AscError as e:
            if e.status in (401, 403, 429) or e.status >= 500:
                raise
            say(f"tester {n} of {len(emails)} is not an App Store Connect user (or Apple refused: {e}); carrying on")


def whats_new(c, build, text):
    locs = c.get(f"/v1/builds/{build['id']}/betaBuildLocalizations").get("data", [])
    mine = [x for x in locs if x["attributes"].get("locale") == LOCALE]
    if not mine:
        c.call("POST", "/v1/betaBuildLocalizations", body={"data": {
            "type": "betaBuildLocalizations", "attributes": {"locale": LOCALE, "whatsNew": text},
            "relationships": {"build": {"data": {"type": "builds", "id": build["id"]}}}}})
        say("What to test: written")
    elif mine[0]["attributes"].get("whatsNew") != text:
        c.call("PATCH", f"/v1/betaBuildLocalizations/{mine[0]['id']}", body={"data": {
            "type": "betaBuildLocalizations", "id": mine[0]["id"], "attributes": {"whatsNew": text}}})
        say("What to test: updated")
    else:
        say("What to test: already set")


def add_build(c, gid, build):
    """Add the build to the group. An all-builds group gets every build from Apple itself and refuses the manual add
    (409, or 422 "Builds cannot be assigned to this internal group"): then wait until the build shows up there."""
    version = build["attributes"].get("version")

    def listed():
        return any(b["id"] == build["id"] for b in c.get_all(f"/v1/betaGroups/{gid}/builds"))

    if listed():
        say(f'build {version}: already in "{GROUP}"')
        return
    try:
        c.call("POST", f"/v1/betaGroups/{gid}/relationships/builds", body={"data": [{"type": "builds", "id": build["id"]}]})
        say(f'build {version}: added to "{GROUP}"')
    except AscError as e:
        if e.status == 409:
            say(f'build {version}: "{GROUP}" has it by itself (all builds)')
        elif e.status == 422 and "cannot be assigned to this internal group" in e.detail:
            for attempt in range(6):
                if listed():
                    say(f'build {version}: "{GROUP}" has it by itself (all builds)')
                    return
                if attempt < 5:
                    _sleep(20)
            raise Failure(7, f'build {version}: Apple says "{GROUP}" gets every build itself, but it is not listed there after 2 minutes')
        else:
            raise


def run(c, build_no, version, sha, testers, max_minutes, poll):
    apps = c.get("/v1/apps", {"filter[bundleId]": BUNDLE_ID}).get("data", [])
    if not apps:
        raise Failure(7, f"App Store Connect has no app with the bundle id {BUNDLE_ID}")
    app = apps[0]["id"]
    build = wait_for_build(c, app, build_no, max_minutes, poll)
    export_compliance(c, build)
    gid = ensure_group(c, app)
    add_testers(c, gid, testers)
    whats_new(c, build, f"SculptForge {version} ({sha[:7]})")
    add_build(c, gid, build)
    say(f"TestFlight: build {build_no} is ready for the {GROUP} group")


def parse_testers(text):
    out = []
    for item in (text or "").split(","):
        item = item.strip().lower()
        if item and re.fullmatch(r"[^@\s]+@[^@\s]+\.[^@\s]+", item) and item not in out:
            out.append(item)
    return out


def main(argv=None):
    p = argparse.ArgumentParser()
    p.add_argument("--key", required=True, help="the API key's .p8 file")
    p.add_argument("--build", required=True, type=int)
    p.add_argument("--version", required=True)
    p.add_argument("--sha", required=True)
    p.add_argument("--testers", default=os.environ.get("TESTFLIGHT_TESTERS", ""))
    p.add_argument("--max-minutes", type=float, default=40)
    p.add_argument("--poll-seconds", type=float, default=30)
    p.add_argument("--api-base", default=API, help="the self-test's fake API only")
    a = p.parse_args(argv)
    key_id, issuer = os.environ.get("ASC_KEY_ID", ""), os.environ.get("ASC_ISSUER_ID", "")
    if not key_id or not issuer:
        print("ASC_KEY_ID and ASC_ISSUER_ID are required", file=sys.stderr)
        return 2
    if a.api_base != API and not a.api_base.startswith("http://127.0.0.1:"):
        print("--api-base: only a local fake API (the token must never go anywhere else)", file=sys.stderr)
        return 2
    try:
        run(Client(a.key, key_id, issuer, a.api_base), a.build, a.version, a.sha, parse_testers(a.testers), a.max_minutes, a.poll_seconds)
    except Failure as e:
        print(f"TestFlight group step failed: {e}", file=sys.stderr)
        return e.code
    except AscError as e:
        print(f"TestFlight group step failed: {e}", file=sys.stderr)
        return 7
    return 0


if __name__ == "__main__":
    sys.exit(main())
