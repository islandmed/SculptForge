#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""ctest discord_announce: the release post the workflow builds (.github/workflows/discord-announce.yml; the text itself is
tools/release/announce_text.py, shared with scripts/release.sh).

The workflow's script lives inline in the YAML, so this pulls card_url and the card functions out of it with ast and runs
them; compose and the rest come from announce_text. It checks: header, headline first and in bold, masked links in angle
brackets (no raw URL lists), the beta's text and link, the 2000-character cap's raw material, and card_url's answers."""
import ast
import pathlib
import sys
import textwrap

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "release"))
import announce_text  # noqa: E402
YML = (ROOT / ".github" / "workflows" / "discord-announce.yml").read_text(encoding="utf-8")


def fail(msg):
    sys.exit("FAIL: " + msg)


def script():
    lines = YML.split("\n")
    start = next(i for i, l in enumerate(lines) if l.strip() == "python3 - <<'EOF'") + 1
    end = next(i for i in range(start, len(lines)) if lines[i].strip() == "EOF")
    return textwrap.dedent("\n".join(lines[start:end]))


def load(names, **env):
    tree = ast.parse(script())
    funcs = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name in names]
    # compose and card_url are defined inside the module body after the payload setup: top level only.
    if {f.name for f in funcs} != set(names):
        fail(f"the workflow's script lacks {sorted(set(names) - {f.name for f in funcs})} at top level")
    g = {"SITE": "https://sculptforge.app", "UA": "test", **env}
    exec(compile(ast.Module(funcs, []), "discord-announce.yml", "exec"), g)
    return g


compose = announce_text.compose

# 1. a stable release: header, bold headline, the rest as bullets, one masked link line, no raw URLs
t = compose("0.12.8", "v0.12.8", False, "https://github.com/x/y/releases/tag/v0.12.8",
            ["Reference images: drawings in the view.", "Two-key shortcuts: A then S", "Start-up fix (#192)"])
lines = t.split("\n")
if lines[0] != "## SculptForge 0.12.8":
    fail(f"header: {lines[0]!r}")
if lines[1] != "**Reference images: drawings in the view.**":
    fail(f"headline first and bold: {lines[1]!r}")
if lines[2:4] != ["• Two-key shortcuts: A then S", "• Start-up fix (#192)"]:
    fail(f"bullets: {lines[2:4]!r}")
want = "[Download](<https://sculptforge.app>) · [What's new](<https://sculptforge.app/guide/whats-new.html#version-0128>)"
if lines[-1] != want:
    fail(f"links: {lines[-1]!r}")
import re
if re.search(r"(?<![<(])https?://", t.replace(want, "")):
    fail("a raw URL in the post: " + t)

# 2. no highlights (the feed never named the version): still a header and the links
t = compose("0.12.9", "v0.12.9", False, "u", [])
if t.split("\n")[:2] != ["## SculptForge 0.12.9", "SculptForge 0.12.9 is out."] or "[What's new](<" not in t:
    fail("no highlights: " + t)

# 3. a beta: its own header, the headline, feedback lines, a masked release link, no What's new link
t = compose("0.13.0", "0.13.0 Beta 2", True, "https://github.com/x/y/releases/tag/v0.13.0-beta.2", ["Booleans: cut and join."])
if not t.startswith("## SculptForge 0.13.0 Beta 2 is out for testing\n**Booleans: cut and join.**\n"):
    fail("beta head: " + t)
if "#bug-reports" not in t or not t.endswith("[Download the beta](<https://github.com/x/y/releases/tag/v0.13.0-beta.2>) (Windows, macOS, Linux)"):
    fail("beta tail: " + t)

# 4. a highlight already ending in a period does not get two
if compose("1.0.0", "v1.0.0", False, "u", ["Done."]).split("\n")[1] != "**Done.**":
    fail("double period")

# 5. card_url: a 200 image is the card; a 404, a non-image 200 and a network error are none
class Resp:
    def __init__(self, status, ctype):
        self.status, self.headers = status, {"Content-Type": ctype}

    def __enter__(self):
        return self

    def __exit__(self, *a):
        return False


