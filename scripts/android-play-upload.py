#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Puts a signed Play bundle on Google Play through the Google Play Developer API (play.yml's job `publish` runs this).

  android-play-upload.py check                          reach the API with the token, list what the Internal track holds (no change)
  android-play-upload.py internal  --aab F --version-code N --notes F [--symbols F] [--status completed|draft] [--send-all WORDS [--live-code N]]
  android-play-upload.py production --version-code N --notes F --rollout PERCENT [--status draft]   (no upload: promotes what Internal holds)

The first Production release of an app that has none published yet must be --status draft (Play answers a staged or completed one with
"Staged rollout is not permitted on draft app"); it is then sent for review in Play Console (docs/design/android-play-ci.md).

The OAuth access token comes from the environment (PLAY_ACCESS_TOKEN: play.yml mints it for the service account with Workload
Identity Federation, so no key file exists). Nothing here prints it, and an HTTP error shows Google's message only, never a header.
Standard library only (no dependency to pin). Every change is one "edit": it is committed once at the end, deleted on any failure.
Every commit, internal and production, says changesInReviewBehavior=ERROR_IF_IN_REVIEW (the API default would cancel a submission in
review: never unset it) and changesNotSentForReview=true (the changes wait for "Send for review" in Console: nothing is sent by the API).
The docs show no conflict between the two; if Play ever rejects the pair the run fails with nothing sent and the edit deleted.
Play may answer the hold with HTTP 400 "Changes are sent for review automatically. The query parameter changesNotSentForReview must not be
set.": a draft app did (runs 16009, 16010), and so did the public app (run 52699072688). Then the run FAILS with nothing sent. A commit without the
hold sends EVERY waiting change of the app for review, the store listing, countries and app content too (run 50993152543, 12-22: 11 of them),
and the API has no call that lists those, so no check here can know that nothing is waiting. Only mode `internal` with
--send-all "send all waiting changes for review" (play.yml's input send_all, typed by a person who looked at Publishing overview in Play
Console) commits without it, once, after guard_other_tracks: internal holds exactly this version code and no other track holds a release,
except the one that is live on Production, and that only when the person typed its version code too (--live-code, play.yml's live_code).
Mode `production` never falls back: that release goes through Console.
"""
import argparse
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request

PACKAGE = "org.sculptforge.app"
HOST = "https://androidpublisher.googleapis.com"
NOTES_LIMIT = 500  # Play's limit per language


def base():
    # (a test server on this machine; any other value is ignored so a changed environment cannot send the token elsewhere)
    t = os.environ.get("SF_PLAY_TEST_BASE", "")
    return t if re.match(r"^http://(127\.0\.0\.1|localhost):\d+$", t) else HOST


class Fail(Exception):
    pass


class InReview(Fail):
    pass


class AutoSend(Fail):
    pass


SEND_ALL = "send all waiting changes for review"  # (typed in full: what a commit without the hold does)
AUTO_SEND = "Changes are sent for review automatically"  # (the 400 to changesNotSentForReview)


def call(method, url, token, body=None, ctype="application/json", tries=1, timeout=900):
    data = None
    if body is not None:
        data = body if isinstance(body, bytes) else json.dumps(body).encode()
    for attempt in range(1, tries + 1):
        req = urllib.request.Request(url, data=data, method=method)
        req.add_header("Authorization", "Bearer " + token)
        if data is not None:
            req.add_header("Content-Type", ctype)
        try:
            with urllib.request.urlopen(req, timeout=timeout) as r:
                raw = r.read()
                return json.loads(raw) if raw else {}
        except urllib.error.HTTPError as e:
            raw = e.read().decode("utf-8", "replace")
            try:
                err = json.loads(raw).get("error", {})
                msg = f"{err.get('status', '')}: {err.get('message', '')}".strip(": ")
                for d in err.get("details", []):
                    if isinstance(d, dict) and d.get("reason"):
                        msg += f" [{d['reason']}]"
            except ValueError:
                msg = raw[:200]
            if e.code in (429, 500, 502, 503, 504) and attempt < tries:
                time.sleep(5 * attempt)
                continue
            raise Fail(f"{method} {url.split('?')[0].replace(base(), '')}: HTTP {e.code} {msg}")
        except (urllib.error.URLError, TimeoutError) as e:
            if attempt < tries:
                time.sleep(5 * attempt)
                continue
            raise Fail(f"{method} {url.split('?')[0].replace(base(), '')}: {e}")


class Edit:
    def __init__(self, token):
        self.token = token
        self.api = f"{base()}/androidpublisher/v3/applications/{PACKAGE}"
        self.upload = f"{base()}/upload/androidpublisher/v3/applications/{PACKAGE}"
        self.id = call("POST", f"{self.api}/edits", token, {}, tries=3)["id"]

    def get_track(self, track):
        try:
            return call("GET", f"{self.api}/edits/{self.id}/tracks/{track}", self.token, tries=3)
        except Fail as e:
            if "HTTP 404" in str(e):
                return {"track": track, "releases": []}
            raise

    def put_track(self, track, release):
        return call("PUT", f"{self.api}/edits/{self.id}/tracks/{track}", self.token,
                    {"track": track, "releases": [release]}, tries=1)

    def commit(self):
        # edits.commit with no query defaults to changesInReviewBehavior=CANCEL_IN_REVIEW_AND_SUBMIT: it would cancel a submission that is
        # in review. Every commit, on every track, says ERROR_IF_IN_REVIEW (a refusal sends nothing and leaves the edit valid; the caller
        # deletes it) and changesNotSentForReview=true: nothing goes to review except by the owner's "Send for review" click in Play Console.
        q = "changesInReviewBehavior=ERROR_IF_IN_REVIEW&changesNotSentForReview=true"
        try:
            call("POST", f"{self.api}/edits/{self.id}:commit?{q}", self.token, b"", tries=1)
        except Fail as e:
            if "CHANGES_ALREADY_IN_REVIEW" in str(e) or "already have changes in review" in str(e):
                raise InReview("Play has a submission in review: nothing was sent; it stays in review") from e
            if "HTTP 400" in str(e) and AUTO_SEND in str(e):
                raise AutoSend(str(e)) from e
            raise

    def commit_unheld(self):
        # The one commit without the hold: it sends every waiting change of the app for review. Only run_internal calls it, only after
        # require_send_all and guard_other_tracks. Still ERROR_IF_IN_REVIEW.
        q_unheld = "changesInReviewBehavior=ERROR_IF_IN_REVIEW"
        call("POST", f"{self.api}/edits/{self.id}:commit?{q_unheld}", self.token, b"", tries=1)

    def list_tracks(self):
        found = {}
        # (any failure, a 404 too, refuses: without the listing a custom closed track could hold a release unseen)
        for t in call("GET", f"{self.api}/edits/{self.id}/tracks", self.token, tries=3).get("tracks", []):
            found[t.get("track", "")] = t
        for name in ("production", "beta", "alpha"):  # (never trust the listing alone for the tracks that matter)
            if name not in found:
                found[name] = self.get_track(name)
        return found

    def discard(self):
        try:
            call("DELETE", f"{self.api}/edits/{self.id}", self.token, tries=1, timeout=60)
        except Fail:
            pass  # (an edit that is not committed expires by itself)


def codes(track):
    return sorted({int(c) for r in track.get("releases", []) for c in r.get("versionCodes", [])})


def notes_text(path):
    text = open(path, encoding="utf-8").read().strip()
    if not text:
        raise Fail(f"{path} is empty: the release needs its notes")
    if len(text) > NOTES_LIMIT:
        raise Fail(f"{path} is {len(text)} characters; Play shows {NOTES_LIMIT}")
    if "<" in text or ">" in text:
        raise Fail(f"{path} has angle brackets (Play refuses them in release notes)")
    return text


def require_send_all(a):
    """Before the commit without the hold: a person typed what it does. The API cannot list waiting listing, country or app content changes,
    so without those words it is refused (Fail, the caller deletes the edit)."""
    if a.send_all != SEND_ALL:
        raise Fail("Play would send every waiting change of the app for review with this release (store listing, countries and app content too), "
                   "and the API cannot list them: nothing was sent, the edit was discarded. Look at Publishing overview in Play Console. If all "
                   f"of it may go to review, run again with send_all = '{SEND_ALL}'")


def is_live_release(track, live_code, code):
    """Production holds the public release and nothing beside it: one release, completed (not a draft, a rollout or a halted one), with the
    one version code the person typed, older than ours."""
    rels = track.get("releases", [])
    return (len(rels) == 1 and rels[0].get("status") == "completed" and rels[0].get("versionCodes") == [live_code] and int(live_code) < code)


def guard_other_tracks(e, code, live_code):
    """Before the commit without the hold: no other release goes along. Refuses (Fail, the caller deletes the edit) when internal does not
    hold exactly `code`, or when any other track holds a release. The one exception is a public app's live release on Production
    (is_live_release), only when a person read its version code in Play Console and typed it (`live_code`; empty: Production must hold
    nothing). It cannot see waiting listing or content changes (require_send_all)."""
    tracks = e.list_tracks()
    if live_code:
        prod = tracks.pop("production")
        if not is_live_release(prod, live_code, code):
            holds = [(r.get("status"), r.get("versionCodes")) for r in prod.get("releases", [])]
            raise Fail(f"track production holds {holds}, not exactly one completed release {live_code} (live_code) older than {code}: not "
                       "committing without the hold; nothing was sent, the edit was discarded")
    for name, t in sorted(tracks.items()):
        if name != "internal" and t.get("releases"):
            raise Fail(f"track {name} holds version codes {codes(t)}: not committing without the hold (Play would send them for review); "
                       "nothing was sent, the edit was discarded")
    held = codes(e.get_track("internal"))
    if held != [code]:
        raise Fail(f"internal holds version codes {held} in this edit, not exactly {code}: nothing was sent, the edit was discarded")


def release(code, notes, status, fraction=None):
    r = {"name": f"{code}", "versionCodes": [str(code)], "status": status,
         "releaseNotes": [{"language": "en-US", "text": notes}]}
    if fraction is not None:
        r["userFraction"] = fraction
    return r


def run_check(token):
    e = Edit(token)
    try:
        for t in ("internal", "production"):
            print(f"{PACKAGE} {t}: version codes {codes(e.get_track(t))}")
    finally:
        e.discard()


def run_internal(token, a):
    if a.send_all not in ("", SEND_ALL):  # (a typo stops before anything is uploaded)
        raise Fail(f"send_all must be empty or exactly '{SEND_ALL}'")
    if a.live_code and not re.fullmatch(r"[1-9][0-9]{0,9}", a.live_code):
        raise Fail("live_code must be empty or the version code that is live on Production, digits only")
    notes = notes_text(a.notes)
    e = Edit(token)
    try:
        up = call("POST", f"{e.upload}/edits/{e.id}/bundles?uploadType=media", token, open(a.aab, "rb").read(),
                  ctype="application/octet-stream", tries=1)
        got = int(up["versionCode"])
        if got != a.version_code:
            raise Fail(f"the bundle's version code is {got}, the tag says {a.version_code}: nothing released")
        print(f"uploaded {os.path.basename(a.aab)}: version code {got}")
        if a.symbols and os.path.exists(a.symbols):
            try:
                call("POST", f"{e.upload}/edits/{e.id}/apks/{got}/deobfuscationFiles/nativeCode?uploadType=media", token,
                     open(a.symbols, "rb").read(), ctype="application/octet-stream", tries=1)
                print(f"uploaded the native debug symbols for {got}")
            except Fail as err:  # (symbols help crash reports; they never hold a release back)
                print(f"::warning::native debug symbols not uploaded: {err}")
        e.put_track("internal", release(got, notes, a.status))
        try:
            e.commit()
        except AutoSend:
            if a.mode == "internal":
                require_send_all(a)
                guard_other_tracks(e, got, a.live_code)
                print(f"play: committing internal {got} without the hold, every waiting change goes to review (send_all was typed)")
                e.commit_unheld()
            else:
                raise
    except BaseException:
        e.discard()
        raise
    print(f"Internal testing now holds version code {a.version_code} ({a.status})")


def run_production(token, a):
    notes = notes_text(a.notes)
    if not 1 <= a.rollout <= 100:
        raise Fail("--rollout is 1..100")
    e = Edit(token)
    try:
        held = codes(e.get_track("internal"))
        if a.version_code not in held:
            raise Fail(f"version code {a.version_code} is not on Internal testing (it holds {held}): release it there first")
        if a.version_code in codes(e.get_track("production")):
            raise Fail(f"version code {a.version_code} is already on Production")
        if a.status == "draft":
            e.put_track("production", release(a.version_code, notes, "draft"))  # (no userFraction: a draft is sent for review in Console)
        elif a.rollout == 100:
            e.put_track("production", release(a.version_code, notes, "completed"))
        else:
            e.put_track("production", release(a.version_code, notes, "inProgress", a.rollout / 100.0))
        try:
            e.commit()
        except AutoSend as err:
            raise Fail(f"{err}: Play sends this edit itself, so production is never committed without the hold; "
                       "this production release goes through Play Console") from err
    except BaseException:
        e.discard()
        raise
    if a.status == "draft":
        print(f"Production now holds version code {a.version_code} as a draft: Play Console > Production > Send for review")
    else:
        print(f"Production now rolls out version code {a.version_code} to {a.rollout}%")


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("mode", choices=["check", "internal", "production"])
    p.add_argument("--aab")
    p.add_argument("--symbols")
    p.add_argument("--version-code", type=int)
    p.add_argument("--notes")
    p.add_argument("--status", choices=["completed", "draft"], default="completed")
    p.add_argument("--rollout", type=int, default=20)
    p.add_argument("--send-all", default="", help=f"internal only, when Play refuses the hold: '{SEND_ALL}'")
    p.add_argument("--live-code", default="", help="with --send-all, a public app: the version code that is live on Production")
    a = p.parse_args(argv)
    token = os.environ.get("PLAY_ACCESS_TOKEN", "")
    try:
        if not token:
            raise Fail("PLAY_ACCESS_TOKEN is not set")
        if a.mode == "check":
            run_check(token)
            return 0
        if not a.version_code or not a.notes:
            raise Fail("--version-code and --notes are required")
        if a.mode == "internal":
            if not a.aab or not os.path.exists(a.aab):
                raise Fail("--aab is missing")
            run_internal(token, a)
        else:
            run_production(token, a)
    except Fail as e:
        print(f"android-play-upload: {e}", file=sys.stderr)
        if "draft app" in str(e).lower():
            print("(Play treats an app with no published release as a draft app: run again with status=draft, then Send for review in Play Console)", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
