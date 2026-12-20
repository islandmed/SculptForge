#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The notes tier of T0: a diff that touches only changes/, docs/ and website/ needs no configure, build or tests.

  tools/ci/t0_notes.py classify [--base B --tip T | --files F...] [--root DIR] [--github-output]
        prints {"notes": bool, "reason": ..., "files": [...]}; --github-output also appends notes=true|false to $GITHUB_OUTPUT.
        --base/--tip (default: merge base of origin/main and HEAD, HEAD; HEAD^ for a "t0-ci overlay" commit) take the files
        from git; --root is the work tree whose tests/, src/ and CMake files are searched (default: the current folder).
  tools/ci/t0_notes.py checks [--root DIR] [--skip NAME...] [--out DIR] [--repo DIR --base B --tip T]
        runs the Python-only tests below (the CMakeLists.txt commands, no built binary): exit 0 green, 1 red; --out gets
        notes-checks.log, and on red failed.txt (names) and output.txt. --repo/--base/--tip: where stale_tree reads history
        (default: the current folder, origin/main..HEAD, as ctest runs it).
  tools/ci/t0_notes.py summary DIR
        after `classify > DIR/notes.json` and `checks > DIR/notes-checks.out` (tools/ci/t0.sh): writes DIR/extra.json, the honest
        summary line and the notes_only fields that tools/ci/verdict.py puts in result.json and summary.md.
  tools/ci/t0_notes.py --self-test

A path is NOT notes-only (the whole T0 runs) when anything that needs the built app could read it:
  - it is outside changes/, docs/ and website/;
  - it is one the app loads at run time or compiles in (tools/test/run.py APP_READS, docs/guide, docs/help-search,
    docs/legal, docs/supporters.txt), or website/founding.json (compiled in, like supporters.txt);
  - a test's hand map entry (tools/test/impacted.py HAND_MAP) names a test outside NOTES_TESTS for it, or a test source
    reads it (impacted.site_readers for website/ files);
  - its exact path appears in tests/, src/, cmake/ or CMakeLists.txt (a comment counts too: the check is deliberately blunt).