class Urllib:
    """A stand-in urllib.request: .answer is a Resp or an exception."""
    answer = None
    seen = []

    def Request(self, url, method=None, headers=None):
        self.seen.append((url, method))
        return url

    def urlopen(self, req, timeout=0):
        if isinstance(self.answer, Exception):
            raise self.answer
        return self.answer


u = Urllib()
cg = load(["card_url"], urllib=type("m", (), {"request": u}))
for answer, ok in ((Resp(200, "image/jpeg"), True), (Resp(200, "text/html"), False), (Resp(404, "image/jpeg"), False),
                   (OSError("down"), False)):
    u.answer = answer
    got = cg["card_url"]("0.12.8")
    if bool(got) != ok or (ok and got != "https://sculptforge.app/media/release-0.12.8.jpg"):
        fail(f"card_url for {answer!r}: {got!r}")
if u.seen[0] != ("https://sculptforge.app/media/release-0.12.8.jpg", "HEAD"):
    fail(f"card_url asked {u.seen[0]!r}")
# 11-16: 0.13.5 went out twice (a rerun after a post). A release post leaves a discord-posted-<tag> marker, and a run
# that finds one for its tag exits before waiting or posting.
src = script()
look, wait = src.find("discord-posted-{tag}"), src.find("FEED_WAIT_MINUTES")
if look < 0 or wait < 0 or look > wait:
    fail("the release path doesn't look for a discord-posted-<tag> marker before waiting on the feed")
if "already posted" not in src or 'out.write(f"posted={what}' not in src:
    fail("a found marker must say 'already posted' and a post must write the posted output")
if "  actions: read" not in YML:
    fail("the workflow needs actions: read to list the markers")
step = YML[YML.find("- name: Mark the release as posted"):]
if not step.startswith("- name: Mark the release as posted") or "steps.post.outputs.posted != ''" not in step \
        or "actions/upload-artifact@" not in step or "name: discord-posted-${{ steps.post.outputs.posted }}" not in step:
    fail("no pinned upload of the discord-posted-<tag> marker after a post")
# 11-27: text only while website/media/TEXT_ONLY.md exists (owner 11-24: no generated cards public until new art is approved).
# Under the marker the release path never asks for the card (no request, no wait); without it, it asks as before.
import os
import shutil
import tempfile

if "tools/release/announce_text.py" not in YML.split("sparse-checkout:")[1].split("sparse-checkout-cone-mode")[0]:
    fail("the job's sparse checkout lacks tools/release/announce_text.py")
if "website/media/TEXT_ONLY.md" not in YML.split("sparse-checkout:")[1].split("sparse-checkout-cone-mode")[0]:
    fail("the job's sparse checkout lacks website/media/TEXT_ONLY.md")
if "membership-v2" in YML:
    fail("the file input's example names a deleted file")
if "if image and text_only():" not in src or src.find("if image and text_only():") > src.find("re.fullmatch(r\"website/"):
    fail("the manual path must refuse an image under the marker before using it")
if not (ROOT / "website" / "media" / "TEXT_ONLY.md").is_file():
    fail("website/media/TEXT_ONLY.md is missing")
ru = Urllib()
ru.answer = Resp(200, "image/jpeg")
rg = load(["card_url", "text_only", "release_card"], urllib=type("m", (), {"request": ru}), pathlib=pathlib,
          time=__import__("time"), MARKER="website/media/TEXT_ONLY.md")
here = os.getcwd()
with tempfile.TemporaryDirectory() as d:
    os.chdir(d)
    try:
        os.makedirs("website/media")
        pathlib.Path("website/media/TEXT_ONLY.md").write_text("x\n")
        before = len(Urllib.seen)  # .seen is shared by every Urllib
        if rg["release_card"]("0.14.4", 20) is not None or len(Urllib.seen) != before:
            fail(f"under the marker the card was asked for: {Urllib.seen[before:]!r}")
        os.remove("website/media/TEXT_ONLY.md")
        if rg["release_card"]("0.14.4", 20) != "https://sculptforge.app/media/release-0.14.4.jpg":
            fail("without the marker the live card is not used")
    finally:
        os.chdir(here)

