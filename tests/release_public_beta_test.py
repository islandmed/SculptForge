#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""ctest release_public_beta: a beta for everybody (.github/workflows/release.yml), its steps run for real against a stand-in gh.

Which tags are public: only one whose packaging/public-beta-notes.md names exactly that version in its first line. Publishing: a draft
pre-release, never latest, the files, then visible; a changed releases/latest makes it a draft again. scripts/release.sh: --public and
the notes file must agree, both ways. And Discord posts no pre-release by itself."""
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import textwrap

ROOT = pathlib.Path(__file__).resolve().parent.parent
YML = (ROOT / ".github" / "workflows" / "release.yml").read_text(encoding="utf-8")


def fail(msg):
    sys.exit("FAIL: " + msg)


def script(step):
    lines = YML.split("\n")
    start = next((i for i, l in enumerate(lines) if l.strip().removeprefix("- ") == step), None)
    if start is None:
        fail("release.yml has no step " + step)
    run = next(i for i in range(start, len(lines)) if lines[i].strip() == "run: |")
    indent = len(lines[run + 1]) - len(lines[run + 1].lstrip())
    body = []
    for l in lines[run + 1:]:
        if l.strip() and len(l) - len(l.lstrip()) < indent:
            break
        body.append(l)
    return textwrap.dedent("\n".join(body))


def public(version, pre, notes):
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        (tmp / "CMakeLists.txt").write_text(f'project(SculptForge VERSION {version} LANGUAGES C CXX)\nset(SCULPTFORGE_PRERELEASE "{pre}")\n')
        (tmp / "packaging").mkdir()
        if notes is not None:
            (tmp / "packaging" / "public-beta-notes.md").write_text(notes)
        out = tmp / "out"
        r = subprocess.run(["bash", "-e", "-o", "pipefail", "-c", script("id: public")], cwd=tmp, env=dict(os.environ, GITHUB_OUTPUT=str(out)),
                           capture_output=True, text=True)
        if r.returncode:
            fail(f"locate's public step failed for {version}-{pre}: {r.stderr}")
        return out.read_text().strip()


for version, pre, notes, want in (
        ("9.9.9", "beta.1", "<!-- public beta 9.9.9-beta.1 -->\nNew strokes.\n", "true"),
        ("9.9.9", "rc.2", "<!-- public beta 9.9.9-rc.2 -->\nx\n", "true"),
        ("9.9.9", "beta.2", "<!-- public beta 9.9.9-beta.1 -->\nan older beta's file\n", "false"),
        ("9.9.9", "beta.1", "<!-- public beta 9.9.9-beta.10 -->\nx\n", "false"),
        ("9.9.9", "beta.1", "New strokes.\n<!-- public beta 9.9.9-beta.1 -->\n", "false"),
        ("9.9.9", "beta.1", None, "false"),
        ("9.9.9", "", "<!-- public beta 9.9.9- -->\nx\n", "false")):
    if public(version, pre, notes) != "beta=" + want:
        fail(f"{version}-{pre} with {notes!r}: want beta={want}")

GH = """#!/bin/sh
echo "$*" >> "$GH_LOG"
case "$1 $2" in
  "api repos/"*) [ -z "$GH_NO_LATEST" ] || exit 1
                 if [ -n "$GH_LATEST_MOVES" ] && grep -q '^release edit' "$GH_LOG"; then echo v9.9.9-beta.1; else echo v9.9.8; fi ;;
  "release view") [ -n "$GH_EXISTS" ] ;;
  *) exit 0 ;;
