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
    queries = []
    tracks = {}
    bundle_code = 15008
    fail_upload = False
    in_review = False  # (a submission is in review: edits.commit with ERROR_IF_IN_REVIEW answers 400 CHANGES_ALREADY_IN_REVIEW)
    draft_app = False  # (an app with no published release: Play refuses anything but a draft Production release)
    list_404 = False  # (the tracks listing is missing: the guard must refuse, not check only production/beta/alpha)
    auto_send = False  # (draft app + Managed publishing: Play 400s any commit that sets changesNotSentForReview)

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
        Fake.queries.append((self.command, self.path.split("?")[0], self.path.partition("?")[2]))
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
        if p.endswith("/tracks") and self.command == "GET" and Fake.list_404:
            return self.reply(404, {"error": {"status": "NOT_FOUND", "message": "Not found"}})
        if p.endswith("/tracks") and self.command == "GET":
            return self.reply(200, {"tracks": list(Fake.tracks.values())})
        if p.endswith(":commit") and Fake.auto_send and "changesNotSentForReview" in self.path:
            return self.reply(400, {"error": {"code": 400, "status": "INVALID_ARGUMENT",
                                              "message": "Changes are sent for review automatically. The query parameter changesNotSentForReview must not be set."}})
        m = re.search(r"/tracks/([\w-]+)$", p)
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
        if p.endswith(":commit") and "changesInReviewBehavior=ERROR_IF_IN_REVIEW" not in self.path:
            Fake.cancelled = True  # (the API default: it would cancel the submission in review)
        if p.endswith(":commit") and Fake.in_review and "changesInReviewBehavior=ERROR_IF_IN_REVIEW" in self.path:
            return self.reply(400, {"error": {"code": 400, "status": "FAILED_PRECONDITION",
                                              "message": "You already have changes in review. Cancel this review or wait for it to complete before you try again.",
                                              "details": [{"@type": "type.googleapis.com/google.rpc.ErrorInfo", "reason": "CHANGES_ALREADY_IN_REVIEW"}]}})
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


BOTH = "changesInReviewBehavior=ERROR_IF_IN_REVIEW&changesNotSentForReview=true"  # (every commit, any track: never cancel a review, never send one)