# 12-16: the release post carries the whole release (0.16.15 went out as "Silhouette view and saved camera angles. Morph Switch
# button" for 6 additions and 7 fixes). The whole script runs here against a local stand-in for Discord: a fake webhook that
# only records what it gets (nothing reaches a real channel), a fake GitHub API (no earlier post), and a local git "origin" with
# the real CHANGELOG.md at tag v0.16.15.
import http.server
import json
import subprocess
import threading

CHANGELOG = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
FEED = {"version": "0.16.15", "highlights": ["Silhouette view and saved camera angles", "Morph Switch button"]}


class Echo(http.server.BaseHTTPRequestHandler):
    seen = []

    def _do(self):
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        if self.path.startswith("/repos/"):  # the GitHub API: no discord-posted marker yet
            out = {"artifacts": []}
        else:
            Echo.seen.append((self.command, self.path, json.loads(body or b"{}")))
            out = {"id": "1"}
        data = json.dumps(out).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    do_GET = do_POST = do_PATCH = _do

    def log_message(self, *a):
        pass


server = http.server.HTTPServer(("127.0.0.1", 0), Echo)
threading.Thread(target=server.serve_forever, daemon=True).start()
BASE = f"http://127.0.0.1:{server.server_port}"
TOKEN = "SECRET-TOKEN-xyz"


def git(cwd, *args):
    subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.com", "-c", "commit.gpgsign=false",
                    "-c", "tag.gpgsign=false", *args], cwd=cwd, check=True, capture_output=True)


def run_script(tmp, event, changelog=CHANGELOG, extra=None):
    """Run the workflow's script in a throw-away clone whose origin has `changelog` and the feed at tag v0.16.15."""
    src, work = tmp / "origin", tmp / "work"
    for d in (src, work):
        d.mkdir(exist_ok=True)
    (src / "website").mkdir(exist_ok=True)
    (src / "CHANGELOG.md").write_text(changelog, encoding="utf-8")
    (src / "website" / "latest.json").write_text(json.dumps(FEED), encoding="utf-8")
    if not (src / ".git").exists():
        git(src, "init", "-q", "-b", "main")
    git(src, "add", "-A")
    git(src, "commit", "-q", "-m", "release", "--allow-empty")
    git(src, "tag", "-f", "v0.16.15")
    if not (work / ".git").exists():
        subprocess.run(["git", "clone", "-q", src.as_uri(), str(work)], check=True, capture_output=True)
    (work / "website" / "media").mkdir(parents=True, exist_ok=True)
    (work / "website" / "media" / "TEXT_ONLY.md").write_text("x\n", encoding="utf-8")  # text only: no card request
    for rel in ("tools/check_marks.py", "docs/legal/trademarks.md", "tools/release/announce_text.py"):  # the workflow's sparse checkout has them
        (work / rel).parent.mkdir(parents=True, exist_ok=True)
        (work / rel).write_text((ROOT / rel).read_text(encoding="utf-8"), encoding="utf-8")
    (work / ".github" / "announcements").mkdir(parents=True, exist_ok=True)
    (work / ".github" / "announcements" / "note.md").write_text("A note.\n", encoding="utf-8")
    (tmp / "script.py").write_text(script(), encoding="utf-8")
    out = tmp / "gh_output"
    env = {**os.environ, "WEBHOOK": f"{BASE}/api/webhooks/123/{TOKEN}", "EVENT": event, "API_URL": BASE, "GH_TOKEN": "x",
           "REPO": "o/r", "BRANCH": "main", "REL_TAG": "v0.16.15", "REL_URL": "https://example.com/r", "REL_PRERELEASE": "false",
           "FEED_WAIT_MINUTES": "0", "CARD_WAIT_MINUTES": "0", "GITHUB_OUTPUT": str(out), **(extra or {})}
    Echo.seen.clear()
    r = subprocess.run([sys.executable, "-I", "-X", "utf8", str(tmp / "script.py")], cwd=work, env=env, capture_output=True,
                       text=True, encoding="utf-8")
    return r, list(Echo.seen), out


