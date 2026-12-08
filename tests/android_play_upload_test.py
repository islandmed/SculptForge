#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""scripts/android-play-upload.py against a fake Play Developer API on this machine: what it sends, what it refuses, that the token never
reaches its output, and that a failed run deletes its edit instead of committing it."""
import contextlib
import importlib.util
import io
import json
import os
import re
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOKEN = "ya29.secret-token-value"
spec = importlib.util.spec_from_file_location("play_upload", ROOT / "scripts" / "android-play-upload.py")
up = importlib.util.module_from_spec(spec)
spec.loader.exec_module(up)


class Fake(BaseHTTPRequestHandler):
    log = []
    tracks = {}
    bundle_code = 15008
    fail_upload = False
    draft_app = False  # (an app with no published release: Play refuses anything but a draft Production release)

    def log_message(self, *a):
        pass

    def reply(self, code, obj):
        raw = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def handle_any(self):
        n = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(n)
        Fake.log.append((self.command, self.path.split("?")[0], body))
        assert self.headers.get("Authorization") == "Bearer " + TOKEN
        p = self.path.split("?")[0]
        if p.endswith("/edits") and self.command == "POST":
            return self.reply(200, {"id": "E1"})
        if p.endswith("/bundles"):
            if Fake.fail_upload:
                return self.reply(403, {"error": {"status": "PERMISSION_DENIED", "message": "The caller does not have permission"}})
            return self.reply(200, {"versionCode": Fake.bundle_code})
        if "/deobfuscationFiles/" in p:
            return self.reply(200, {})
        m = re.search(r"/tracks/(\w+)$", p)
        if m and self.command == "GET":
            t = Fake.tracks.get(m.group(1))
            return self.reply(200, t) if t else self.reply(404, {"error": {"status": "NOT_FOUND", "message": "Track not found"}})
        if m and self.command == "PUT":
            rel = json.loads(body)["releases"][0]
            if Fake.draft_app and m.group(1) == "production" and rel["status"] != "draft":
                msg = "Staged rollout is not permitted on draft app" if rel["status"] == "inProgress" else \
                    "Only releases with status draft may be created on draft app"
                return self.reply(400, {"error": {"status": "INVALID_ARGUMENT", "message": msg}})
            Fake.tracks[m.group(1)] = json.loads(body)
            return self.reply(200, json.loads(body))
        if p.endswith(":commit") or self.command == "DELETE":
            return self.reply(200, {})
        return self.reply(404, {})

    do_GET = do_POST = do_PUT = do_DELETE = handle_any


def run(argv):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        rc = up.main(argv)
    assert TOKEN not in out.getvalue() + err.getvalue(), "the token reached the output"
    return rc, out.getvalue(), err.getvalue()


def sent(method, tail):
    return [b for m, p, b in Fake.log if m == method and p.endswith(tail)]


def main():
    srv = HTTPServer(("127.0.0.1", 0), Fake)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    os.environ["SF_PLAY_TEST_BASE"] = f"http://127.0.0.1:{srv.server_address[1]}"
    os.environ["PLAY_ACCESS_TOKEN"] = TOKEN
    tmp = Path(tempfile.mkdtemp(prefix="play-upload-test."))
    aab, notes, sym = tmp / "x-play.aab", tmp / "n.txt", tmp / "s.zip"
    aab.write_bytes(b"aab")
    sym.write_bytes(b"zip")
    notes.write_text("Android: faster brushes.")
    fails = []

    def expect(name, ok):
        if not ok:
            fails.append(name)

    def reset():
        Fake.log.clear()
        Fake.tracks = {}
        Fake.bundle_code = 15008
        Fake.fail_upload = False
        Fake.draft_app = False

    # a hostile test base is ignored (the token stays with Google)
    os.environ["SF_PLAY_TEST_BASE"] = "http://evil.example:1"
    expect("test base ignored", up.base() == up.HOST)
    os.environ["SF_PLAY_TEST_BASE"] = f"http://127.0.0.1:{srv.server_address[1]}"

    reset()
    rc, out, _ = run(["internal", "--aab", str(aab), "--version-code", "15008", "--notes", str(notes), "--symbols", str(sym)])
    t = Fake.tracks.get("internal", {})
    expect("internal ok", rc == 0 and t.get("releases", [{}])[0].get("versionCodes") == ["15008"]
           and t["releases"][0]["status"] == "completed" and t["releases"][0]["releaseNotes"][0]["text"] == "Android: faster brushes."
           and len(sent("POST", ":commit")) == 1 and sent("POST", "/deobfuscationFiles/nativeCode") and not sent("DELETE", "/edits/E1"))

    reset()
    rc, _, err = run(["internal", "--aab", str(aab), "--version-code", "15009", "--notes", str(notes)])
    expect("wrong version code refused, edit deleted, nothing committed",
           rc == 1 and "15008" in err and not sent("POST", ":commit") and sent("DELETE", "/edits/E1") and "internal" not in Fake.tracks)

    reset()
    Fake.fail_upload = True
    rc, _, err = run(["internal", "--aab", str(aab), "--version-code", "15008", "--notes", str(notes)])
    expect("upload refusal shows Google's message", rc == 1 and "PERMISSION_DENIED" in err and not sent("POST", ":commit"))

    reset()
    big = tmp / "big.txt"
    big.write_text("x" * 501)
    rc, _, err = run(["internal", "--aab", str(aab), "--version-code", "15008", "--notes", str(big)])
    expect("notes over 500 refused before any call", rc == 1 and not Fake.log)
    big.write_text("a <b> c")
    rc, _, err = run(["internal", "--aab", str(aab), "--version-code", "15008", "--notes", str(big)])
    expect("angle brackets refused", rc == 1 and not Fake.log)

    reset()
    rc, _, err = run(["production", "--version-code", "15008", "--notes", str(notes)])
    expect("production needs the version on Internal", rc == 1 and "not on Internal" in err and not sent("POST", ":commit"))

    reset()
    Fake.tracks["internal"] = {"track": "internal", "releases": [{"versionCodes": ["15008"], "status": "completed"}]}
    rc, out, _ = run(["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "20"])
    r = Fake.tracks.get("production", {}).get("releases", [{}])[0]
    expect("production staged", rc == 0 and r.get("status") == "inProgress" and r.get("userFraction") == 0.2 and not sent("POST", "/bundles"))

    reset()
    Fake.tracks["internal"] = {"track": "internal", "releases": [{"versionCodes": ["15008"], "status": "completed"}]}
    rc, _, _ = run(["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "100"])
    r = Fake.tracks.get("production", {}).get("releases", [{}])[0]
    expect("production full", rc == 0 and r.get("status") == "completed" and "userFraction" not in r)
    rc, _, err = run(["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "100"])
    expect("production twice refused", rc == 1 and "already on Production" in err)

    # retro 86: the first Production release of an app with none published (Production 47681054462: HTTP 400 "Staged rollout is not
    # permitted on draft app"): staged and completed are refused and say what to do, --status draft is accepted without a fraction
    reset()
    Fake.draft_app = True
    Fake.tracks["internal"] = {"track": "internal", "releases": [{"versionCodes": ["15008"], "status": "completed"}]}
    rc, _, err = run(["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "20"])
    expect("draft app refuses a staged rollout, says status=draft", rc == 1 and "Staged rollout is not permitted on draft app" in err
           and "status=draft" in err and not sent("POST", ":commit") and sent("DELETE", "/edits/E1") and "production" not in Fake.tracks)
    rc, _, err = run(["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "100"])
    expect("draft app refuses a completed release", rc == 1 and "draft app" in err and "production" not in Fake.tracks)
    Fake.log.clear()
    rc, out, _ = run(["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "20", "--status", "draft"])
    r = Fake.tracks.get("production", {}).get("releases", [{}])[0]
    expect("draft production accepted", rc == 0 and r.get("status") == "draft" and "userFraction" not in r and r.get("versionCodes") == ["15008"]
           and r["releaseNotes"][0]["text"] == "Android: faster brushes." and len(sent("POST", ":commit")) == 1 and "Send for review" in out
           and not sent("POST", "/bundles"))

    reset()
    rc, out, _ = run(["check"])
    expect("check changes nothing", rc == 0 and not sent("POST", ":commit") and sent("DELETE", "/edits/E1") and "internal: version codes []" in out)

    os.environ["PLAY_ACCESS_TOKEN"] = ""
    rc, _, err = run(["check"])
    expect("no token refused", rc == 1 and "PLAY_ACCESS_TOKEN" in err)

    for f in fails:
        print("FAIL", f)
    print("android_play_upload: " + ("FAILED" if fails else "ok"))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
