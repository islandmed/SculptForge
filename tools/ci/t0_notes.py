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
  tools/ci/t0_notes.py delta --files F... [--root DIR]
        {"kind": "none"|"notes"|"guide"|"code", "reason": ..., "files": [...]}: what a DELTA (the files between a commit with a green T0 and
        the one to READY) is: notes-only (classify), guide-only (below), or code (a normal T0).
  tools/ci/t0_notes.py guide-regex
        the ctest -R of the guide tier, from the frozen lists below (never an env var, never the branch's copy: t0-ci.sh and ready.sh run origin/main's).
  tools/ci/t0_notes.py reuse-plan|reuse-check --repo DIR --head X --results results.tsv [--delta delta.tsv] [--root DIR]
        READY by reuse (cto 12-20): find the nearest ancestor P of X (first parent chain) with a green full/ready T0 in results.tsv, classify
        diff(P..X) with `delta`, and say which run on X is then enough: tier notes (a notes-tier run on X) or tier guide (below). reuse-check also
        wants that run in delta.tsv (next to results.tsv: green, tier = the kind, column 9 "delta:<P8>"); it prints {"ok", "base", "kind", "run", "text", "reason"}.
  tools/ci/t0_notes.py guide-freeze
        prints the guide tier's UI test list as computed from CMakeLists.txt and tests/ui (to paste into GUIDE_UI_TESTS when the self-test says stale).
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