d = tempfile.mkdtemp()
try:  # (not TemporaryDirectory(ignore_cleanup_errors=): that is Python 3.10+, CY2027 runs 3.9; git's read-only files on Windows)
    tmp = pathlib.Path(d)
    r, seen, out = run_script(tmp, "release")
    if r.returncode or TOKEN in r.stdout + r.stderr:
        fail(f"release run: rc={r.returncode} {r.stdout[-400:]} {r.stderr[-800:]}")
    if not seen or {(m, p) for m, p, _ in seen} != {("POST", f"/api/webhooks/123/{TOKEN}")}:
        fail(f"release run posted {[(m, p) for m, p, _ in seen]}")
    if len(seen) > 2 or any(len(b["content"]) > 2000 or b.get("flags") != 4 or b["allowed_mentions"] != {"parse": []} for _, _, b in seen):
        fail(f"posts {[len(b['content']) for _, _, b in seen]}: not at most 2 messages of 2000 characters, previews off, no mentions")
    post = "\n".join(b["content"] for _, _, b in seen)
    if not post.startswith("## SculptForge 0.16.15\n**Silhouette view and saved camera angles.**\n\n**New**\n"):
        fail("post head: " + post[:200])
    sections = announce_text.changelog_sections(CHANGELOG, "0.16.15")
    if len(sections["Added"]) != 6 or len(sections["Fixed"]) != 7 or len(sections["Security"]) != 1:
        fail({k: len(v) for k, v in sections.items()})
    for name in ("save_image", "Spacing", "Switch", "Silhouette view", "Meshy 7.5", "Pose all Parts"):
        if f"**{name}**" not in post.replace("**`", "**").replace("`**", "**") and name not in post:
            fail(f"an Added item is missing from the post: {name}")
    bullets = [l for l in post.split("\n") if l.startswith("• ")]
    if len(bullets) != 13 or "**Fixed**" not in post or "**Security:**" not in post or "member code" not in post:
        fail(f"{len(bullets)} bullets (want 6 + 7), Fixed/Security lines: {post}")
    if "@" in post or "`" in post or "<!--" in post or "thanks Hameron" not in post and "Hameron" not in post:
        fail("logins, code ticks or comments in the post (or Hameron not credited): " + post)
    if not post.endswith("[Download](<https://sculptforge.app>) · [What's new](<https://sculptforge.app/guide/whats-new.html#version-01615>)"):
        fail("links: " + post[-200:])
    if "posted=v0.16.15" not in out.read_text():
        fail("a posted release leaves its marker output")

    # edit mode: a PATCH of that message (same secret, no username/avatar, no previews), no new post, the token never printed
    out.unlink()
    r, seen, out = run_script(tmp, "workflow_dispatch", extra={"EDIT_ID": "1234567890123456789", "EDIT_TEXT": "Fixed text.", "FILE": ""})
    if r.returncode or TOKEN in r.stdout + r.stderr or len(seen) != 1 or seen[0][0] != "PATCH" \
            or seen[0][1] != f"/api/webhooks/123/{TOKEN}/messages/1234567890123456789" \
            or seen[0][2] != {"content": "Fixed text.", "allowed_mentions": {"parse": []}, "flags": 4}:
        fail(f"edit mode: rc={r.returncode} {seen} {r.stderr[-400:]}")
    if "posted=" in out.read_text() if out.exists() else False:
        fail("an edit leaves no post marker")
    for extra in ({"EDIT_ID": "abc", "EDIT_TEXT": "x"}, {"EDIT_ID": "1234567890123456789", "EDIT_TEXT": ""},
                  {"EDIT_ID": "1234567890123456789", "EDIT_TEXT": "x" * 2001}):
        r, seen, _ = run_script(tmp, "workflow_dispatch", extra={**extra, "FILE": ""})
        if r.returncode == 0 or seen:
            fail(f"a bad edit went out: {extra['EDIT_ID']!r} {len(extra['EDIT_TEXT'])} {seen}")
    # edit text goes through check_marks: a restricted mark is refused (and not echoed into the log), a clean text goes through
    block = (ROOT / "docs/legal/trademarks.md").read_text(encoding="utf-8").split("<!-- marks:begin -->")[1].split("<!-- marks:end -->")[0]
    word = next(l.strip() for l in block.splitlines() if re.fullmatch(r"[A-Za-z]{6,}", l.strip()))  # built here: no mark in this file
    r, seen, _ = run_script(tmp, "workflow_dispatch", extra={"EDIT_ID": "1234567890123456789", "EDIT_TEXT": f"Now with {word} inside.", "FILE": ""})
    if r.returncode == 0 or seen or word.lower() in (r.stdout + r.stderr).lower() or "restricted mark" not in r.stderr + r.stdout:
        fail(f"a marked edit text: rc={r.returncode} sent={seen} (and the mark must not be echoed)")
    r, seen, _ = run_script(tmp, "workflow_dispatch", extra={"EDIT_ID": "1234567890123456789", "EDIT_TEXT": "Silhouette view is out.", "FILE": ""})
    if r.returncode or [m for m, _, _ in seen] != ["PATCH"]:
        fail(f"a clean edit text was refused: {r.stdout[-200:]} {r.stderr[-300:]}")
    # edit from a file in .github/announcements/, and the ordinary file post still works
    r, seen, _ = run_script(tmp, "workflow_dispatch", extra={"EDIT_ID": "1234567890123456789", "FILE": "note.md"})
    if r.returncode or [m for m, _, _ in seen] != ["PATCH"] or seen[0][2]["content"] != "A note.":
        fail(f"edit from file: {seen} {r.stderr[-300:]}")
    r, seen, _ = run_script(tmp, "workflow_dispatch", extra={"FILE": "note.md"})
    if r.returncode or [m for m, _, _ in seen] != ["POST"] or seen[0][2]["content"] != "A note.":
        fail(f"file post: {seen} {r.stderr[-300:]}")

    # a long release is trimmed longest line first, then continued in a second message; no item is dropped
    long_items = "".join(f"- **Feature {i}** (Tool > Thing {i}): does a thing that takes a good while to explain, "
                         f"with a second clause that keeps going and going, and more words after it so it is long. Next sentence.\n"
                         for i in range(40))
    big = f"# C\n\n## [0.16.15] - 2026-12-16\n\n### Added\n{long_items}\n### Fixed\n- Fixed a thing (reported by Someone on Discord).\n"
    r, seen, _ = run_script(tmp, "release", changelog=big)
    if r.returncode or len(seen) < 2 or any(len(b["content"]) > 2000 for _, _, b in seen):
        fail(f"long release: rc={r.returncode} {[len(b['content']) for _, _, b in seen]} {r.stderr[-500:]}")
    allmsg = "\n".join(b["content"] for _, _, b in seen)
    if any(f"**Feature {i}**" not in allmsg for i in range(40)) or "Fixed a thing (thanks Someone)" not in allmsg:
        fail("an item was dropped from a long release")
    if "[Download](" not in seen[-1][2]["content"] or any(b.get("flags") != 4 for _, _, b in seen):
        fail("links on the last message, previews off on all")
    # a launch post on main (.github/announcements/release-0.16.15.md) is posted exactly, in place of the CHANGELOG composition
    launch = ("SculptForge 0.16.15 is out. You can start from a parametric head now: File > New from Starter Mesh gives you "
              "a realistic head. It's built on an open-source head model (Apache-2.0).\n\nAlso in: a pile of fixes.")
    ann = tmp / "work" / ".github" / "announcements"
    ann.mkdir(parents=True, exist_ok=True)
    (ann / "release-0.16.15.md").write_text(launch + "\n", encoding="utf-8")
    r, seen, out = run_script(tmp, "release")
    if r.returncode or [b["content"] for _, _, b in seen] != [launch] or seen[0][2].get("flags") != 4:
        fail(f"launch post file: rc={r.returncode} {[b['content'] for _, _, b in seen]} {r.stderr[-300:]}")
    if "posted=v0.16.15" not in out.read_text():
        fail("a launch-post release leaves its marker output")
    (ann / "release-0.16.15.md").write_text(("word " * 500).strip() + "\n", encoding="utf-8")  # 2499 characters: two messages
    r, seen, _ = run_script(tmp, "release")
    got = [b["content"] for _, _, b in seen]
    if r.returncode or len(got) != 2 or any(len(m) > 2000 for m in got) or " ".join(got).split() != ["word"] * 500:
        fail(f"a long launch post: rc={r.returncode} {[len(m) for m in got]} {r.stderr[-300:]}")
    (ann / "release-0.16.15.md").unlink()
    r, seen, _ = run_script(tmp, "release")  # absent again: the CHANGELOG composition
    if r.returncode or not seen or not seen[0][2]["content"].startswith("## SculptForge 0.16.15\n**Silhouette view"):
        fail(f"no launch post file: {r.stderr[-300:]} {seen}")
    # a version with no CHANGELOG section falls back to the feed's highlights
    r, seen, _ = run_script(tmp, "release", changelog="# C\n\n## [0.1.0] - x\n\n### Added\n- **A**: b.\n")
    if r.returncode or len(seen) != 1 or "• Morph Switch button" not in seen[0][2]["content"]:
        fail(f"fallback: {r.stderr[-300:]} {seen}")