def commit_queries():
    return [q for m, p, q in Fake.queries if m == "POST" and p.endswith(":commit")]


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
        Fake.queries.clear()
        Fake.cancelled = False
        Fake.in_review = False
        Fake.tracks = {}
        Fake.bundle_code = 15008
        Fake.fail_upload = False
        Fake.draft_app = False
        Fake.auto_send = False
        Fake.list_404 = False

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

    # a commit never leaves either param unset (changesInReviewBehavior defaults to cancelling the submission in review): internal,
    # production staged / full, production draft
    reset()
    run(["internal", "--aab", str(aab), "--version-code", "15008", "--notes", str(notes)])
    expect("internal commit params", commit_queries() == [BOTH] and not Fake.cancelled)
    reset()
    Fake.tracks["internal"] = {"track": "internal", "releases": [{"versionCodes": ["15008"], "status": "completed"}]}
    run(["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "20"])
    expect("production commit params", commit_queries() == [BOTH] and not Fake.cancelled)
    reset()
    Fake.tracks["internal"] = {"track": "internal", "releases": [{"versionCodes": ["15008"], "status": "completed"}]}
    run(["production", "--version-code", "15008", "--notes", str(notes), "--status", "draft"])
    expect("production draft commit params", commit_queries() == [BOTH] and not Fake.cancelled)

    # a draft app with Managed publishing answers the hold with 400 "Changes are sent for review automatically" (runs 16009, 16010)
    NOHOLD = "changesInReviewBehavior=ERROR_IF_IN_REVIEW"
    argv_int = ["internal", "--aab", str(aab), "--version-code", "16010", "--notes", str(notes)]
    # that commit would send every waiting change of the app for review, and the API can't list them (run 50993152543): refused unless a
    # person typed the words
    SEND = ["--send-all", "send all waiting changes for review"]
    reset()
    Fake.auto_send = True
    Fake.bundle_code = 16010
    rc, out, err = run(argv_int)
    expect("auto-send: refused by default, edit discarded, no flagless commit, says why", rc == 1 and commit_queries() == [BOTH]
           and sent("DELETE", "/edits/E1") and "every waiting change" in err and "Publishing overview" in err and "status=draft" not in err)
    for words in ("yes", "Send all waiting changes for review", "send all waiting changes for review "):
        reset()
        Fake.auto_send = True
        Fake.bundle_code = 16010
        rc, _, err = run(argv_int + ["--send-all", words])
        expect(f"send_all {words!r}: refused before any call", rc == 1 and not Fake.log and "send_all must be" in err)
    reset()
    rc, _, _ = run(["internal", "--aab", str(aab), "--version-code", "15008", "--notes", str(notes)] + SEND)
    expect("send_all changes nothing when Play takes the hold", rc == 0 and commit_queries() == [BOTH])
    argv_int += SEND

    reset()
    Fake.auto_send = True
    Fake.bundle_code = 16010
    rc, out, err = run(argv_int)
    expect("auto-send, words typed: second commit without the hold, once", rc == 0 and commit_queries() == [BOTH, NOHOLD] and not Fake.cancelled
           and "committing internal 16010 without the hold, every waiting change goes to review" in out
           and not sent("DELETE", "/edits/E1") and Fake.tracks["internal"]["releases"][0]["versionCodes"] == ["16010"])

    reset()
    Fake.auto_send = True
    Fake.bundle_code = 16010
    Fake.tracks["production"] = {"track": "production", "releases": [{"versionCodes": ["15008"], "status": "draft"}]}
    rc, out, err = run(argv_int)
    expect("auto-send: production holds 15008 -> refused, edit discarded, no flagless commit",
           rc == 1 and "production" in err and "15008" in err and commit_queries() == [BOTH] and sent("DELETE", "/edits/E1") and "without the hold" not in out)

    reset()
    Fake.auto_send = True
    Fake.bundle_code = 16010
    Fake.tracks["beta"] = {"track": "beta", "releases": [{"versionCodes": ["14000"], "status": "completed"}]}
    rc, _, err = run(argv_int)
    expect("auto-send: any other track refused", rc == 1 and "beta" in err and commit_queries() == [BOTH] and sent("DELETE", "/edits/E1"))

    # a public app: Production always holds the live release. It may stay only when a person typed its version code (cto 12-30), and only
    # as one completed release older than ours; anything else is refused with nothing committed
    def rel(code, status="completed"):
        return {"versionCodes": [code], "status": status}

    def public(production, extra, **tracks):
        reset()
        Fake.auto_send = True
        Fake.bundle_code = 16010
        if production is not None:
            Fake.tracks["production"] = {"track": "production", "releases": production}
        for name, releases in tracks.items():
            Fake.tracks[name.replace("_", "-")] = {"track": name.replace("_", "-"), "releases": releases}
        return run(argv_int + extra)

    LIVE = ["--live-code", "16002"]
    rc, out, err = public([rel("16002")], LIVE)
    expect("public app, live code typed: committed once without the hold, Production untouched", rc == 0 and commit_queries() == [BOTH, NOHOLD]
           and not Fake.cancelled and Fake.tracks["production"]["releases"] == [rel("16002")] and not sent("PUT", "/tracks/production")
           and Fake.tracks["internal"]["releases"][0]["versionCodes"] == ["16010"] and not sent("DELETE", "/edits/E1"))
    for name, production, extra, tracks, word in (
            ("nothing typed", [rel("16002")], [], {}, "production"),
            ("draft", [rel("16002", "draft")], LIVE, {}, "draft"),
            ("rollout running", [rel("16002", "inProgress")], LIVE, {}, "inProgress"),
            ("halted", [rel("16002", "halted")], LIVE, {}, "halted"),
            ("second release", [rel("16002"), rel("16005", "draft")], LIVE, {}, "16005"),
            ("two codes in one release", [{"versionCodes": ["16002", "16003"], "status": "completed"}], LIVE, {}, "16003"),
            ("another code is live", [rel("16003")], LIVE, {}, "16003"),
            ("live code is ours", [rel("16010")], ["--live-code", "16010"], {}, "older than 16010"),
            ("live code is newer", [rel("16011")], ["--live-code", "16011"], {}, "older than 16010"),
            ("typed, but Production is empty", None, LIVE, {}, "production"),
            ("beta holds one", [rel("16002")], LIVE, {"beta": [rel("16002")]}, "beta"),
            ("alpha holds one", [rel("16002")], LIVE, {"alpha": [rel("16002")]}, "alpha"),
            ("a custom track holds one", [rel("16002")], LIVE, {"closed_friends": [rel("16002")]}, "closed-friends")):
        rc, out, err = public(production, extra, **tracks)
        expect(f"public app, {name}: refused, edit discarded, no commit without the hold", rc == 1 and word in err and commit_queries() == [BOTH]
               and sent("DELETE", "/edits/E1") and "without the hold, every" not in out)
    # (Internal is written by this very edit; a Play that shows something else there is refused too)
    keep = up.Edit.put_track
    up.Edit.put_track = lambda self, track, release: keep(self, track, dict(release, versionCodes=["16010", "16002"]))
    rc, out, err = public([rel("16002")], LIVE)
    up.Edit.put_track = keep
    expect("public app, internal holds more than ours: refused", rc == 1 and "internal holds" in err and commit_queries() == [BOTH] and sent("DELETE", "/edits/E1"))
    for typed in ("v16002", "16002 ", "016002", "0", "16002,16003", "-1"):
        rc, out, err = public([rel("16002")], [f"--live-code={typed}"])
        expect(f"live_code {typed!r}: refused before any call", rc == 1 and not Fake.log and "live_code must be" in err)
    reset()
    Fake.auto_send = True
    Fake.bundle_code = 16010
    Fake.tracks["production"] = {"track": "production", "releases": [rel("16002")]}
    rc, out, err = run(argv_int[:-2] + LIVE)
    expect("public app, live code without the words: refused", rc == 1 and "every waiting change" in err and commit_queries() == [BOTH] and sent("DELETE", "/edits/E1"))

    reset()
    Fake.auto_send = True
    Fake.list_404 = True
    Fake.bundle_code = 16010
    rc, out, err = run(argv_int)
    expect("auto-send: tracks listing 404 -> refused, edit discarded, no flagless commit",
           rc == 1 and "HTTP 404" in err and commit_queries() == [BOTH] and sent("DELETE", "/edits/E1") and "without the hold" not in out)

    reset()
    Fake.auto_send = True
    Fake.bundle_code = 16010
    rc, out, err = run(["internal", "--aab", str(aab), "--version-code", "16010", "--notes", str(notes), "--status", "draft"] + SEND)
    expect("auto-send, words typed: internal draft status also falls back", rc == 0 and commit_queries() == [BOTH, NOHOLD])

    reset()
    Fake.auto_send = True
    Fake.tracks["internal"] = {"track": "internal", "releases": [{"versionCodes": ["16010"], "status": "completed"}]}
    for argv in (["production", "--version-code", "16010", "--notes", str(notes), "--rollout", "20"],
                 ["production", "--version-code", "16010", "--notes", str(notes), "--status", "draft"],
                 ["production", "--version-code", "16010", "--notes", str(notes), "--rollout", "20"] + SEND):
        Fake.log.clear()
        Fake.queries.clear()
        Fake.tracks.pop("production", None)
        rc, out, err = run(argv)
        expect("auto-send: production never retries", rc == 1 and commit_queries() == [BOTH] and "Play Console" in err
               and sent("DELETE", "/edits/E1") and "status=draft" not in err)

    # 15008 in review: every lane exits non-zero with the plain message, deletes the edit, changes nothing
    for name, argv in (("internal", ["internal", "--aab", str(aab), "--version-code", "15008", "--notes", str(notes)]),
                       ("production", ["production", "--version-code", "15008", "--notes", str(notes), "--rollout", "20"]),
                       ("production draft", ["production", "--version-code", "15008", "--notes", str(notes), "--status", "draft"])):
        reset()
        Fake.in_review = True
        Fake.tracks["internal"] = {"track": "internal", "releases": [{"versionCodes": ["15008"], "status": "completed"}]}
        rc, out, err = run(argv)
        expect(f"in review refused ({name})", rc == 1 and "Play has a submission in review: nothing was sent; it stays in review" in err
               and "done" not in out and "now " not in out and len(commit_queries()) == 1 and not Fake.cancelled and sent("DELETE", "/edits/E1"))

    # no commit path can omit the parameter: the hold's one call site carries it, the one guarded fallback names ERROR_IF_IN_REVIEW only;
    # code never names the cancelling value
    code = [l for l in (ROOT / "scripts" / "android-play-upload.py").read_text(encoding="utf-8").splitlines() if not l.lstrip().startswith("#")]
    commits = [l for l in code if ":commit" in l and "call(" in l]
    expect("commit call sites: the hold, and the guarded fallback", len(commits) == 2 and sum("?{q}" in l for l in commits) == 1
           and sum("?{q_unheld}" in l for l in commits) == 1)
    expect("fallback is guarded and internal-only", any('q_unheld = "changesInReviewBehavior=ERROR_IF_IN_REVIEW"' in l for l in code)
           and sum("e.commit_unheld()" in l for l in code) == 1)
    expect("both params in the one commit query", any('q = "changesInReviewBehavior=ERROR_IF_IN_REVIEW&changesNotSentForReview=true"' in l for l in code)
           and not any("hold_for_console" in l for l in code))
    expect("never the cancelling value in code", not any("CANCEL_IN_REVIEW_AND_SUBMIT" in l for l in code if "default" not in l))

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