GUIDE-ONLY (cto 12-20: docs/guide is compiled into the app, embed_guide, with its own checks, so it is never notes-only): a delta of
docs/guide/** and the generated website/guide/** (plus changes/ and plain notes files) is "guide". Its required run, tier `guide`, is on a
t0/guide/<branch> ref (t0-ci.sh SF_T0_TIER=guide): (a) a real build of the app (embed_guide compiles docs/guide into EmbeddedGuide.cpp: a bad file
breaks it); (b) the tests of guide_regex() (GUIDE_TESTS and every UI test whose script opens the guide window: GUIDE_UI_TESTS, frozen here and
checked against CMakeLists.txt and tests/ui by the self-test, so it cannot go stale); (c) these notes checks. A guide delta that also touches
anything outside docs/, changes/ and website/ (or docs/legal, docs/help-search, supporters.txt, founding.json) is a normal T0.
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
# The guide tier (docs/guide + the generated website/guide). The ctest names it runs: GUIDE_TESTS (cto 12-20; the UI ones carry ctest's `ui_`
# prefix, which the cto's list left off) + GUIDE_UI_TESTS (frozen: every test whose script opens the guide window, see guide_ui_computed).
GUIDE_PATHS = ("docs/guide/", "website/guide/")
GUIDE_TESTS = ["guide_site", "guide_home_news", "guide_docs_ref", "guide_menu_paths", "ui_guide_shortcuts", "release_guide_check", "marks",
               "marks_media", "ui_user_guide_1080", "ui_guide_window_look_1440", "ui_guide_window_look_800"]
# A .sfui opens the guide window (or asserts on it) when it clicks Help > User Guide, expects a guide page or reads guide_open.
GUIDE_OPENS = re.compile(r"\bguide_open\b|\bexpect_guide\b|##help\.guide")
GUIDE_UI_TESTS = [
    "ui_first_launch_calm_1440", "ui_first_launch_calm_2880", "ui_first_sculpt",
    "ui_gizmo", "ui_guide_spacemouse_probe", "ui_guide_spacemouse_probe_1440",
    "ui_guide_spacemouse_probe_2880", "ui_guide_window_look", "ui_guide_window_look_1440",
    "ui_guide_window_look_2880", "ui_guide_window_look_800", "ui_looks",
    "ui_pen_quick_taps", "ui_pen_windows_ink", "ui_timeline_under_windows",
    "ui_timeline_under_windows_1080", "ui_timeline_under_windows_1440", "ui_timeline_under_windows_2880",
    "ui_timeline_under_windows_720", "ui_ui_scale", "ui_ui_scale_900",
    "ui_user_guide", "ui_user_guide_1080", "ui_whats_new",
    "ui_whats_new_open_it", "ui_whats_new_open_it_1440", "ui_whats_new_open_it_2880",
    "ui_whats_new_since", "ui_whats_new_since_1440", "ui_whats_new_since_2880",
    "ui_whats_new_since_phone"]
# What the hand map (tools/test/impacted.py) picks for docs/guide/* and is not an opener (the quick tour reads docs/guide/quick-tour.md).
GUIDE_UI_EXTRA = ["ui_quick_tour"]
# results.tsv tiers that are no basis for a reuse: a green of these ran no full or ready set of tests (column 8).
NOT_A_BASE_TIER = ("push", "filter", "notes", "guide")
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


# ---- the guide tier, and READY by reuse (cto 12-20) -----------------------------------------------------------------------
def guide_required():
    return set(GUIDE_TESTS) | set(GUIDE_UI_TESTS) | set(GUIDE_UI_EXTRA)


def guide_regex():
    """The guide tier's ctest -R: only these names, exactly (anchored). Hard-coded here: t0-ci.sh reads it from origin/main's copy."""
    return "^(" + "|".join(sorted(guide_required())) + ")$"


def cmake_ui_registry(root):
    """({script: [ctest names]}, [exclude regexes as Python], [registrations this parser cannot read]) from CMakeLists.txt:
    sculptforge_ui_test(NAME SCRIPT ...) makes ui_NAME; every tests/ui/*.sfui the FILTER lines leave in makes ui_<script>."""
    text = open(os.path.join(root, "CMakeLists.txt"), encoding="utf-8").read()
    text = re.sub(r"(?m)(^|\s)#.*$", "", text)
    explicit, unparsed = {}, []
    for m in re.finditer(r"sculptforge_ui_test\(([^)]*)\)", text):
        toks = m.group(1).split()
        if len(toks) >= 2 and "$" not in toks[0] + toks[1]:
            explicit.setdefault(toks[1], []).append("ui_" + toks[0])
        elif "$" in m.group(1):
            unparsed.append(m.group(1))
    excl = [x.replace("\\\\", "\\") for x in re.findall(r'list\(FILTER SCULPTFORGE_UI_TESTS EXCLUDE REGEX "((?:[^"\\]|\\.)*)"\)', text)]
    return explicit, excl, unparsed


def guide_ui_computed(root):
    """(sorted ctest names, the scripts that open the guide, registrations the parser cannot read, guide-opening scripts it never registers)."""
    ui = os.path.join(root, "tests", "ui")
    stems, loose = [], []
    for c, _, ns in os.walk(ui):
        for n in sorted(ns):
            if n.endswith(".sfui") and GUIDE_OPENS.search(open(os.path.join(c, n), encoding="utf-8", errors="replace").read()):
                (stems if c == ui else loose).append(n[:-5] if c == ui else os.path.relpath(os.path.join(c, n), ui))
    explicit, excl, unparsed = cmake_ui_registry(root)
    names = set()
    for st in stems:
        names.update(explicit.get(st, []))
        if not any(re.search(rx, f"/{st}.sfui") for rx in excl):
            names.add("ui_" + st)
    return sorted(names), sorted(stems), unparsed, sorted(loose)


def classify_delta(root, files):
    """{"kind": none|notes|guide|code, "reason", "files"}: what the files between a commit with a green T0 and the one to READY are."""
    files = list(files)
    r = {"kind": "code", "reason": "", "files": files}
    if not files:
        r["kind"], r["reason"] = "none", "no changed files"
        return r
    c = classify(root, files)
    if c["notes"]:
        r["kind"], r["reason"] = "notes", c["reason"]
        return r
    outside = [f for f in files if not f.startswith(NOTE_DIRS) or ".." in f.split("/") or f.startswith("/")]
    if outside:
        r["reason"] = c["reason"]
        return r
    gfiles = [f for f in files if f.startswith(GUIDE_PATHS)]
    if not gfiles:
        r["reason"] = c["reason"]
        return r
    rest = [f for f in files if not f.startswith(GUIDE_PATHS)]
    if rest:
        rc = classify(root, rest)
        if not rc["notes"]:
            r["reason"] = "guide files and " + rc["reason"]
            return r
    names, why = hand_map_names(root, gfiles)
    if why:
        r["reason"] = f"guide files: {why}"
        return r
    extra = sorted(n for n in names if n not in guide_required() and n not in NOTES_TESTS)
    if extra:
        r["reason"] = "the hand map picks tests the guide tier does not run: " + " ".join(extra[:4])
        return r
    r["kind"] = "guide"
    r["reason"] = f"guide-only: {len(gfiles)} file(s) of docs/guide or website/guide" + (f" + {len(rest)} note/doc file(s)" if rest else "")
    return r


def read_rows(path):
    try:
        return [l.rstrip("\n").split("\t") for l in open(path, encoding="utf-8", errors="replace") if l.strip()]
    except OSError:
        return []


def real_green(r):
    """A results.tsv row (date, branch, HEAD8, pushed8, result, failed, run, tier, reuse) that is a real full/ready green of HEAD8: a run id and
    no tier of a partial run. (Written by t0-ci.sh only; never by hand.)"""
    return len(r) >= 7 and r[4] == "green" and r[6] != "" and (r[7] if len(r) > 7 else "") not in NOT_A_BASE_TIER


def reuse_find(repo, head, rows, root, want_run=False, delta_rows=()):
    """READY on `head` by reuse: {"ok", "base", "kind", "run", "text", "reason"}. The base P is the nearest commit on head's first-parent chain with a
    real green T0 (real_green) whose delta P..head is notes-only or guide-only (classify_delta); with want_run the matching delta run on head
    (tier = the kind, column 9 "delta:<P8>", green) must exist too: that is what ready.sh checks, t0-ci.sh only plans. The delta runs are rows
    of delta.tsv (same columns as results.tsv, written by t0-ci.sh only), NEVER of results.tsv: everything that reads results.tsv for "is this sha green"
    (t0-run-of.sh, mergeq, t0.sh) would take a guide or forced-notes row for a full T0."""
    out = {"ok": False, "base": "", "kind": "", "run": "", "text": "", "reason": ""}
    head = sh("git", "rev-parse", head, cwd=repo).strip() or head
    h8 = head[:8]
    chain = [c for c in sh("git", "rev-list", "--first-parent", "-n", "100", head, cwd=repo).split() if c != head]
    green = {}
    for r in rows:
        if real_green(r):
            green[r[2]] = r
    why = "no ancestor of " + h8 + " has a green full or ready T0 in results.tsv (a filter, push, notes or guide run is no base)"
    for a in chain:
        if a[:8] not in green:
            continue
        files = sorted(f for f in sh("git", "diff", "--no-renames", "--name-only", a, head, cwd=repo).split("\n") if f)
        d = classify_delta(root, files)
        if d["kind"] == "code":
            why = f"{a[:8]} has a green T0, but what came after it is not notes-only or guide-only: {d['reason']}"
            continue
        out.update(base=a[:8], kind=d["kind"])
        if d["kind"] == "none":
            out.update(ok=True, text=f"reused {a[:8]} (same tree)")
            return out
        if not want_run:
            out.update(ok=True, reason=d["reason"])
            return out
        runs = [r for r in delta_rows if len(r) > 8 and r[2] == h8 and r[4] == "green" and r[7] == d["kind"] and r[8] == "delta:" + a[:8] and r[6]]
        if runs:
            out.update(ok=True, run=runs[-1][6], text=f"reused {a[:8]} + {d['kind']} {runs[-1][6]}")
            return out
        why = (f"{a[:8]} has a green T0 and {h8} differs from it by {d['kind']} files only, but there is no green {d['kind']}-tier run on {h8} for it: "
               f"SF_T0_TIER={d['kind']} ~/Work/.sf/t0-ci.sh <worktree> (one job, never queued)")
        out["kind"] = d["kind"]
        break
    out["reason"] = why
    return out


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
        ref = os.environ.get("GITHUB_REF_NAME", "")
        if ref.startswith("t0/notes/"):  # t0-ci.sh SF_T0_TIER=notes: a delta run on a commit whose own diff is more; ready.sh judged the delta
            r = {"notes": True, "reason": "a t0/notes/ delta run: the notes checks of this tree (ready.sh classified the delta)", "files": files}
        elif ref.startswith("t0/guide/"):  # never the notes tier: the guide tier builds the app
            r["notes"], r["reason"] = False, "a t0/guide/ run: the guide tier builds the app"
        why = full_requested(tip, cwd=root)
        if r["notes"] and why:
            r["notes"], r["reason"] = False, why
        print(json.dumps(r))
        if "--github-output" in rest and os.environ.get("GITHUB_OUTPUT"):
            open(os.environ["GITHUB_OUTPUT"], "a").write(f"notes={'true' if r['notes'] else 'false'}\n")
        return 0
    if cmd == "delta":
        print(json.dumps(classify_delta(root, arg(rest, "--files", [], many=True))))
        return 0
    if cmd == "guide-regex":
        print(guide_regex())
        return 0
    if cmd == "guide-freeze":
        names, stems, unparsed, loose = guide_ui_computed(root)
        print("GUIDE_UI_TESTS = " + json.dumps(names))
        print(f"# scripts: {' '.join(stems)}" + (f"\n# NOT registered by this parser: {unparsed}" if unparsed else "") + (f"\n# in sub-folders: {loose}" if loose else ""))
        return 0
    if cmd in ("reuse-plan", "reuse-check"):
        results = arg(rest, "--results", "")
        out = reuse_find(arg(rest, "--repo", root), arg(rest, "--head", "HEAD"), read_rows(results), root, want_run=cmd == "reuse-check",
                         delta_rows=read_rows(arg(rest, "--delta", os.path.join(os.path.dirname(results), "delta.tsv") if results else "")))
        print(json.dumps(out))
        return 0 if out["ok"] else 1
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


def guide_self_test(d):
    """The guide class, the delta classes and READY by reuse, on the work tree d (the self-test's fixture repository)."""
    kind = lambda *f: classify_delta(d, list(f))["kind"]
    assert kind() == "none" and kind("changes/x.md", "docs/plain.md") == "notes"
    assert kind("docs/guide/quick-tour.md") == "guide", classify_delta(d, ["docs/guide/quick-tour.md"])
    assert kind("docs/guide/whats-new.md", "changes/x.md") == "guide" and kind("docs/guide/img/a.png", "website/guide/index.html") == "guide"
    assert kind("docs/guide/a.md", "docs/plain.md") == "guide", "a plain notes file may ride with a guide commit"
    assert kind("docs/guide/a.md", "src/a.cpp") == "code" and kind("docs/guide/a.md", "tests/ui/a.sfui") == "code", "code beside the guide: a normal T0"
    assert kind("docs/guide/a.md", "docs/legal/trademarks.md") == "code" and kind("docs/guide/a.md", "docs/supporters.txt") == "code"
    assert kind("docs/guide/a.md", "website/founding.json") == "code" and kind("docs/guide/a.md", "docs/help-search/x.tsv") == "code"
    assert kind("docs/guide/a.md", "docs/named.md") == "code", "another doc a test names"
    assert kind("docs/guide/a.md", "README.md") == "code" and kind("docs/guide/../../src/a.cpp") == "code"
    assert kind("docs/legal/trademarks.md") == "code" and kind("docs/named.md") == "code"
    w = os.path.join(d, "tests", "test_g.cpp")
    open(w, "w").write('read("website/guide/zz-read.html");\n')
    assert kind("website/guide/zz-read.html") == "code" and "read by a test" in classify_delta(d, ["website/guide/zz-read.html"])["reason"]
    os.remove(w)
    assert guide_regex().startswith("^(") and guide_regex().endswith(")$") and "ui_user_guide_1080" in guide_regex() and "marks_media" in guide_regex()
    assert all(not r.endswith("|") and "(" not in n for n in guide_required() for r in [n]) and guide_regex().count("|") == len(guide_required()) - 1
    # forced refs (t0-ci.sh SF_T0_TIER=notes|guide): the notes tier on a notes ref, never on a guide ref
    cli = lambda ref, *f: json.loads(subprocess.run([sys.executable, "-I", os.path.abspath(__file__), "classify", "--root", d, "--files", *f],
                                                    capture_output=True, text=True, env={**os.environ, "GITHUB_REF_NAME": ref}).stdout)["notes"]
    assert cli("t0/notes/fix/x", "src/a.cpp") is True and cli("t0/fix/x", "src/a.cpp") is False
    assert cli("t0/guide/fix/x", "docs/plain.md") is False and cli("t0/fix/x", "docs/plain.md") is True
    # READY by reuse: a repository with P (a code commit with a green T0) and commits after it
    r = tempfile.mkdtemp(prefix="t0-reuse-")
    try:
        git = lambda *a: subprocess.run(["git", "-C", r, "-c", "user.name=t", "-c", "user.email=t@t", *a], check=True, capture_output=True, text=True).stdout.strip()
        wr = lambda path, text: (os.makedirs(os.path.dirname(os.path.join(r, path)), exist_ok=True), open(os.path.join(r, path), "w").write(text))
        git("init", "-q", "-b", "main")
        subprocess.run(["cp", "-r", os.path.join(d, "tools"), os.path.join(r, "tools")], check=True)
        wr("tests/test_x.cpp", "x\n"), wr("README.md", "r\n"), wr("src/a.cpp", "int a;\n")
        git("add", "-A"), git("commit", "-qm", "base")
        wr("src/a.cpp", "int a, b;\n"), git("commit", "-qam", "P: code")
        P = git("rev-parse", "HEAD")
        def after(msg, **files):
            for path, text in files.items():
                wr(path.replace("__", "/").replace("_dot_", "."), text)
            git("add", "-A"), git("commit", "-qm", msg)
            return git("rev-parse", "HEAD")
        X_guide = after("guide", docs__guide__a_dot_md="g\n", changes__x_dot_md="n\n")
        git("checkout", "-q", "-b", "other", P)
        X_notes = after("notes", changes__y_dot_md="n\n", docs__plain_dot_md="p\n")
        git("checkout", "-q", "-b", "mixed", P)
        X_mixed = after("mixed", docs__guide__a_dot_md="g\n", src__b_dot_cpp="int b;\n")
        git("checkout", "-q", "-b", "same", P)
        git("commit", "-q", "--allow-empty", "-m", "empty")
        X_same = git("rev-parse", "HEAD")
        git("checkout", "-q", "-b", "chain", X_guide)
        X_chain = after("notes after guide", changes__z_dot_md="z\n")
        row = lambda sha, res="green", run="111", tier="ready", reuse="": ["2026-12-20 10:00", "b", sha[:8], sha[:8], res, "", run, tier] + ([reuse] if reuse else [])
        p_row = row(P)
        f = lambda head, rows, run=False, d=(): reuse_find(r, head, rows, r, want_run=run, delta_rows=d)
        o = f(X_guide, [p_row])
        assert o["ok"] and o["kind"] == "guide" and o["base"] == P[:8], o
        o = f(X_guide, [p_row], run=True)
        assert not o["ok"] and "SF_T0_TIER=guide" in o["reason"] and o["kind"] == "guide", o
        o = f(X_guide, [p_row, row(X_guide, run="222", tier="guide", reuse="delta:" + P[:8])], run=True)
        assert not o["ok"], "a delta row in results.tsv is no delta run (t0-run-of.sh, mergeq and t0.sh read that file as full greens): " + str(o)
        o = f(X_guide, [p_row], run=True, d=[row(X_guide, run="222", tier="guide", reuse="delta:" + P[:8])])
        assert o["ok"] and o["text"] == f"reused {P[:8]} + guide 222" and o["run"] == "222", o
        bad = [("a red guide run", row(X_guide, res="red", run="222", tier="guide", reuse="delta:" + P[:8])),
               ("a notes-tier run for a guide delta", row(X_guide, run="222", tier="notes", reuse="delta:" + P[:8])),
               ("a plain ready run (no delta marker)", row(X_guide, run="222", tier="ready")),
               ("another base's marker", row(X_guide, run="222", tier="guide", reuse="delta:deadbeef")),
               ("a run of another commit", row(X_notes, run="222", tier="guide", reuse="delta:" + P[:8])),
               ("a guide run without a run id", row(X_guide, run="", tier="guide", reuse="delta:" + P[:8]))]
        for what, br in bad:
            o = f(X_guide, [p_row], run=True, d=[br])
            assert not o["ok"], (what, o)
        o = f(X_notes, [p_row], run=True, d=[row(X_notes, run="333", tier="notes", reuse="delta:" + P[:8])])
        assert o["ok"] and o["kind"] == "notes" and o["text"] == f"reused {P[:8]} + notes 333", o
        o = f(X_notes, [p_row], run=True, d=[row(X_notes, run="333", tier="guide", reuse="delta:" + P[:8])])
        assert not o["ok"], "a guide run is not the notes run a notes delta needs (and the other way round, above)"
        o = f(X_mixed, [p_row], run=True, d=[row(X_mixed, run="444", tier="guide", reuse="delta:" + P[:8])])
        assert not o["ok"] and "not notes-only or guide-only" in o["reason"] and "src/b.cpp" in o["reason"], "a code file in the delta is refused: " + str(o)
        for tier in ("filter", "push", "notes", "guide"):
            o = f(X_guide, [row(P, tier=tier)])
            assert not o["ok"] and "no ancestor" in o["reason"], (tier, o)
        for what, pr in (("red", row(P, res="red")), ("no run id", row(P, run="")), ("another sha", row(X_notes))):
            assert not f(X_guide, [pr])["ok"], what
        assert not real_green(row(P, tier="guide")) and not real_green(row(P, tier="notes")) and real_green(row(P)) and real_green(row(P, tier="full"))
        assert real_green(row(P, reuse="reused:abcd1234")), "a reused verdict is a real green of its tree"
        assert real_green(["d", "b", P[:8], P[:8], "green", "", "111"]), "older 7-column rows"
        o = f(X_same, [p_row], run=True)
        assert o["ok"] and o["kind"] == "none" and "same tree" in o["text"], o
        o = f(X_chain, [p_row], run=True, d=[row(X_chain, run="555", tier="notes", reuse="delta:" + X_guide[:8])])
        assert not o["ok"] and "no green guide-tier run" in o["reason"], "the base is P (the guide commit between has no T0 of its own), and a notes run for X's delta from it is not the guide run it needs: " + str(o)
        o = f(X_chain, [p_row], run=True, d=[row(X_chain, run="555", tier="guide", reuse="delta:" + P[:8])])
        assert o["ok"] and o["kind"] == "guide" and o["base"] == P[:8], "two commits after P (guide, then a note): the delta P..X is still guide-only: " + str(o)
        # a merge commit that brings main's code in is not a notes delta (the first-parent chain, the diff of P..X)
        git("checkout", "-q", "-b", "mrg", X_guide), git("checkout", "-q", "main"), wr("src/c.cpp", "int c;\n"), git("add", "-A"), git("commit", "-qm", "main moves")
        git("checkout", "-q", "mrg"), git("merge", "-q", "--no-edit", "main")
        X_merge = git("rev-parse", "HEAD")
        o = f(X_merge, [p_row], run=True)
        assert not o["ok"] and "src/c.cpp" in o["reason"], o
        # the CLI says the same (ready.sh and t0-ci.sh run origin/main's copy of this file)
        rf = os.path.join(r, "results.tsv")
        open(rf, "w").write("\t".join(p_row) + "\n")
        open(os.path.join(r, "delta.tsv"), "w").write("\t".join(row(X_guide, run="222", tier="guide", reuse="delta:" + P[:8])) + "\n")
        for cmd, ok in (("reuse-check", True), ("reuse-plan", True)):
            p = subprocess.run([sys.executable, "-I", os.path.abspath(__file__), cmd, "--repo", r, "--head", X_guide, "--results", rf, "--root", r], capture_output=True, text=True)
            assert (p.returncode == 0) == ok and json.loads(p.stdout)["kind"] == "guide", (cmd, p.stdout, p.stderr)
        p = subprocess.run([sys.executable, "-I", os.path.abspath(__file__), "reuse-check", "--repo", r, "--head", X_mixed, "--results", rf, "--root", r], capture_output=True, text=True)
        assert p.returncode == 1 and json.loads(p.stdout)["ok"] is False
    finally:
        shutil.rmtree(r, ignore_errors=True)


def guide_real_tree_test():
    """The frozen guide test list against this repository: a new test that opens the guide, a new size variant or a renamed test fails here."""
    names, stems, unparsed, loose = guide_ui_computed(ROOT)
    assert names == sorted(GUIDE_UI_TESTS), ("GUIDE_UI_TESTS is stale: run `tools/ci/t0_notes.py guide-freeze` and paste it", sorted(set(names) ^ set(GUIDE_UI_TESTS)))
    assert not loose, f"a guide-opening script in a tests/ui sub-folder is not in the guide tier: {loose}"
    assert not any(st in u for u in unparsed for st in stems), f"a guide-opening script is registered in a way t0_notes.py cannot read: {unparsed}"
    text = re.sub(r"(?m)(^|\s)#.*$", "", open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8").read())
    explicit, excl, _ = cmake_ui_registry(ROOT)
    reg = set(re.findall(r"add_test\(\s*NAME\s+(\w+)", text)) | {n for v in explicit.values() for n in v}
    reg |= {"ui_" + f[:-5] for f in os.listdir(os.path.join(ROOT, "tests", "ui")) if f.endswith(".sfui") and not any(re.search(x, "/" + f) for x in excl)}
    missing = sorted(guide_required() - reg - {"marks"})
    assert not missing, f"the guide tier names tests CMakeLists.txt does not register: {missing}"
    # what the hand map picks for docs/guide/* and website/guide/* is inside what the guide tier runs
    names, why = hand_map_names(ROOT, ["docs/guide/quick-tour.md", "docs/guide/whats-new.md", "docs/guide/img/a.png", "website/guide/x/y.html"])
    left = sorted(n for n in names if n not in guide_required() and n not in NOTES_TESTS)
    assert not left, f"the hand map picks tests for docs/guide that the guide tier does not run: {left} (add them to GUIDE_UI_EXTRA)"
    # every guide-tier python test is one the notes checks can also run or a ctest the build registers: nothing that needs a display name typo
    assert set(GUIDE_UI_EXTRA).isdisjoint(GUIDE_UI_TESTS)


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
        guide_self_test(d)
    guide_real_tree_test()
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
