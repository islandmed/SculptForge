#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The site's guide is the last release tag's docs (build_site.py --docs-ref), plus the errata, never main's.

    tools/guide/docs_ref_test.py [path/to/build_site.py]

A fake repo: the real generator and guide committed and tagged v1.0.0, then docs changed on main. Default build = the
tag's text (also in the search index); an ERRATA.txt path = that page's worktree text, the others the tag's; a bad
ERRATA path is an error; --docs-ref WORKTREE = main's text; and once a new tag sits on HEAD (the release) the default
build shows main's text again. The optional argument runs the same checks on another generator (the old one fails the first).
"""
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
GEN = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "tools" / "guide" / "build_site.py"
problems = []


def run(cwd, *args, check=True):
    r = subprocess.run(args, cwd=cwd, capture_output=True, text=True)
    if check and r.returncode:
        sys.exit(f"{' '.join(args)}: {r.stderr or r.stdout}")
    return r


def main():
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="docs-ref-test-"))
    try:
        w = tmp / "wt"
        (w / "tools" / "guide").mkdir(parents=True)
        (w / "docs").mkdir()
        (w / "website").mkdir()
        shutil.copytree(ROOT / "docs" / "guide", w / "docs" / "guide")
        shutil.copy(ROOT / "CMakeLists.txt", w)
        shutil.copy(ROOT / "docs" / "supporters.txt", w / "docs")
        for f in ("index.html", "supporters.html", "support.html", "founding.json", "members-live.json"):
            if (ROOT / "website" / f).exists():
                shutil.copy(ROOT / "website" / f, w / "website")
        (w / "docs" / "guide" / "ERRATA.txt").unlink(missing_ok=True)
        shutil.copy(GEN, w / "tools" / "guide" / "build_site.py")
        git = lambda *a, **k: run(w, "git", "-c", "user.name=t", "-c", "user.email=t@example.org", *a, **k)
        git("init", "-q", "-b", "main")
        git("add", "-A")
        git("commit", "-q", "-m", "release 1.0.0")
        git("tag", "v1.0.0")
        git("tag", "v1.1.0-beta.1")  # a beta tag never counts

        def edit(name, mark):
            p = w / "docs" / "guide" / name
            p.write_text(p.read_text(encoding="utf-8") + f"\n\nParagraph {mark}.\n", encoding="utf-8")

        edit("sculpting.md", "UNRELEASEDSCULPT")
        edit("installing.md", "ERRATUMINSTALL")
        git("commit", "-q", "-am", "docs after the tag")

        def build(*args, name="out"):
            out = tmp / name
            shutil.rmtree(out, ignore_errors=True)
            r = run(w, sys.executable, "tools/guide/build_site.py", "--out", str(out), *args, check=False)
            return r, out

        def has(out, page, mark):
            return mark in (out / page).read_text(encoding="utf-8")

        # 1. default: the tag's text, pages and search index
        r, out = build()
        if r.returncode:
            problems.append(f"default build failed: {r.stderr}")
        else:
            if has(out, "sculpting.html", "UNRELEASEDSCULPT") or has(out, "search-index.js", "UNRELEASEDSCULPT"):
                problems.append("default build publishes docs that came after the last tag")
            if has(out, "installing.html", "ERRATUMINSTALL"):
                problems.append("default build publishes installing.md without an ERRATA entry")
        # 2. WORKTREE = today's behaviour
        r, out = build("--docs-ref", "WORKTREE")
        if r.returncode or not has(out, "sculpting.html", "UNRELEASEDSCULPT"):
            problems.append(f"--docs-ref WORKTREE does not build the checked-out docs: {r.stderr}")
        # 3. errata: that page shows the worktree text, the others the tag's
        (w / "docs" / "guide" / "ERRATA.txt").write_text("# comment\ninstalling.md  # wrong instructions\n", encoding="utf-8")
        r, out = build()
        if r.returncode:
            problems.append(f"build with ERRATA failed: {r.stderr}")
        else:
            if not has(out, "installing.html", "ERRATUMINSTALL"):
                problems.append("an ERRATA path is not published from the worktree")
            if has(out, "sculpting.html", "UNRELEASEDSCULPT"):
                problems.append("a page outside ERRATA shows main's text")
        # 4. bad ERRATA paths are errors
        for bad in ("nope.md", "../README.md", "ERRATA.txt"):
            (w / "docs" / "guide" / "ERRATA.txt").write_text(f"{bad}  # x\n", encoding="utf-8")
            r, _ = build()
            if r.returncode == 0 or "ERRATA" not in r.stderr:
                problems.append(f"ERRATA path {bad!r} is not an error (rc {r.returncode}): {r.stderr[-200:]}")
        # 5. the release: a new tag on HEAD with the errata emptied, and the default shows what it holds
        (w / "docs" / "guide" / "ERRATA.txt").write_text("# comment\n", encoding="utf-8")
        git("add", "-A")
        git("commit", "-q", "-m", "release 1.0.1")
        git("tag", "v1.0.1")
        r, out = build()
        if r.returncode or not (has(out, "sculpting.html", "UNRELEASEDSCULPT") and has(out, "installing.html", "ERRATUMINSTALL")):
            problems.append(f"after the new tag the default build is not the tag's docs: {r.stderr}")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    for p in problems:
        print("docs_ref_test:", p, file=sys.stderr)
    if not problems:
        print("docs_ref_test ok")
    return 1 if problems else 0


sys.exit(main())