What runs instead is NOTES_TESTS: every Python-only test the hand map and ALWAYS list of impacted.py pick for such files, with the
command CMakeLists.txt gives it. A command that is not `${Python3_EXECUTABLE} ...` makes the diff not notes-only.
ready.sh does not trust a run's "notes" flag: it classifies the diff again with origin/main's copy of this file.
"""
import fnmatch
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NOTE_DIRS = ("changes/", "docs/", "website/")
# Read by the app or its C++ tests at run time (or compiled in): never notes-only, whatever the hand map says.
APP_PATHS = ("assets/", "tests/ui/data/", "docs/guide/", "docs/help-search/", "docs/legal/", "docs/supporters.txt",
             "website/founding.json")
# The ctest names that run for notes-only diffs: impacted.py's picks for changes/*, docs/* and website/* (marks first),
# plus its ALWAYS list. All are `python3 script` commands; none needs the build folder.
NOTES_TESTS = ["marks", "stale_tree", "release_notes", "release_notes_fragments", "release_notes_names", "tour_check",
               "guide_site", "guide_menu_paths", "public_email", "website_brush_packs", "test_hook_guard", "betas_paused"]
# Sources a path may be named in without being read (lists, docs): the grep for an exact path skips these.
GREP_DIRS = ("tests", "src", "cmake", "CMakeLists.txt")
GREP_SKIP = re.compile(r"^tests/(areas\.map|slow_tests\.txt|quarantine\.txt|flaky\.md|README\.md)$|\.md$")


def sh(*cmd, cwd=None, ok=(0,)):
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    return p.stdout if p.returncode in ok else ""


def git_files(base, tip, cwd=None):
    # --no-renames: a moved file is a deleted path and an added one; rename detection would list only the new path, and a src/
    # file moved into docs/ would look notes-only.
    mb = sh("git", "merge-base", base, tip, cwd=cwd).strip() or base
    return sorted(f for f in sh("git", "diff", "--name-only", "--no-renames", mb, tip, cwd=cwd).split("\n") if f)


def default_range(cwd=None):
    """(base, tip) as tools/ci/t0.sh picks them: merge base with origin/main, and the tip without a t0-ci overlay commit."""
    tip = "HEAD"
    if sh("git", "log", "-1", "--format=%s", cwd=cwd).startswith("t0-ci overlay"):
        tip = "HEAD^"
    mb = sh("git", "merge-base", "origin/main", tip, cwd=cwd).strip() or "origin/main"
    return mb, tip


def hand_map_names(root, files):
    """(tests the hand map and site readers pick for these files, a reason to give up or None)."""
    sys.path.insert(0, os.path.join(root, "tools", "test"))
    try:
        import impacted
        names = set()
        for f in files:
            for glob, targets in impacted.HAND_MAP:
                if fnmatch.fnmatch(f, glob):
                    names.update(targets.split())
        site = [f for f in files if f.startswith("website/")]
        if site:
            readers = impacted.site_readers(root, site, runnable=set(impacted.runnable_scripts(root)))
            if readers:
                return names, "read by a test: " + ", ".join(sorted(readers)[:3])
        return names, None
    except Exception as e:  # a tree without impacted.py, or an older one: nothing to compare with, so not notes-only
        return set(), f"impacted.py unusable ({type(e).__name__}: {e})"
    finally:
        sys.path.pop(0)


def mentioned(root, path):
    """The first file in tests/, src/, cmake/ or CMakeLists.txt that names this exact path (or None). git grep in a work tree,
    a plain search in a folder that is no work tree of its own (a `git archive`: ready.sh and t0-ci.sh's reuse)."""
    dirs = [d for d in GREP_DIRS if os.path.exists(os.path.join(root, d))]
    if not dirs:
        return None
    if os.path.exists(os.path.join(root, ".git")):
        for line in sh("git", "grep", "-F", "-l", "-e", path, "--", *dirs, cwd=root, ok=(0, 1)).split("\n"):
            if line and not GREP_SKIP.search(line):
                return line
        return None
    for d in dirs:
        p = os.path.join(root, d)
        files = [p] if os.path.isfile(p) else [os.path.join(c, n) for c, _, ns in os.walk(p) for n in ns]
        for fp in sorted(files):
            rel = os.path.relpath(fp, root).replace(os.sep, "/")
            if GREP_SKIP.search(rel):
                continue
            try:
                if path in open(fp, encoding="utf-8", errors="replace").read():
                    return rel
            except OSError:
                pass
    return None


def full_requested(tip="HEAD", cwd=None):
    """Why this run must be the whole T0, whatever the diff (or ""): a release batch ref, or "[t0 full]" in the tip's subject
    (a t0-ci merge commit: the branch commit's, its first parent). The merged-head run at the cut is always full."""
    if os.environ.get("GITHUB_REF_NAME", "").startswith("t0/release/") or os.environ.get("SF_T0_FULL"):
        return "a release batch or SF_T0_FULL: always the full T0"
    subj = sh("git", "log", "-1", "--format=%s", tip, cwd=cwd).strip()
    if subj.startswith("t0-ci: ") and " merged with " in subj:
        subj = sh("git", "log", "-1", "--format=%s", tip + "^1", cwd=cwd).strip()
    return "[t0 full] in the commit subject: every test" if "[t0 full]" in subj else ""


def classify(root, files):
    """{"notes": bool, "reason": str, "files": [...]}: True only when nothing built could read what changed."""
    r = {"notes": False, "reason": "", "files": list(files)}
    if not files:
        r["reason"] = "no changed files"
        return r
    outside = [f for f in files if not f.startswith(NOTE_DIRS) or ".." in f.split("/") or f.startswith("/")]
    if outside:
        r["reason"] = f"outside changes/, docs/, website/: {outside[0]}" + (f" (+{len(outside) - 1})" if len(outside) > 1 else "")
        return r
    for f in files:
        if f.startswith(APP_PATHS):
            r["reason"] = f"{f}: the app reads or compiles it"
            return r
    names, why = hand_map_names(root, files)
    if why:
        r["reason"] = why
        return r
    extra = sorted(n for n in names if n not in NOTES_TESTS)
    if extra:
        r["reason"] = "the hand map picks tests that need the build: " + " ".join(extra[:4])
        return r
    for f in files:
        if f.startswith("changes/"):
            continue  # (notes are read by tools/release, which NOTES_TESTS runs; no test source names a fragment)
        hit = mentioned(root, f)
        if hit:
            r["reason"] = f"{f} is named in {hit}"
            return r
    r["notes"] = True
    r["reason"] = f"only changes/, docs/ and website/ ({len(files)} file(s))"
    return r


# ---- the checks ------------------------------------------------------------------------------------------------------
def cmake_commands(root, scratch):
    """name -> (argv, cwd) for NOTES_TESTS, from CMakeLists.txt; a name whose command is not a Python script is left out."""
    text = open(os.path.join(root, "CMakeLists.txt"), encoding="utf-8").read()
    text = re.sub(r"(?m)^\s*#.*$", "", text)
    out = {}
    for m in re.finditer(r"add_test\(\s*NAME\s+(\w+)\s+COMMAND\s+([^)]*)\)", text):
        name, rest = m.group(1), m.group(2)
        if name not in NOTES_TESTS:
            continue
        cwd = root
        wd = re.search(r"WORKING_DIRECTORY\s+(\S+)", rest)
        if wd:
            rest = rest[:wd.start()] + rest[wd.end():]
        toks = rest.split()
        if not toks or toks[0] != "${Python3_EXECUTABLE}":
            continue
        argv = ["python3"]
        for t in toks[1:]:
            t = (t.replace("${CMAKE_CURRENT_SOURCE_DIR}", root).replace("${CMAKE_SOURCE_DIR}", root)
                  .replace("${CMAKE_CURRENT_BINARY_DIR}", scratch).replace("${CMAKE_BINARY_DIR}", scratch))
            if "${" in t:
                argv = None
                break
            argv.append(t)
        if argv:
            out[name] = (argv, cwd)
    return out


def run_checks(root, skip=(), out=None, repo=None, base=None, tip=None, jobs=4):
    """Runs NOTES_TESTS in parallel. Returns (failed names, lines for the log)."""
    scratch = tempfile.mkdtemp(prefix="t0-notes-")
    cmds = cmake_commands(root, scratch)
    names = [n for n in NOTES_TESTS if n not in skip]
    missing = [n for n in names if n not in cmds and n != "stale_tree"]
    if "stale_tree" in names:  # ctest: no_revert.py --stale origin/main HEAD, in the repository
        script = os.path.join(root, "tools", "ci", "no_revert.py")
        cmds["stale_tree"] = (["python3", script, "--stale", base or "origin/main", tip or "HEAD"], repo or root)
    if missing:
        return missing, [f"no Python command for {', '.join(missing)} in CMakeLists.txt: not a notes-tier check set"]
    results = {}

    def one(n):
        argv, cwd = cmds[n]
        t = time.time()
        try:
            p = subprocess.run(argv, cwd=cwd, capture_output=True, text=True, timeout=300)
            rc, text = p.returncode, (p.stdout or "") + (p.stderr or "")
        except subprocess.TimeoutExpired:
            rc, text = 124, "timed out after 300 s"
        results[n] = (rc, text, time.time() - t)

    with ThreadPoolExecutor(max_workers=jobs) as ex:
        list(ex.map(one, names))
    failed, lines, body = [], [], []
    for n in names:
        rc, text, s = results[n]
        lines.append(f"{'ok  ' if rc == 0 else 'FAIL'} {n} ({s:.1f} s)")
        if rc != 0:
            failed.append(n)
            body.append(f"== {n} (exit {rc})\n" + "\n".join(text.rstrip().splitlines()[-60:]))
    if out:
        os.makedirs(out, exist_ok=True)
        open(os.path.join(out, "notes-checks.log"), "w").write("\n".join(lines) + "\n")
        if failed:
            open(os.path.join(out, "failed.txt"), "w").write("\n".join(failed) + "\n")
            open(os.path.join(out, "output.txt"), "w").write("\n\n".join(body) + "\n")
    return failed, lines


# ---- command line ------------------------------------------------------------------------------------------------------
def arg(argv, flag, default=None, many=False):
    if flag not in argv:
        return default
    i = argv.index(flag) + 1
    vals = []
    while i < len(argv) and not argv[i].startswith("--"):
        vals.append(argv[i])
        i += 1
        if not many:
            break
    return vals if many else (vals[0] if vals else default)


def main(argv):
    if argv[:1] == ["--self-test"]:
        return self_test()
    cmd, rest = (argv[0], argv[1:]) if argv else ("", [])
    root = os.path.abspath(arg(rest, "--root", os.getcwd()))
    if cmd == "classify":
        files = arg(rest, "--files", many=True)
        base, tip = arg(rest, "--base"), arg(rest, "--tip")
        if not base or not tip:
            base, tip = default_range(root)
        if files is None:
            files = git_files(base, tip, cwd=root)
        r = classify(root, files)
        why = full_requested(tip, cwd=root)
        if r["notes"] and why:
            r["notes"], r["reason"] = False, why
        print(json.dumps(r))
        if "--github-output" in rest and os.environ.get("GITHUB_OUTPUT"):
            open(os.environ["GITHUB_OUTPUT"], "a").write(f"notes={'true' if r['notes'] else 'false'}\n")
        return 0
    if cmd == "checks":
        failed, lines = run_checks(root, skip=arg(rest, "--skip", [], many=True), out=arg(rest, "--out"),
                                   repo=arg(rest, "--repo"), base=arg(rest, "--base"), tip=arg(rest, "--tip"))
        print("\n".join(lines))
        return 1 if failed else 0
    if cmd == "summary":
        out = argv[1] if len(argv) > 1 else "."
        n = json.load(open(os.path.join(out, "notes.json")))
        ran = [l.split()[1] for l in open(os.path.join(out, "notes-checks.out")).read().splitlines() if l[:4] in ("ok  ", "FAIL")]
        line = (f"- notes tier: the diff touches only changes/, docs/ and website/ ({len(n['files'])} file(s)): no configure, build or tests ran. "
                "Checked: check_marks, the guide site, the build's guards, " + ", ".join(ran) + ".")
        json.dump({"fields": {"notes_only": True, "notes_files": len(n["files"])}, "lines": [line]}, open(os.path.join(out, "extra.json"), "w"))
        return 0
    print(__doc__)
    return 2


def self_test():
    with tempfile.TemporaryDirectory() as d:
        def w(path, text=""):
            p = os.path.join(d, path)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "w").write(text)
        subprocess.run(["git", "init", "-q", d], check=True)
        # the hand map and site readers of the real repository: this file's own tools/test/impacted.py
        os.makedirs(os.path.join(d, "tools"), exist_ok=True)
        subprocess.run(["cp", "-r", os.path.join(ROOT, "tools", "test"), os.path.join(d, "tools", "test")], check=True)
        W = lambda n: "/".join(("website", n))  # (spelled apart: this file is a test source of its own, and must not "read" real pages)
        w("tests/test_x.cpp", f'f("docs/named.md"); read("{W("zz-%s.html" % "read")}");\n')
        w("tests/README.md", "see docs/readme-only.md\n")
        w("docs/named.md"), w("docs/readme-only.md"), w("docs/plain.md"), w(W("zz-%s.html" % "other")), w("changes/a.md")
        w("CMakeLists.txt",
          "  add_test(NAME marks COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_marks.py\n"
          "           --cache ${CMAKE_BINARY_DIR}/c.json\n           WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}) # c\n"
          "  add_test(NAME release_notes COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/x.py --self-test)\n"
          "  add_test(NAME tour_check COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/t.sh)\n"
          "  # add_test(NAME public_email COMMAND ${Python3_EXECUTABLE} commented.py)\n")
        subprocess.run(["git", "add", "-A"], cwd=d, check=True)
        c = lambda *f: classify(d, list(f))
        assert c("changes/x.md")["notes"], c("changes/x.md")
        assert c("changes/x.md", "docs/plain.md", W("zz-%s.html" % "other"))["notes"]
        assert not c()["notes"] and c()["reason"] == "no changed files"
        assert not c("src/a.cpp")["notes"] and "outside" in c("src/a.cpp")["reason"]
        assert not c("changes/x.md", "src/a.cpp")["notes"], "one code file makes the diff code"
        assert not c("CMakeLists.txt")["notes"] and not c("tests/ui/a.sfui")["notes"] and not c("README.md")["notes"]
        assert not c("docs/guide/quick-tour.md")["notes"], "the app loads docs/guide"
        assert not c("docs/supporters.txt")["notes"] and not c("docs/legal/trademarks.md")["notes"] and not c("website/founding.json")["notes"]
        assert not c("docs/help-search/synonyms.es.tsv")["notes"]
        assert not c("docs/named.md")["notes"] and "tests/test_x.cpp" in c("docs/named.md")["reason"], c("docs/named.md")
        assert c("docs/readme-only.md")["notes"], "a list or a README naming a doc is not a reader"
        assert not c(W("zz-%s.html" % "read"))["notes"], c(W("zz-%s.html" % "read"))  # a test source reads it
        assert not c("docs/../src/a.cpp")["notes"]
        shutil.move(os.path.join(d, ".git"), os.path.join(d, "..", os.path.basename(d) + ".gitdir"))  # (a git archive: no .git)
        try:
            assert not c("docs/named.md")["notes"] and c("docs/readme-only.md")["notes"] and c("docs/plain.md")["notes"]
        finally:
            shutil.move(os.path.join(d, "..", os.path.basename(d) + ".gitdir"), os.path.join(d, ".git"))
        # every path the app reads at run time (tools/test/run.py) is excluded
        m = re.search(r"APP_READS = \[(.*?)\]", open(os.path.join(ROOT, "tools/test/run.py")).read())
        for p in re.findall(r'"([^"]+)"', m.group(1)):
            assert any((p + "/").startswith(a) or p.startswith(a) for a in APP_PATHS) or not p.startswith(NOTE_DIRS), p
        os.environ.pop("GITHUB_REF_NAME", None), os.environ.pop("SF_T0_FULL", None)
        subprocess.run(["git", "-C", d, "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "[t0 full] final"], check=True)
        assert "[t0 full]" in full_requested("HEAD", cwd=d)
        subprocess.run(["git", "-C", d, "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "--allow-empty", "-m", "t0-ci: x merged with origin/main"], check=True)
        assert "[t0 full]" in full_requested("HEAD", cwd=d), "a t0-ci merge commit: its first parent's subject counts"
        subprocess.run(["git", "-C", d, "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "--allow-empty", "-m", "plain"], check=True)
        assert full_requested("HEAD", cwd=d) == ""
        os.environ["GITHUB_REF_NAME"] = "t0/release/0.16.17"
        assert "release" in full_requested("HEAD", cwd=d)
        os.environ.pop("GITHUB_REF_NAME")
        # a rename out of src/ lists both paths (git's rename detection would show only docs/moved.txt)
        git = lambda *a: subprocess.run(["git", "-C", d, "-c", "user.name=t", "-c", "user.email=t@t", *a], check=True, capture_output=True)
        w("src/moved.cpp", "int x;\n" * 20)
        git("add", "-A"), git("commit", "-qm", "src file")
        git("mv", "src/moved.cpp", "docs/moved.txt"), git("commit", "-qm", "move it")
        moved = git_files("HEAD~1", "HEAD", cwd=d)
        assert moved == ["docs/moved.txt", "src/moved.cpp"], moved
        assert not classify(d, moved)["notes"]
        cmds = cmake_commands(d, "/scratch")
        assert cmds["marks"][0] == ["python3", f"{d}/tools/check_marks.py", "--cache", "/scratch/c.json"], cmds["marks"]
        assert "tour_check" not in cmds, "bash command: not a Python-only check"
        assert "public_email" not in cmds, "commented out"
        assert cmds["release_notes"][0][-1] == "--self-test"
        failed, _ = run_checks(d, skip=["marks", "stale_tree"])  # tour_check etc. have no Python command here
        assert failed and "no Python command" in _[0]
    # the real repository's CMakeLists.txt has a Python command for every notes test
    real = cmake_commands(ROOT, "/scratch")
    gone = [n for n in NOTES_TESTS if n not in real and n != "stale_tree"]
    assert not gone, f"NOTES_TESTS names without a `${{Python3_EXECUTABLE}}` command in CMakeLists.txt: {gone}"
    # the hand map's picks for notes paths are all inside NOTES_TESTS (a new hand map entry must be added here or it is not notes-only)
    names, why = hand_map_names(ROOT, ["changes/x.md", W("zz-%s.html" % "other"), "docs/plain.md"])
    assert why is None and set(names) <= set(NOTES_TESTS), (names, why)
    print("t0_notes self-test passed")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