esac
"""


def publish(**flags):
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        (tmp / "bin").mkdir()
        (tmp / "bin" / "gh").write_text(GH)
        (tmp / "bin" / "gh").chmod(0o755)
        (tmp / "dist").mkdir()
        (tmp / "dist" / "pkg.zip").write_text("x")
        (tmp / "notes.md").write_text("notes\n")
        env = dict(os.environ, PATH=f"{tmp / 'bin'}:{os.environ['PATH']}", GH_LOG=str(tmp / "log"), TAG="v9.9.9-beta.1", GH_TOKEN="t", GH_REPO="o/r",
                   GH_NO_LATEST="", GH_LATEST_MOVES="", GH_EXISTS="")
        env.update(flags)
        r = subprocess.run(["bash", "-e", "-o", "pipefail", "-c", script("name: Public pre-release")], cwd=tmp, env=env, capture_output=True, text=True)
        return r, (tmp / "log").read_text().splitlines()


r, log = publish()
if r.returncode:
    fail(f"the publish step failed: {r.stderr}{r.stdout}")
at = {k: [i for i, l in enumerate(log) if l.startswith(k)] for k in ("release create", "release upload", "release edit")}
if not all(len(v) == 1 for v in at.values()) or not at["release create"] < at["release upload"] < at["release edit"]:
    fail("want one draft, then the files, then visible: " + repr(log))
create, edit = log[at["release create"][0]], log[at["release edit"][0]]
for want in ("v9.9.9-beta.1", "--draft", "--verify-tag", "--prerelease", "--latest=false", "SculptForge 9.9.9 Beta 1"):
    if want not in create:
        fail(f"release create lacks {want}: {create}")
for want in ("--draft=false", "--prerelease", "--latest=false"):
    if want not in edit:
        fail(f"release edit lacks {want}: {edit}")

r, log = publish(GH_NO_LATEST="1")
if r.returncode == 0 or any(l.startswith("release") for l in log):
    fail("releases/latest can't be read: nothing may be created: " + repr(log))
r, log = publish(GH_LATEST_MOVES="1")
if r.returncode == 0 or "--draft=true" not in log[-1]:
    fail("a beta that became latest must be a draft again and the job red: " + repr(log))
r, log = publish(GH_EXISTS="1")
if r.returncode or any(l.startswith("release create") for l in log) or not any(l.startswith("release edit") for l in log):
    fail("a second run fills and shows the same release: " + repr(log))

# only what sits beside the stable app: six files that say which beta they are, and a missing one stops
KEEP = ["SculptForge-9.9.9-windows-x86_64.zip", "SculptForge-9.9.9-darwin-universal.dmg", "SculptForge-9.9.9-x86_64.AppImage",
        "SculptForge-9.9.9-aarch64.AppImage", "SculptForge-9.9.9-linux-x86_64.tar.gz", "SculptForge-9.9.9-linux-arm64.tar.gz"]
names = [n for n in (ROOT / "tests" / "data" / "beta_release_assets.txt").read_text().split() if not n.startswith("SHA256SUMS")]
for missing in (None, *KEEP):
    with tempfile.TemporaryDirectory() as tmp:
        dist = pathlib.Path(tmp) / "dist"
        dist.mkdir()
        for n in names + ["sculptforge-9.9.9-cp313-cp313-win_amd64.whl"]:
            if n != missing:
                (dist / n).write_text(n)
        r = subprocess.run(["bash", "-e", "-o", "pipefail", "-c", script("name: Only the files that sit beside the stable app")], cwd=tmp,
                           env=dict(os.environ, TAG="v9.9.9-beta.1"), capture_output=True, text=True)
        if missing:
            if r.returncode == 0 or missing not in r.stdout:
                fail(f"without {missing} the job must stop and name it: {r.stdout}{r.stderr}")
        elif r.returncode or sorted((x.name, x.read_text()) for x in dist.iterdir()) != sorted((n.replace("-9.9.9-", "-9.9.9-beta.1-"), n) for n in KEEP):
            fail(f"want exactly {KEEP}, each named -9.9.9-beta.1-, got {sorted(x.name for x in dist.iterdir()) if dist.is_dir() else r.stderr}")

# scripts/release.sh: the flag and the file agree
SH = (ROOT / "scripts" / "release.sh").read_text(encoding="utf-8")
# the workflow looks for the tested commit as far back as scripts/release.sh does: beta 1 had more wording commits than it read, and built an hour for nothing
back = {int(n) for n in re.findall(r"rev-list --first-parent -n (\d+) \"\$sha~1\"", YML + SH)}
if len(back) != 1:
    fail(f"release.yml and scripts/release.sh look back a different number of commits: {sorted(back)}")
fn = re.search(r"^public_agrees\(\) \{\n.*?^\}", SH, re.M | re.S)
if not fn:
    fail("scripts/release.sh has no public_agrees")
for flag, text, ok in (("1", "<!-- public beta 9.9.9-beta.1 -->\nwords\n", True), ("1", "<!-- public beta 9.9.9-beta.1 -->\nTODO: words\n", False),
                       ("1", "<!-- public beta 9.9.9-beta.1 -->\na {{NUMBER}}\n", False), ("1", "<!-- public beta 9.9.9-beta.1 -->\nBADMARK\n", False), ("1", "<!-- public beta 9.9.9-beta.1 -->\n\n", False),
                       ("1", "<!-- public beta 9.9.8-beta.1 -->\nwords\n", False), ("1", None, False),
                       ("", "<!-- public beta 9.9.9-beta.1 -->\nwords\n", False), ("", "<!-- public beta 9.9.8-beta.1 -->\nwords\n", True), ("", None, True)):
    with tempfile.TemporaryDirectory() as tmp:
        sh = "set -euo pipefail\ndie() { echo \"DIE: $*\"; exit 1; }\n" + fn.group(0) + "\n"
        sh += "git init -q . && git -c user.name=t -c user.email=t@e commit -q --allow-empty -m a\n"
        (pathlib.Path(tmp) / "tools").mkdir()  # (a stand-in: hits when the notes hold BADMARK)
        (pathlib.Path(tmp) / "tools" / "check_marks.py").write_text("import sys\nsys.exit('BADMARK' in open('packaging/public-beta-notes.md').read())\n")
        if text is not None:
            (pathlib.Path(tmp) / "packaging").mkdir()
            (pathlib.Path(tmp) / "packaging" / "public-beta-notes.md").write_text(text)
            sh += "git add -A && git -c user.name=t -c user.email=t@e commit -q -m b\n"
        r = subprocess.run(["bash", "-c", sh + "public_agrees\n"], cwd=tmp, env=dict(os.environ, V="9.9.9-beta.1", PUBLIC=flag, work=tmp), capture_output=True, text=True)
        if (r.returncode == 0) != ok or (not ok and "DIE:" not in r.stdout):
            fail(f"public_agrees with --public={flag!r} and {text!r}: want {'ok' if ok else 'a stop'}, got {r.returncode} {r.stdout}{r.stderr}")
r = subprocess.run(["bash", str(ROOT / "scripts" / "release.sh"), "9.9.9-beta.1", "--public"], cwd=ROOT, capture_output=True, text=True)
if r.returncode != 2 or "--on-branch" not in r.stdout:
    fail("--public without --on-branch must be refused: " + r.stdout + r.stderr)

ann = (ROOT / ".github" / "workflows" / "discord-announce.yml").read_text(encoding="utf-8")
gate = ann.find("is a pre-release: not posted by itself")
if gate < 0 or gate > ann.index("payload[\"content\"] = text"):
    fail("discord-announce.yml posts a pre-release by itself")
print("release_public_beta ok")