finally:
    shutil.rmtree(d, ignore_errors=True)

# 7. the pieces: credits, logins, trimming
il = announce_text.item_line
if il("**Dynamic topology on thin walls** (#244, thanks @cheteron): raising the detail no longer folds. More text.", 200, False) \
        != "• **Dynamic topology on thin walls** (#244): raising the detail no longer folds":
    fail(il("**Dynamic topology on thin walls** (#244, thanks @cheteron): raising the detail no longer folds. More text.", 200, False))
if il("**Meshy 7.5** in the list. Suggested by @ChenZiHong-Gavin (#277).", 200) != "• **Meshy 7.5** in the list.":
    fail("a GitHub login leaked: " + il("**Meshy 7.5** in the list. Suggested by @ChenZiHong-Gavin (#277).", 200))
if not il("Dark patches (reported by rand_gogh on Discord).", 200).endswith("(thanks rand_gogh)."):
    fail("a Discord name is credited as plain text")
if il("A (reported by a member).", 200, False) != "• A":
    fail("a member is not a name")
short = il("**X** " + "word, " * 60, 100)
if len(short) > 108 or short.count("(") != short.count(")"):
    fail("shortened: " + short)

# 8. announce_text: the launch post present / absent / over 2000 characters, and the stage and promote checks release.sh runs
import json as _json
POST = "SculptForge 9.9.9 is out. " + "A sentence about the head model that goes on. " * 60  # about 2700 characters
if any(len(m) > 2000 for m in announce_text.split_text(POST)) or " ".join(announce_text.split_text(POST)).split() != POST.split():
    fail("split_text drops words or goes over 2000")
if announce_text.split_text("short") != ["short"] or announce_text.split_text("  ") != []:
    fail("split_text on a short or empty text")
if announce_text.split_text("x" * 4500) != ["x" * 2000, "x" * 2000, "x" * 500]:
    fail("split_text on one unbroken word")
para = ("a" * 1500 + "\n\n" + "b" * 1500)
if announce_text.split_text(para) != ["a" * 1500, "b" * 1500]:
    fail("split_text prefers the paragraph break")
d9 = pathlib.Path(tempfile.mkdtemp())
try:
    for rel in ("tools/check_marks.py", "docs/legal/trademarks.md"):
        (d9 / rel).parent.mkdir(parents=True, exist_ok=True)
        (d9 / rel).write_text((ROOT / rel).read_text(encoding="utf-8"), encoding="utf-8")
    cl = "## [9.9.9] - x\n\n### Added\n- **Head**: a head.\n"
    msgs, src = announce_text.release_messages("9.9.9", "v9.9.9", cl, ["Head"], "u", d9)
    if src != "changelog" or not msgs[0].startswith("## SculptForge 9.9.9\n**Head.**"):
        fail(f"absent: {src} {msgs}")
    msgs, src = announce_text.release_messages("9.9.9", "v9.9.9", "", ["Head"], "u", d9)
    if src != "highlights" or "**Head.**" not in msgs[0]:
        fail(f"no CHANGELOG section: {src} {msgs}")
    msgs, src = announce_text.release_messages("9.9.9", "v9.9.9", cl, ["Head"], "u", d9, pending_post=POST)
    if src != "launch" or len(msgs) < 2 or " ".join(msgs).split() != POST.split():
        fail(f"pending launch post: {src} {[len(m) for m in msgs]}")
    lj = d9 / "9.9.9.json"
    cli = lambda *a: subprocess.run([sys.executable, "-I", str(ROOT / "tools/release/announce_text.py"), *a, "--launch", str(lj),
                                     "--root", str(d9)], capture_output=True, text=True)
    lj.write_text(_json.dumps({"line": "x"}), encoding="utf-8")  # no post: nothing to carry, nothing to check
    if cli("check", "9.9.9").returncode or cli("write", "9.9.9").returncode or announce_text.post_path("9.9.9", d9).exists():
        fail("a launch JSON without a post must pass and write nothing")
    lj.write_text(_json.dumps({"post": POST}), encoding="utf-8")
    if cli("check", "9.9.9").returncode:
        fail("check: " + cli("check", "9.9.9").stdout)
    r = cli("write", "9.9.9")
    f9 = announce_text.post_path("9.9.9", d9)
    if r.returncode or f9.read_text(encoding="utf-8") != POST.strip() + "\n" or cli("check", "9.9.9").returncode:
        fail(f"write: {r.stdout} {r.stderr}")
    lj.write_text(_json.dumps({"post": POST + " Edited since the stage."}), encoding="utf-8")  # the promote re-reads it
    c = cli("check", "9.9.9")
    if c.returncode == 0 or "not the launch post" not in c.stdout:
        fail(f"a stale file must fail the stage check: {c.stdout}")
    if cli("write", "9.9.9").returncode or " Edited since the stage." not in f9.read_text(encoding="utf-8") or cli("check", "9.9.9").returncode:
        fail("write must re-read the launch JSON and replace the older file")
    lj.write_text(_json.dumps({}), encoding="utf-8")  # a file but no launch post: it would be announced
    if cli("check", "9.9.9").returncode == 0:
        fail("a file without a launch post must fail the check")
    # a restricted mark in the post: refused by check and write, and not echoed
    block = (ROOT / "docs/legal/trademarks.md").read_text(encoding="utf-8").split("<!-- marks:begin -->")[1].split("<!-- marks:end -->")[0]
    word = next(l.strip() for l in block.splitlines() if re.fullmatch(r"[A-Za-z]{6,}", l.strip()))
    f9.unlink()
    lj.write_text(_json.dumps({"post": f"Now with {word} inside."}), encoding="utf-8")
    for cmd in ("check", "write"):
        c = cli(cmd, "9.9.9")
        if c.returncode == 0 or word.lower() in (c.stdout + c.stderr).lower() or f9.exists():
            fail(f"a marked launch post ({cmd}): rc={c.returncode} {c.stdout}")
finally:
    shutil.rmtree(d9, ignore_errors=True)
print("discord_announce ok")
