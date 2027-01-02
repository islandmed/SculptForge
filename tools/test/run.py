#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The one way every tier runs ctest (docs/testing-flow.md): ctest plus a test cache, a flake rerun and a time budget.

  tools/test/run.py --build build [--cache DIR] [--budget 20] [--flaky-log tests/flaky.md] [-- ctest args...]
  tools/test/run.py --remeasure FILE... [--time-limit SECONDS]     (FILE: written by a run with --remeasure-later)
  tools/test/run.py --self-test

* Nightly tests (label `nightly`) never run here unless the ctest args pick labels (-L nightly, -L bench: any -L
  takes every test with that label, nightly ones too): T3 runs them.
* Test cache (--cache, or $SF_TEST_CACHE): every test gets a fingerprint, the hash of everything it can read: its
  program (the built file), every file or folder its command names, the app's assets and test data for app tests,
  the test's ENVIRONMENT and the SF_/SCULPTFORGE_/SDL_/GL driver variables of this run. Tests that read the whole tree
  (marks, the guide, release notes...) hash every tracked file. A test that passed with the same fingerprint on this
  machine is skipped and reported as cached; a pass on the first try is recorded. Never on CI (nothing persists).
* Flakes: failed tests run once more, by name (ctest --rerun-failed's test numbers can shift). A pass on the rerun is a
  flake: logged (`flaky: name` lines, appended to --flaky-log), not cached, and does not fail the run. A test in tests/quarantine.txt (owner, date)
  doesn't block until its date, then blocks again until it is fixed or deleted. A test labelled `flaky` that fails twice is
  reported but never fails the run either (it never blocks a release; fix it or delete it).
* Crashes: a first try that ended by a signal (ctest's word for it, a wrapper's or a warm UI server's line, a sanitizer report), or a
  UI test that broke off without a FAIL line or its own exit line, is red whatever the rerun says; no quarantine and no `flaky`
  label excuses it. The rerun still runs, for its log: `CRASHED: name (how): crashed, passed on retry: RED`, both outputs in
  BUILD/crashes/NAME/try-1.txt and try-2.txt. A TIMEOUT or a lost graphics device is no crash.
* Label `timing` (the strict speed checks, tools/test/timing_gate.py): never cached, never rerun, its output always printed.
* Budget: a non-nightly test that took longer than --budget seconds (default $SF_TEST_BUDGET or 20; 0 = off) fails
  the run, with the list. Make it wait on events instead of fixed frames, split it, or label it nightly. An
  over-budget ctest entry runs once more alone first (--no-alone: not): only a test over budget alone counts, so a
  busy machine's parallel run doesn't fail an innocent UI test.
* Two steps (ci.yml): with --remeasure-later FILE the run gives its test verdict (pass/fail, flake reruns) and only
  writes the over-budget tests to FILE; --remeasure FILE then runs them alone and judges the budget, in its own step
  with its own timeout, so a long remeasure can't take the test verdict with it. It prints `remeasure: N over budget`,
  or `remeasure ran out of time: not measured` (and a missing FILE is "not measured" too): both red, never green.
Exit code: 0 green, 1 a real failure or a test over budget, 2 ctest itself could not run, 4 only GPU-lost failures
(the output says the graphics device went away: the machine, not the code).
"""
import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import time
from xml.sax.saxutils import escape as xml_escape
try:
    import xml.etree.ElementTree as ET
    ET.fromstring("<a/>")
except ImportError:  # some system Pythons (Rocky 8's 3.12) ship a pyexpat that doesn't load: plain ctest then
    ET = None

ENV_PREFIXES = ("SF_", "SCULPTFORGE_", "SDL_", "GALLIUM_", "LIBGL_", "MESA_", "__GLX_")
ENV_IGNORE = {"SDL_APP_ID"}
# Tests that read files their command doesn't name: hashed as globs (repo-relative). "*" = every tracked file.
READS = {
    "marks": ["*"], "marks_self_test": ["tools/check_marks.py"], "public_email": ["*"], "public_email_self_test": ["tools/check_public_email.py"],
    "guide_site": ["*"], "guide_menu_paths": ["*"], "ui_guide_shortcuts": ["docs/guide"],
    "release_notes": ["tools/release"], "release_notes_fragments": ["changes", "tools/release"],
    "release_script_beta": ["*"], "upstream_watch": ["tools/upstream-watch"],
    "brush_gallery_index": ["tools/brush-gallery"], "insider_drops": ["tools/drops"],
    "blender_exchange": ["addons/blender", "tests/blender"], "blender_addon_package": ["addons/blender"],
    "maya_shelf_script": ["integrations/maya", "tests/maya"], "max_script": ["integrations/max", "tests/max"], "link_worker": ["services/link-worker"],
    "release_smoke": ["tests/release_smoke.py", "tests/ui/release_smoke.sfui"],
    "else_if_chains": ["src"], "test_hook_guard": ["src", "cmake/Dependencies.cmake"],
    "gles_shaders": ["src/render", "tests/data/mesh_variants.txt"], "gles_shaders_self_test": ["tools/dev/check_gles_shaders.py"],
}
APP_READS = ["assets", "tests/ui/data", "docs/guide"]  # the app loads these at run time (docs/guide: Help)
UNIT_READS = ["tests/data"]


MEMO = {"file": {}, "path": {}, "tree": {}}


def forget():
    for m in MEMO.values():
        m.clear()


def sha_file(path):
    memo = MEMO["file"]
    try:
        st = os.stat(path)
    except OSError:
        return "missing"
    if not stat.S_ISREG(st.st_mode):
        return "special"  # a FIFO/socket/device left in a tree (11-09: a test's leftover pipe blocked open() for a day)
    key = (path, st.st_mtime_ns, st.st_size)
    if key not in memo:
        h = hashlib.sha256()
        with open(path, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
        memo[key] = h.hexdigest()
    return memo[key]


def sha_path(path):
    memo = MEMO["path"]
    if path in memo:
        return memo[path]
    if os.path.isdir(path):
        h = hashlib.sha256()
        for d, dirs, files in os.walk(path):  # lazy: the prune below only works before os.walk descends (sorted(os.walk()) hashed all of build/)
            dirs[:] = sorted(x for x in dirs if x not in (".git", "build", "__pycache__", "node_modules"))
            for f in sorted(files):
                p = os.path.join(d, f)
                h.update(f"{os.path.relpath(p, path)}\0{sha_file(p)}\n".encode())
        memo[path] = h.hexdigest()
    else:
        memo[path] = sha_file(path)
    return memo[path]


def tree_hash(root):
    memo = MEMO["tree"]
    """Every tracked and new file of the work tree (what a whole-tree test can read)."""
    if root not in memo:
        out = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=root, capture_output=True)
        h = hashlib.sha256()
        for f in sorted(x for x in out.stdout.decode(errors="replace").split("\0") if x):
            h.update(f"{f}\0{sha_file(os.path.join(root, f))}\n".encode())
        memo[root] = h.hexdigest() if out.returncode == 0 else f"no-git-{time.time()}"  # no git: never cached
    return memo[root]


def load_tests(build, ctest_args):
    out = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1", *ctest_args], capture_output=True, text=True)
    if out.returncode != 0:
        return None
    tests = []
    for t in json.loads(out.stdout).get("tests", []):
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        tests.append({"name": t["name"], "command": t.get("command", []), "labels": props.get("LABELS", []),
                      "env": props.get("ENVIRONMENT", []), "disabled": bool(props.get("DISABLED")),
                      "cwd": props.get("WORKING_DIRECTORY", build), "timeout": props.get("TIMEOUT")})
    return tests


def fresh_work_dirs(build, tests):
    """Each UI test's own working folder (CMakeLists.txt, sculptforge_ui_test: build/ui-work/NAME), made and empty before every try (the
    first, the rerun, the solo measure): a build unpacked on another machine may lack it, and a file the try before left there would
    stand in for one this try never wrote. Only the tests about to run: a red test's files stay for a look."""
    home = os.path.join(os.path.realpath(build), "ui-work") + os.sep
    for t in tests:
        cwd = os.path.realpath(t["cwd"])
        if cwd.startswith(home):
            shutil.rmtree(cwd, ignore_errors=True)
            os.makedirs(cwd, exist_ok=True)


def keep_first_try(build, t, said):
    """build/first-try/NAME: a red test's log and its failure pictures from the first try, before the retry writes over them.
    Kept only when the retry passes (run_tests drops the rest: a test that stays red has its last try's)."""
    home = os.path.join(build, "first-try", t["name"])
    os.makedirs(home, exist_ok=True)
    with open(os.path.join(home, "log.txt"), "w", encoding="utf-8", errors="replace") as f:
        f.write(said[-200000:])
    cmd = t.get("command") or []
    shots = cmd[cmd.index("--ui-out") + 1] if "--ui-out" in cmd[:-1] else ""
    for n in sorted(os.listdir(shots) if os.path.isdir(shots) else [])[:200]:
        if (n.startswith("FAIL-") and n.endswith(".png")) or (n.startswith("replay-") and n.endswith(".sfui")):
            shutil.copy(os.path.join(shots, n), os.path.join(home, n))


def fingerprint(t, root, build, run_env):
    h = hashlib.sha256()
    # (Its working folder, seen from the build: a pass in a folder shared with other tests says nothing about one in its own.)
    h.update(json.dumps([t["name"], t["command"], sorted(t["env"]), sorted(run_env.items()), os.path.relpath(t["cwd"], build)]).encode())
    is_app = False
    cmd = t["command"]
    for i, arg in enumerate(cmd):
        if i and cmd[i - 1] in ("--ui-out", "--out", "-o"):
            continue  # where the test writes (screenshots): an output, not an input
        for a in re.split(r"[=;]", arg):
            if a and (os.path.isabs(a) or "/" in a):
                p = os.path.normpath(a if os.path.isabs(a) else os.path.join(t["cwd"], a))
                if os.path.isdir(p) and not os.path.relpath(p, build).startswith(".."):
                    continue  # a folder in the build tree is one the tests write (crash-log-test, test-tmp)
                if os.path.exists(p):
                    h.update(f"{p}\0{sha_path(p)}\n".encode())
                    is_app |= os.path.basename(p) in ("sculptforge", "sculptforge.exe")
                    # a script's sibling modules
                    if p.endswith(".py") and not os.path.relpath(p, root).startswith(".."):
                        h.update(sha_path(os.path.dirname(p)).encode())
    exe = shutil.which(t["command"][0]) if t["command"] else None
    if exe:
        h.update(sha_file(exe).encode())
    reads = READS.get(t["name"], [])
    if is_app:
        reads = reads + APP_READS
    if t["name"].startswith("sculptforge_tests"):
        reads = reads + UNIT_READS
    if not exe or t["command"][0].endswith(("python", "python3", "python3.exe", "python.exe", "bash", "node", "cmake")) \
            and t["name"] not in READS:
        reads = ["*"]  # a script test nobody listed: it may read anything
    for r in reads:
        h.update((tree_hash(root) if r == "*" else sha_path(os.path.join(root, r))).encode())
    return h.hexdigest()


def load_slow_list(path):
    """tests/slow_tests.txt: `name seconds plan...` lines (# comments). Names of sculptforge_tests cases are written
    `sculptforge_tests: case`."""
    out = {}
    try:
        for line in open(path, encoding="utf-8"):
            line = line.split("#", 1)[0].strip()
            m = re.match(r"(sculptforge_tests: \S+|\S+)\s+([0-9.]+)", line)
            if m:
                out[m.group(1)] = float(m.group(2))
    except OSError:
        pass
    return out


def load_quarantine(path):
    """tests/quarantine.txt: `name | owner | YYYY-MM-DD | task | why [| match]` lines (# comments): a known flake, fixed or
    deleted by its owner before that date in the named task (a line without a task quarantines nothing). match: text every
    FAIL line of the failure must hold (`[monkey 1064]`), so another case of the same test still blocks.
    -> {name: (owner, date, task, match)}"""
    out = {}
    try:
        for line in open(path, encoding="utf-8"):
            line = line.split("#", 1)[0].strip()
            parts = [p.strip() for p in line.split("|")]
            if len(parts) >= 4 and parts[3] and re.fullmatch(r"\d{4}-\d{2}-\d{2}", parts[2]):
                out[parts[0]] = (parts[1], parts[2], parts[3], parts[5] if len(parts) > 5 else "")
    except OSError:
        pass
    return out


def split_failures(failed, labels, quarantine, today, said=None, crashed=()):
    """-> (blocking, tolerated, notes): a `flaky` label or a quarantine line before its date doesn't block; a quarantine
    past its date does (fix it or delete it: a test nobody owns doesn't stay), and so does a failure whose FAIL lines
    aren't all the quarantined case (its match). A crash (crashed) always blocks. said: test -> its output; the notes name the failing cases."""
    blocking, tolerated, notes = [], [], []
    for n in failed:
        q = quarantine.get(n)
        fails = [l.strip() for l in (said or {}).get(n, "").splitlines() if l.lstrip().startswith("FAIL")]
        cases = (": " + " / ".join(fails[:3]) + (f" (+{len(fails) - 3} more)" if len(fails) > 3 else "")) if fails else ""
        if n in crashed:
            blocking.append(n)
            if q or "flaky" in labels.get(n, []):
                notes.append(f"{n} crashed: {'its quarantine' if q else 'the label flaky'} doesn't excuse that")
        elif q and today <= q[1] and q[3] and not (fails and all(q[3] in l for l in fails)):
            blocking.append(n)
            notes.append(f"{n} is quarantined for {q[3]} only, and this failure isn't that case{cases or ' (no FAIL lines)'}")
        elif q and today <= q[1]:
            tolerated.append(n)
            notes.append(f"failed but quarantined until {q[1]} (owner {q[0]}, {q[2]}; does not block): {n}{cases}")
        elif q:
            blocking.append(n)
            notes.append(f"quarantine of {n} ran out {q[1]} (owner {q[0]}, {q[2]}): fix it or delete it")
        elif "flaky" in labels.get(n, []):
            tolerated.append(n)
            notes.append(f"failed but labelled flaky (does not block): {n}")
        else:
            blocking.append(n)
    return blocking, tolerated, notes


def parallel_jobs(args):
    """N of ctest's -jN / -j N / --parallel N (1 when absent)."""
    for i, x in enumerate(args):
        m = re.fullmatch(r"-j(\d+)", x)
        if m:
            return int(m.group(1))
        if x in ("-j", "--parallel") and i + 1 < len(args) and args[i + 1].isdigit():
            return int(args[i + 1])
    return 1


def names_args(names, args):
    """Run exactly these tests again, by NAME. (ctest --rerun-failed goes by test number, and the numbers can shift between
    the two runs: 11-24 a T0's rerun of #523 ran ui_generate_candidates_2880 instead of ui_async_stroke_undo_view_1440, so
    that flake never got its rerun and turned 11 runs red.) Fixtures (the warm UI servers) come along as with any -R."""
    return ["-R", "^(" + "|".join(re.escape(n) for n in names) + ")$", *rerun_args(args)]


def rerun_args(args):
    """The options a rerun keeps: the configuration (-C X: a multi-config build runs nothing without it) and -j."""
    keep, i = [], 0
    while i < len(args):
        x = args[i]
        if x in ("-C", "--build-config", "-j", "--parallel") and i + 1 < len(args) and not args[i + 1].startswith("-"):
            keep += [x, args[i + 1]]
            i += 2
            continue
        if re.fullmatch(r"-C.+|-j\d*", x):
            keep.append(x)
        i += 1
    return keep


RERUN_FLOOR, RERUN_GRACE = 900, 60  # seconds


def rerun_limit(names, entry, res, jobs):
    """Seconds the rerun of these entries may take in all. Per entry twice its first time (at least RERUN_FLOOR: a crash says little
    about the whole), or its own TIMEOUT if that is less. With `jobs` side by side; over half an hour only if one entry alone may be."""
    each = [min(max(RERUN_FLOOR, 2 * res[n][1]), entry[n].get("timeout") or float("inf")) for n in names]
    return min(max(1800, *each), max(*each, sum(each) / max(1, jobs))) + RERUN_GRACE


def alone_args(name, args):
    """One test again, alone: with the main run's -C (a multi-config build, Windows, says "Not Run" without it)."""
    return ["-R", f"^{re.escape(name)}$", *rerun_args(args)]


def without_nightly(args):
    """The ctest args with nightly tests left out, unless the args pick labels themselves (-L / --label-regex, any
    label: -L bench means every bench test, nightly ones too). ctest keeps only the last -LE: nightly folds into it. The
    label `nightly` exactly: `nightly_area` tests (a real-model check T0 runs when its area changes) are not left out."""
    if any(x in ("-L", "--label-regex") or x.startswith(("-L=", "--label-regex=")) for x in args):
        return list(args)
    args = list(args)
    le = [i for i, x in enumerate(args) if x in ("-LE", "--label-exclude") and i + 1 < len(args)]
    if le:
        args[le[-1] + 1] = f"({args[le[-1] + 1]})|^nightly$"
    else:
        args += ["-LE", "^nightly$"]
    return args


def run_env():
    return {k: v for k, v in os.environ.items() if k.startswith(ENV_PREFIXES) and k not in ENV_IGNORE}


def bounded(cmd, deadline=None, **kw):
    """subprocess.run that ends the whole process tree at `deadline` (time.monotonic(); None: no limit) and then
    returns None. Killing only ctest would leave its test running and holding the step's output open."""
    if deadline is None:
        return subprocess.run(cmd, **kw)
    left = deadline - time.monotonic()
    if left <= 0:
        return None
    if kw.pop("capture_output", False):
        kw.update(stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    p = subprocess.Popen(cmd, **kw)
    try:
        out, err = p.communicate(timeout=left)
    except subprocess.TimeoutExpired:
        kill_tree(p.pid)
        try:
            p.communicate(timeout=30)
        except subprocess.TimeoutExpired:  # a survivor holds a pipe: the step's own timeout is the backstop
            p.kill()
        return None
    return subprocess.CompletedProcess(cmd, p.returncode, out, err)


def kill_tree(pid):
    """End pid and every process under it (ctest may start a test in a process group of its own, so one killpg is not
    enough)."""
    if os.name == "nt":
        subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True)
        return
    ps = subprocess.run(["ps", "-A", "-o", "pid=,ppid="], capture_output=True, text=True).stdout
    children = {}
    for line in ps.splitlines():
        c, parent = map(int, line.split())
        children.setdefault(parent, []).append(c)
    tree, todo = [], [pid]
    while todo:
        x = todo.pop()
        tree.append(x)
        todo += children.get(x, [])
    for x in tree:  # parents first: a killed ctest starts no next test
        try:
            os.kill(x, signal.SIGKILL)
        except OSError:
            pass


def ctest(build, args, junit, deadline=None):
    cmd = ["ctest", "--test-dir", build, "--output-on-failure", "--output-junit", junit,
           "--test-output-size-passed", "1048576", *args]
    print("+ " + " ".join(cmd), flush=True)
    r = bounded(cmd, deadline)
    return None if r is None else r.returncode


# A failure whose output says the GPU went away is the machine, not the code (the PC's WSL GPU path can lose its
# device: a test that crashes the driver, or the Windows desktop resetting it). Reported apart, exit code 4 (3 is pc.sh's
# "PC unreachable").
GPU_LOST = re.compile(r"Could not find a valid EGL device|D3D12: Removing Device|Offscreen framebuffer is not supported"
                      r"|failed to create dri2 screen|GL context lost")


# How ctest names an end by a signal (Linux, macOS) or an exception (Windows) in its JUnit file.
ENDED_BY = re.compile(r"SEGFAULT|ILLEGAL|INTERRUPT|NUMERICAL|OTHER_FAULT|Bus error|(?:Subprocess|Child) \w+|Exit code 0x|.*\b(?:signal|exception)\b", re.I)
# The same said by what stood between the program and ctest, which then only sees an exit code: tools/test/warm_ui.py, a shell, a sanitizer.
SIGNALS = "Segmentation fault|Aborted|Bus error|Illegal instruction|Floating point exception|Trace/breakpoint trap"
SAID_CRASH = re.compile(r"^warm_ui: crashed: (?P<warm>.+)$"
                        rf"|^\S+: line \d+:\s+\d+ (?P<shell>{SIGNALS}|Killed)\b|^(?P<core>{SIGNALS}) \(core dumped\)"
                        r"|^(?:=+|==\d+==) ?(?:ERROR|WARNING): (?P<san>\w+Sanitizer: [\w -]{1,60})|: (?P<ub>runtime error: .{1,80})", re.M)
# A UI test that came to its end says why it is red, or at least that it ends (src/app/main.cpp finishIsolated); the network guard ends it on purpose.
UI_ENDED = re.compile(r"^\s*(?:\w+: )?FAIL\b|^sculptforge: exit \d+|SF_NETWORK_GUARD:|^warm_ui: cold run timed out|test output was removed", re.M)


def crashes(junit, entry):
    """{test: how} for the red tests of this run that crashed: ended by a signal, or a UI test that broke off with no word of
    its own. Not a TIMEOUT, and not when the graphics device went away."""
    if ET is None:
        return {}
    try:
        root = ET.parse(junit).getroot()
    except (OSError, ET.ParseError):
        return {}
    out = {}
    for tc in root.iter("testcase"):
        name, why = tc.get("name"), [f.get("message") or "" for f in tc.iter("failure")]
        said = "".join(so.text or "" for so in tc.iter("system-out"))
        if not why or any(w.startswith("Timeout") for w in why) or GPU_LOST.search(said):
            continue
        cmd = entry.get(name, {}).get("command") or []
        if how := next((w for w in why if ENDED_BY.match(w)), ""):
            out[name] = how
        elif m := SAID_CRASH.search(said):
            out[name] = next(g for g in m.groups() if g).strip()
        elif ("--ui-test" in cmd or "--benchmark-script" in cmd) and why[0] == "Failed" and not UI_ENDED.search(said):
            out[name] = "broke off without a FAIL line"
    return out


def keep_crash(build, name, tries):
    """BUILD/crashes/NAME/try-1.txt, try-2.txt: what each try said (the retry of a crash is only there to be compared with it)."""
    home = os.path.join(build, "crashes", name)
    os.makedirs(home, exist_ok=True)
    for i, text in enumerate(tries, 1):
        with open(os.path.join(home, f"try-{i}.txt"), "w", encoding="utf-8", errors="replace") as f:
            f.write(text[-400000:] or "(no output)\n")


FAIL_LINE = re.compile(r"^(?:FAIL\b|FAILED\b|TIMEOUT\b|.*\b(?:assert|error|exception|crash|lost)\b)", re.I)


# An absolute path of 2+ segments (/a/b, C:\a\b, a trailing separator too), not the tail of a relative one (src/app/x, 4/255, 58%/x).
ABS_PATH = re.compile(r"(?<![\w.%/\\])(?:[A-Za-z]:)?(?:[\\/][\w.+~@<>-]+){2,}[\\/]?")
# A home folder (/home/u, C:\Users\Ann Lee): its name may hold spaces or an apostrophe; group 1 is what follows it.
HOME_PATH = re.compile(r"(?<![\w.%/\\])(?:[A-Za-z]:)?[\\/](?:home|Users)[\\/][\w.<>@+~-]+(?:[ '][\w.<>@+~-]+)*"
                       r"((?:[\\/][\w.+~@<>-]+)*)[\\/]?", re.I)
FILE_URL = re.compile(r"\bfile://(?:/(?=[A-Za-z]:)|(?=/))")


def _last_segment(p):
    return re.split(r"[\\/]", p.rstrip("\\/"))[-1]


def failure_reason(out):
    """One line for a retried test's first failure (the stage summary shows it beside "passed after retry"): the first
    FAIL/error line of its output, else its last line, capped. Absolute paths (a home folder, the PC's /root/wt, C:\\...) shrink to
    their file name: the line goes into logs that can be public and must not name a machine or a user."""
    lines = [l.strip() for l in out.splitlines() if l.strip()]
    line = next((l for l in lines if FAIL_LINE.match(l)), lines[-1] if lines else "")
    line = FILE_URL.sub("", line)  # (file:///home/u/x.png is a path like any other)
    line = HOME_PATH.sub(lambda m: _last_segment(m.group(1)) if m.group(1) else "~", line)  # (a bare home folder: its last segment is the user)
    line = ABS_PATH.sub(lambda m: _last_segment(m.group(0)), line)
    return re.sub(r"\s+", " ", re.sub(r"^FAIL\s+", "", line))[:400]


def outputs(junit):
    if ET is None:
        return {}
    try:
        root = ET.parse(junit).getroot()
    except (OSError, ET.ParseError):
        return {}
    return {tc.get("name"): "".join(so.text or "" for so in tc.iter("system-out")) for tc in root.iter("testcase")}


def near_lines(text):
    """The bars a test let pass, or not, by another compiler's twentieth ("NEAR: ..", "OVER: ..", test_screen_sculpt_ground.cpp), each with
    its TEST case: shown on a pass too, so that what is let pass is seen."""
    out, waiting = [], []
    for line in text.splitlines():
        if re.match(r"\s*(NEAR|OVER): ", line):
            waiting.append(line.strip())
        elif m := re.match(r"\[( OK |FAIL)\] (\S+)", line):
            out += [f"{x} ({m[2]})" for x in waiting]
            waiting = []
    return out + waiting


SHOWN = re.compile(r"\bremember shown_(\w+) = ([-+0-9.einfa]+)\s*$", re.M)


def shown_values(text):
    """The values a UI test keeps under a name that starts with shown_ ("remember help_search_ms shown_help_search_ms"): shown on a pass
    too, so that ordinary runs tell how close a value stays to its bar."""
    return [f"{m[1]} = {m[2]}" for m in SHOWN.finditer(text)]


INNER = re.compile(r"^\[ OK \] (\S+) \((\d+) ms\)$", re.M)


def inner_times(junit):
    """The single TEST cases inside the sculptforge_tests shards: {case: seconds} (their "[ OK ] name (N ms)" lines)."""
    if ET is None:
        return {}
    try:
        root = ET.parse(junit).getroot()
    except (OSError, ET.ParseError):
        return {}
    out = {}
    for tc in root.iter("testcase"):
        if (tc.get("name") or "").startswith("sculptforge_tests"):
            for so in tc.iter("system-out"):
                for name, ms in INNER.findall(so.text or ""):
                    out[name] = int(ms) / 1000
    return out


RUN_LINE = re.compile(r"^\[ RUN\] (\S+)$", re.M)
DONE_LINE = re.compile(r"^\[(?: OK |FAIL)\] (\S+) \(", re.M)


def timeouts(junit):
    """The tests ctest stopped at their TIMEOUT: {test: the sculptforge_tests case still running ("" if none)}."""
    if ET is None:
        return {}
    try:
        root = ET.parse(junit).getroot()
    except (OSError, ET.ParseError):
        return {}
    out = {}
    for tc in root.iter("testcase"):
        if not any((f.get("message") or "").startswith("Timeout") for f in tc.iter("failure")):
            continue
        text = "".join(so.text or "" for so in tc.iter("system-out"))
        done = set(DONE_LINE.findall(text))
        out[tc.get("name")] = next((n for n in reversed(RUN_LINE.findall(text)) if n not in done), "")
    return out


def skipped_lines(res, said):
    """A skipped test is no pass: named after the count, with its own reason (its FAIL line, else its last one)."""
    names = [n for n, (s, _) in res.items() if s == "skip"]
    return ([f"== {len(names)} of them skipped, not passed:"] if names else []) + [
        f"SKIPPED: {n}: {failure_reason(said.get(n, '')) or 'no reason given'}" for n in names]


def results(junit):
    if ET is None:
        return {}
    try:
        root = ET.parse(junit).getroot()
    except (OSError, ET.ParseError):
        return {}
    out = {}
    for tc in root.iter("testcase"):
        failed = tc.find("failure") is not None or tc.find("error") is not None or tc.get("status") == "fail"
        skipped = tc.find("skipped") is not None or tc.get("status") in ("notrun", "disabled")
        out[tc.get("name")] = ("fail" if failed else "skip" if skipped else "pass", float(tc.get("time") or 0))
    return out


def run_tests(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--build", default="build")
    ap.add_argument("--cache", default=os.environ.get("SF_TEST_CACHE", ""))
    ap.add_argument("--no-alone", action="store_true", help="count over-budget tests without rerunning them alone")
    ap.add_argument("--budget", type=float, default=float(os.environ.get("SF_TEST_BUDGET", "20")))
    ap.add_argument("--flaky-log", default="")
    ap.add_argument("--slow-list", default="tests/slow_tests.txt",
                    help="known slow tests (name seconds plan): over budget but within 1.5x their seconds is allowed")
    ap.add_argument("--quarantine", default="tests/quarantine.txt",
                    help="known flakes (name | owner | until YYYY-MM-DD | task | why): don't block until that date")
    ap.add_argument("--budget-warnings", default="",
                    help="a row (date, test, loaded s, alone s) for each test over budget under load only (default "
                         "$SF_BUDGET_WARNINGS or ~/Work/.sf/state/budget-warnings.tsv, where that folder exists)")
    ap.add_argument("--result", default="", help="write the red tests here: `failed<TAB>name` / `budget<TAB>name` lines")
    ap.add_argument("--only", default=os.environ.get("SF_RUN_ONLY", ""),
                    help="run ONLY these (comma list: a ctest name, or case:NAME for a sculptforge_tests case), each "
                         "alone, against the budget; no other test runs (a stage red on budget only: t1.sh --only-tests)")
    ap.add_argument("--times", default="", help="write name<TAB>seconds<TAB>result for every test run here")
    ap.add_argument("--threads-per-test", default="", help="'auto': SF_THREADS = cores / ctest -j for each test process")
    ap.add_argument("--junit", default="", help="also keep the first run's JUnit file here (CI: build/ctest.xml)")
    ap.add_argument("--remeasure-later", default="", metavar="FILE",
                    help="don't remeasure over-budget tests here: write them to FILE for a --remeasure step")
    ap.add_argument("--remeasure", nargs="+", default=[], metavar="FILE",
                    help="only remeasure, alone, what a --remeasure-later run wrote, and judge the budget")
    ap.add_argument("--second-tries", default="", metavar="FILE",
                    help="write the tests that passed only on the rerun, and the red ones, here (JSON; tools/ci/second_tries.py)")
    ap.add_argument("--time-limit", type=float, default=0, help="seconds --remeasure may take (0 = no limit)")
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--self-test-waits", action="store_true", help="the part of the self-test that mostly waits (ctest: test_run_waits)")
    ap.add_argument("ctest_args", nargs=argparse.REMAINDER)
    a = ap.parse_args(argv)
    if a.self_test:
        return self_test()
    if a.self_test_waits:
        if ET is None:  # (as in self_test(): without it run_tests() is plain ctest)
            print("run.py self-test of the waits: no XML parser in this Python (pyexpat): skipped")
            return 0
        self_test_two_steps()
        print("run.py self-test of the waits passed")
        return 0
    if a.remeasure:
        return run_remeasure(a.remeasure, a.time_limit, a.budget_warnings)
    if a.remeasure_later and os.path.exists(a.remeasure_later):
        os.unlink(a.remeasure_later)  # an older run's list must never stand in for this one's
    if a.second_tries and os.path.exists(a.second_tries):
        os.unlink(a.second_tries)
    args = [x for x in a.ctest_args if x != "--"]
    build = os.path.abspath(a.build)
    if ET is None:  # no JUnit to read: no cache, rerun or budget, just the tests
        print("run.py: no XML parser in this Python: plain ctest")
        return subprocess.run(["ctest", "--test-dir", build, "--output-on-failure", *args]).returncode
    root = subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True).stdout.strip() or os.getcwd()
    if os.environ.get("CI"):
        a.cache = ""
    args = without_nightly(args)
    # A parallel run loads the machine like CI: timing checks (timeLimit, tests/TestHarness.h) get CI's slack.
    if parallel_jobs(args) > 1:
        os.environ.setdefault("SF_TIME_LIMIT_SCALE", "4")
        if a.threads_per_test == "auto":
            os.environ.setdefault("SF_THREADS", str(max(2, (os.cpu_count() or 4) // parallel_jobs(args))))
    tests = load_tests(build, args)
    if tests is None:
        print(f"run.py: ctest can't list the tests in {build} (configured?)")
        return 2
    labels = {t["name"]: t["labels"] for t in tests}
    t0 = time.time()
    if a.only:
        return run_only([x for x in a.only.split(",") if x], build, args, tests, a, root)

    # Cache: skip tests whose fingerprint passed before.
    cached, prints = [], {}
    if a.cache:
        os.makedirs(a.cache, exist_ok=True)
        env = run_env()
        for t in tests:
            if t["disabled"] or "timing" in t["labels"]:  # (a speed is measured again every time, never remembered)
                continue
            fp = prints[t["name"]] = fingerprint(t, root, build, env)
            if os.path.exists(os.path.join(a.cache, fp)):
                cached.append(t["name"])
        print(f"test cache: {len(cached)} of {len(prints)} tests passed before with these exact inputs: skipped "
              f"({time.time() - t0:.1f} s to fingerprint)")
    todo = [t["name"] for t in tests if not t["disabled"] and t["name"] not in cached]
    res, inner, gpu_lost, hung, crashed = {}, {}, [], {}, {}
    shutil.rmtree(os.path.join(build, "crashes"), ignore_errors=True)  # (an older run's)
    rc, said, first, flaky, why, again, skips = 0, {}, {}, [], {}, {}, []
    with tempfile.TemporaryDirectory() as tmp:
        if todo:
            fresh_work_dirs(build, [t for t in tests if t["name"] in set(todo)])
            run_args = list(args)
            if cached:  # only the rest: their names (a subset of what the args selected, so -R gives way)
                run_args = [x for i, x in enumerate(run_args) if x not in ("-R", "--tests-regex")
                            and (i == 0 or run_args[i - 1] not in ("-R", "--tests-regex"))]
                run_args += ["-R", "^(" + "|".join(re.escape(n) for n in todo) + ")$"]
            rc = ctest(build, run_args, os.path.join(tmp, "a.xml"))
            res = results(os.path.join(tmp, "a.xml"))
            skips = skipped_lines(res, outputs(os.path.join(tmp, "a.xml")))
            inner = inner_times(os.path.join(tmp, "a.xml"))
            if a.junit and os.path.exists(os.path.join(tmp, "a.xml")):
                shutil.copy(os.path.join(tmp, "a.xml"), a.junit)
            if not res and rc != 0:
                print("run.py: ctest failed before running tests")
                return 2
            # A hang is no flake, and its rerun would hold the machine as long again: named, never rerun.
            hung = timeouts(os.path.join(tmp, "a.xml"))
            for n, case in hung.items():
                print(f"TIMEOUT: {n}" + (f" hung in {case}" if case else ""), flush=True)
            failed = [n for n, (s, _) in res.items() if s == "fail" and n not in hung and "timing" not in labels.get(n, [])]
            for n, text in outputs(os.path.join(tmp, "a.xml")).items():  # a speed check's numbers show on a pass too, and it gets no rerun
                if "timing" in labels.get(n, []):
                    print(f"\n{n}:\n{text.strip()}", flush=True)
                elif n.startswith("ui_") and res.get(n, ("",))[0] == "pass" and (shown := shown_values(text)):
                    print(f"{n}: {', '.join(shown)}", flush=True)
            for n, text in outputs(os.path.join(tmp, "a.xml")).items():
                for line in near_lines(text):
                    print(f"{n}: {line}", flush=True)
            flaky, why = [], {}
            if failed:
                print(f"\nrerunning {len(failed)} failed test(s) once: {' '.join(failed)}", flush=True)
                first = outputs(os.path.join(tmp, "a.xml"))
                entry = {t["name"]: t for t in tests}
                shutil.rmtree(os.path.join(build, "first-try"), ignore_errors=True)
                for n in failed:
                    keep_first_try(build, entry[n], first.get(n, ""))
                crashed = {n: how for n, how in crashes(os.path.join(tmp, "a.xml"), entry).items() if n in failed}
                cases = {n: c for n in failed if (c := failed_cases(entry[n], first.get(n, "")))}
                whole = [n for n in failed if n not in cases]
                again = {}
                if whole:
                    fresh_work_dirs(build, [entry[n] for n in whole])
                    # A limit from outside, as ctest's own did not hold: on a Mac without its graphics driver a rerun with TIMEOUT 600 sat
                    # there for 59 minutes, with only ctest itself left (12-22).
                    limit = rerun_limit(whole, entry, res, parallel_jobs(args))
                    if ctest(build, names_args(whole, args), os.path.join(tmp, "b.xml"), time.monotonic() + limit) is None:
                        report(f"timed out on the rerun after {limit:.0f} s, the first failure stands:{named(whole)}")
                    again = results(os.path.join(tmp, "b.xml"))
                    said = outputs(os.path.join(tmp, "b.xml"))
                for n, red in cases.items():
                    again[n], said[n] = rerun_cases(entry[n], red)
                gpu_lost = [n for n in failed if n not in crashed and again.get(n, ("fail",))[0] != "pass" and GPU_LOST.search(said.get(n, ""))]
                for n, how in crashed.items():
                    passed = again.get(n, ("fail",))[0] == "pass"
                    keep_crash(build, n, [first.get(n, ""), said.get(n, "")])
                    print(f"CRASHED: {n} ({how}): crashed, {'passed on retry' if passed else 'red on retry too'}: RED")
                for n in failed:
                    if n not in crashed and again.get(n, ("fail",))[0] == "pass":
                        res[n] = ("pass", again[n][1])
                        if GPU_LOST.search(first.get(n, "")):
                            print(f"gpu: {n} failed with the graphics device gone, then passed: not a flake")
                        else:
                            flaky.append(n)
                            why[n] = failure_reason(first.get(n, ""))
                            res[n] = ("flaky", res[n][1])
            for n in failed:
                if n not in flaky and n not in crashed:  # (a crash's first try is what to look at, its pictures too)
                    shutil.rmtree(os.path.join(build, "first-try", n), ignore_errors=True)
            for n in flaky:
                print(f"flaky: {n} passed after retry ({why.get(n) or 'no output kept'})")
            if flaky and a.flaky_log:
                sha = subprocess.run(["git", "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
                # The machine as a description (SF_MACHINE, else OS and CPU), never its host name: the file is public.
                machine = os.environ.get("SF_MACHINE") or f"{platform.system()} {platform.machine()}, -j{parallel_jobs(args)}"
                rows = "".join(f"| {time.strftime('%Y-%m-%d')} | {n} | {machine} | {sha} |\n" for n in flaky)
                text = open(a.flaky_log, encoding="utf-8").read() if os.path.exists(a.flaky_log) else FLAKY_HEADER
                at = text.find("\n## ")  # (into the table, above the notes that follow it)
                text = text.rstrip("\n") + "\n" + rows if at < 0 else text[:at].rstrip("\n") + "\n" + rows + text[at:]
                with open(a.flaky_log, "w", encoding="utf-8") as f:
                    f.write(text)
    if a.second_tries:  # (a pass after a lost graphics device is no flake, but it is a second try)
        second = [n for n in again if res.get(n, ("",))[0] in ("pass", "flaky")]
        write_second_tries(a.second_tries, second, [n for n, (s, _) in res.items() if s == "fail"], first, why)
    # Record first-try passes in the cache.
    if a.cache:
        for n, (s, _) in res.items():
            if s == "pass" and n in prints:
                open(os.path.join(a.cache, prints[n]), "w").write(f"{n} {time.strftime('%Y-%m-%dT%H:%M:%S')}\n")
    quarantine = load_quarantine(os.path.join(root, a.quarantine) if not os.path.isabs(a.quarantine) else a.quarantine)
    real, tolerated, notes = split_failures([n for n, (s, _) in res.items() if s == "fail" and n not in gpu_lost], labels,
                                            quarantine, time.strftime("%Y-%m-%d"), said, crashed)
    # The budget is per test: a ctest entry, or one TEST case inside a sculptforge_tests shard (a shard is many tests).
    slow = sorted(((d, n) for n, (s, d) in res.items() if a.budget > 0 and d > a.budget and s != "skip"
                   and "nightly" not in labels.get(n, []) and not n.startswith("sculptforge_tests")), reverse=True)
    slow += sorted(((d, f"sculptforge_tests: {n}") for n, d in inner.items() if a.budget > 0 and d > a.budget
                    and not n.startswith("nightly_")), reverse=True)
    if a.times:
        with open(a.times, "w") as f:
            f.write("".join(f"{n}\t{d:.2f}\t{s}\n" for n, (s, d) in sorted(res.items())))
            f.write("".join(f"{n}\t0\tcached\n" for n in cached))
            f.write("".join(f"case:{n}\t{d:.2f}\tpass\n" for n, d in sorted(inner.items())))
    print(f"\n== {len(res)} run, {len(cached)} cached, {len(real)} failed, {sum(s == 'flaky' for s, _ in res.values())} flaky, "
          f"{len(slow)} over the {a.budget:g} s budget; {time.time() - t0:.0f} s")
    for line in skips + notes:
        print(line)
    known = load_slow_list(os.path.join(root, a.slow_list) if not os.path.isabs(a.slow_list) else a.slow_list)
    # The list's seconds are the PC's, where the budget is 20 s; a machine with a bigger budget (CI's software
    # OpenGL: 150 s) scales them the same way.
    scale = max(1.0, a.budget / 20.0)
    listed = [(d, n) for d, n in slow if n in known and d <= 1.5 * known[n] * scale]
    slow = [(d, n) for d, n in slow if (d, n) not in listed]
    for d, n in listed:
        print(f"known slow: {n} {d:.1f} s (tests/slow_tests.txt: {known[n]:g} s; make it fast, then delete its line)")
    # Over budget in a parallel run can be the machine's load (0.16.8: one unit case 20.9 s against 20 s under -j10 went
    # red and the whole 60 min stage reran): each such test, a ctest entry or one sculptforge_tests case, runs once more
    # alone on this build. Only a test still over its budget alone counts; over only under load is a warning (+ a row for
    # whoever fixes the flake). SLOWDOWN (3) of them over alone too is a real slowdown: the rest fail without a rerun.
    if a.remeasure_later:  # the verdict first; the budget is the --remeasure step's to judge
        write_pending(a.remeasure_later, build, args, a.budget, [(d, n, known.get(n)) for d, n in slow], res)
        flakes = [n for n, (s, _) in res.items() if s == "flaky"]
        report(f"tests: {len(res)} run, {len(real)} failed{named(real)}, {len(flakes)} flaky{named(flakes)}, "
               f"{len(slow)} over budget under load (remeasured in the next step)", red=bool(real))
        slow = []
    if slow and not a.no_alone:
        with tempfile.TemporaryDirectory() as tmp2:
            run_alone = alone_runner(build, args, tests, tmp2)
            slow, warned = remeasure(slow, run_alone, known, scale, a.budget)
        note_budget_warnings(warned, a.budget_warnings or os.environ.get(
            "SF_BUDGET_WARNINGS", os.path.expanduser("~/Work/.sf/state/budget-warnings.tsv")))
    for d, n in slow:
        why = f"1.5x its {known[n] * scale:g} s in tests/slow_tests.txt" if n in known else f"the {a.budget:g} s budget"
        print(f"over budget: {n} {d:.1f} s, over {why} (wait on events, use a smaller mesh, split it, or label it nightly)")
    if a.result:  # what is red, for t1.sh (a stage red on budget only reruns just those: --only)
        with open(a.result, "w", encoding="utf-8") as f:
            f.write("".join(f"failed\t{n}\n" for n in real) + "".join(f"budget\t{n}\n" for _, n in slow))
    for n in real:
        print(f"FAILED: {n}" + (f" (timed out in {hung[n]})" if hung.get(n) else " (timed out)" if n in hung else ""))
    if gpu_lost:
        print(f"GPU lost: {len(gpu_lost)} test(s) failed twice with the graphics device gone ({' '.join(gpu_lost[:8])}): "
              "the machine, not the code; run them again (ctest --rerun-failed)")
    return 1 if real or slow else 4 if gpu_lost else 0


CASES_RAN = re.compile(r"^(\d+) tests, \d+ checks, \d+ failures\s*$", re.M)
CASE_ENDED = re.compile(r"^\[( OK |FAIL)\] (\S+) \(\d+ ms\)\s*$", re.M)


def failed_cases(t, out):
    """The TEST cases that failed in a `sculptforge_tests --nightly ...` entry that ran to its end. A rerun repeats only those, not
    minutes of cases that passed (12-22: one red case repeated all of nightly_voxel). Otherwise []: the whole entry. That is after a
    crash, and when there are not as many result lines as cases that ran: one hidden behind unfinished output may be a second red case."""
    ran, ended = CASES_RAN.search(out), CASE_ENDED.findall(out)
    if "--nightly" not in t["command"] or not ran or len(ended) != int(ran[1]):
        return []
    return list(dict.fromkeys(name for how, name in ended if how == "FAIL"))


def rerun_cases(t, cases, limit=900):
    """((status, seconds), output) of these cases once more, in the entry's own program and environment. A pass needs each of them
    reported OK and the program's own exit 0."""
    env = dict(os.environ)
    env.update(kv.split("=", 1) for kv in (t["env"] if isinstance(t["env"], list) else []) if "=" in kv)
    cmd = [*t["command"][:t["command"].index("--nightly") + 1], *cases]
    print("+ " + " ".join(cmd), flush=True)
    t0 = time.monotonic()
    r = bounded(cmd, t0 + limit, cwd=t["cwd"], env=env, capture_output=True, text=True, errors="replace")
    out = "" if r is None else r.stdout + r.stderr
    print(out[-20000:] if r is not None else f"timed out after {limit} s", flush=True)
    ok = r is not None and r.returncode == 0 and all(re.search(rf"^\[ OK \] {re.escape(c)} \(", out, re.M) for c in cases)
    return ("pass" if ok else "fail", time.monotonic() - t0), out


def write_second_tries(path, second, failed, first, why):
    """--second-tries: this job's list for the merge queue (tools/ci/second_tries.py), written also when it is empty and when tests stayed red.
    A unit test shard is named by its red cases (case:NAME): the shard's own name stands for a sixteenth of all unit tests."""
    def named_by_case(n):
        return ["case:" + c for c in dict.fromkeys(c for how, c in CASE_ENDED.findall(first.get(n, "")) if how == "FAIL")] or [n]

    def entries(names):
        return [{"test": x, "why": why.get(n) or failure_reason(first.get(n, ""))} for n in names for x in named_by_case(n)]

    with open(path, "w", encoding="utf-8") as f:
        json.dump({"job": os.environ.get("SF_JOB", ""), "attempt": int(os.environ.get("GITHUB_RUN_ATTEMPT") or 1),
                   "second": entries(second), "failed": entries(failed)}, f, indent=1)


def alone_runner(build, args, tests, tmp, deadline=None):
    """run_alone(name) -> (status, seconds): a ctest entry through ctest -R, `sculptforge_tests: case` in its shard's
    program. Status "timeout": the deadline passed before it was measured."""
    shard = next((t for t in tests if t["name"].startswith("sculptforge_tests") and t["command"]), None)

    def run_alone(n):
        if n.startswith("sculptforge_tests: "):
            return case_alone(shard, n.split(": ", 1)[1], deadline)
        xml = os.path.join(tmp, "alone.xml")
        if os.path.exists(xml):
            os.unlink(xml)  # (the last test's result must not answer for this one)
        fresh_work_dirs(build, [t for t in tests if t["name"] == n])
        if ctest(build, alone_args(n, args), xml, deadline) is None:
            return "timeout", 0.0
        return results(xml).get(n, ("fail", 0.0))
    return run_alone


def named(names, cap=8):
    return f" ({' '.join(names[:cap])}{' ...' if len(names) > cap else ''})" if names else ""


def report(line, red=False):
    """A verdict line: the log, the job summary, and on CI an error annotation when it is red."""
    print(f"::error::{line}" if red and os.environ.get("CI") else line, flush=True)
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write(line + "\n\n")


def write_pending(path, build, args, budget, slow, res):
    """--remeasure-later: this run's verdict (status and seconds per test) and what is left to measure alone:
    [(loaded seconds, name, listed seconds or None)], with the driver variables the tests ran with."""
    data = {"build": build, "args": args, "budget": budget, "env": run_env(), "slow": slow, "results": res}
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path + ".part", "w", encoding="utf-8") as f:
        json.dump(data, f)
    os.replace(path + ".part", path)


def run_remeasure(paths, time_limit, warnings_path):
    """The --remeasure step: 0 only when every listed test was measured alone and is within its limit."""
    deadline = time.monotonic() + time_limit if time_limit > 0 else None
    over, unmeasured, lost = [], [], []
    for path in paths:
        try:
            with open(path, encoding="utf-8") as f:
                p = json.load(f)
            build, args, budget = p["build"], p["args"], p["budget"]
            slow = [(d, n) for d, n, _ in p["slow"]]
            known = {n: k for _, n, k in p["slow"] if k is not None}
            env = dict(p["env"])
        except (OSError, ValueError, KeyError, TypeError):
            lost.append(os.path.basename(path))
            continue
        if not slow:
            continue
        os.environ.update(env)
        scale = max(1.0, budget / 20.0)
        tests = load_tests(build, args)
        if tests is None:
            lost.append(f"{os.path.basename(path)}: ctest can't list its tests")
            continue
        missed = []
        with tempfile.TemporaryDirectory() as tmp:
            alone = alone_runner(build, args, tests, tmp, deadline)

            def run_alone(n):
                s, d = alone(n)
                if s == "timeout":
                    missed.append(n)
                return s, d
            left, warned = remeasure(slow, run_alone, known, scale, budget)
        note_budget_warnings(warned, warnings_path or os.environ.get(
            "SF_BUDGET_WARNINGS", os.path.expanduser("~/Work/.sf/state/budget-warnings.tsv")))
        unmeasured += missed
        for d, n in left:
            if n not in missed:
                why = f"1.5x its {known[n] * scale:g} s in tests/slow_tests.txt" if n in known else f"the {budget:g} s budget"
                over.append(n)
                print(f"over budget: {n} {d:.1f} s, over {why} (wait on events, use a smaller mesh, split it, or label it nightly)")
    if lost:
        report(f"remeasure: no usable list from the test step ({', '.join(lost)}): not measured", red=True)
    if unmeasured:
        report(f"remeasure ran out of time: not measured{named(unmeasured)}", red=True)
    if over or not (lost or unmeasured):
        report(f"remeasure: {len(over)} over budget{named(over)}", red=bool(over))
    return 1 if over or unmeasured or lost else 0


def run_only(names, build, args, tests, a, root):
    """--only: just these tests, each once, alone, against the budget (the limit of a normal alone rerun); exit 0 when all
    pass. Writes a JUnit file (--junit) so pc.sh sees a run that happened. The caller (t1.sh --only-tests) has checked that
    every other result of this commit is green."""
    names = [("sculptforge_tests: " + n[5:]) if n.startswith("case:") else n for n in names]
    known = load_slow_list(os.path.join(root, a.slow_list) if not os.path.isabs(a.slow_list) else a.slow_list)
    scale = max(1.0, a.budget / 20.0)
    t0, red, cases = time.time(), [], []
    with tempfile.TemporaryDirectory() as tmp:
        run_alone = alone_runner(build, args, tests, tmp)
        for n in names:
            s, d = run_alone(n)
            limit = 1.5 * known[n] * scale if n in known else a.budget
            ok = s == "pass" and (a.budget <= 0 or d <= limit)
            print(f"{'ok' if ok else 'over budget' if s == 'pass' else 'FAILED'}: {n} {d:.1f} s alone (limit {limit:g} s)")
            if not ok:
                red.append(n)
            cases.append(f'<testcase name="{xml_escape(n)}" time="{d:.2f}" status="run">'
                         + ("" if ok else '<failure message="Failed"/>') + "</testcase>")
    if a.junit:
        open(a.junit, "w", encoding="utf-8").write("<testsuite>" + "".join(cases) + "</testsuite>")
    print(f"\n== {len(names)} run, 0 cached, {len(red)} failed, 0 flaky, {len(red)} over the {a.budget:g} s budget; {time.time() - t0:.0f} s")
    for n in red:
        print(f"FAILED: {n}")
    return 1 if red else 0


SLOWDOWN = 3


def remeasure(slow, run_alone, known, scale, budget, give_up=SLOWDOWN):
    """Over-budget tests [(seconds, name)] -> (still over, [(name, loaded s, alone s)] over budget under load only).
    run_alone(name) -> (status, seconds) runs ONE test once more with nothing else running. The limit alone is the same
    as in the run (the budget, or 1.5x a known-slow test's seconds): no loosening. The furthest over its limit goes first;
    once `give_up` tests are over alone too it is a real slowdown: the rest are not rerun and stay. (Until 12-22 more than
    8 over budget was called a slowdown unmeasured: 12 runs in a day went red with 9 to 30 tests, five shards side by side.)"""
    def limit_of(n):
        return 1.5 * known[n] * scale if n in known else budget
    left, warned, over_alone = list(slow), [], 0
    order = sorted(slow, key=lambda t: t[0] / limit_of(t[1]), reverse=True)
    for i, (d, n) in enumerate(order):
        if over_alone >= give_up:
            print(f"over budget: {over_alone} tests are over alone too: a slowdown, not load; {len(order) - i} more not rerun alone")
            break
        s2, d2 = run_alone(n)
        limit = limit_of(n)
        if s2 == "pass" and d2 <= limit:
            left.remove((d, n))
            warned.append((n, d, d2))
            print(f"::warning::over budget under load only: {n} {d:.1f} s in the run, {d2:.1f} s alone (not counted)")
        elif s2 != "timeout":  # (out of time is "not measured", no proof of a slowdown)
            over_alone += 1
    return left, warned


def note_budget_warnings(warned, path, today=None):
    """A row per test that was over budget under load only: date, test, loaded s, alone s. Only where the folder exists
    (the PC and the coordinator's ~/Work/.sf/state; CI has the ::warning:: line in its log)."""
    if not warned or not path or not os.path.isdir(os.path.dirname(path)):
        return
    today = today or time.strftime("%Y-%m-%d")
    with open(path, "a", encoding="utf-8") as f:
        f.write("".join(f"{today}\t{n}\t{d:.1f}\t{d2:.1f}\n" for n, d, d2 in warned))


def case_alone(shard, case, deadline=None):
    """One sculptforge_tests TEST case, alone, in the shard's own program and environment: (status, seconds). A case the
    program does not report counts as failed."""
    if not shard:
        return "fail", 0.0
    env = dict(os.environ)
    for kv in shard["env"] if isinstance(shard["env"], list) else []:
        k, _, v = kv.partition("=")
        env[k] = v
    r = bounded([shard["command"][0], case], deadline, cwd=shard["cwd"], env=env, capture_output=True, text=True)
    if r is None:
        return "timeout", 0.0
    out = r.stdout
    print(f"+ {shard['command'][0]} {case}\n" + out[-2000:], flush=True)
    m = re.search(r"^\[(?: OK |FAIL)\] " + re.escape(case) + r" \((\d+) ms\)$", out, re.M)
    ok = m and re.search(r"^\[ OK \] " + re.escape(case) + r" \(", out, re.M)
    return ("pass" if ok else "fail"), (int(m.group(1)) / 1000 if m else 0.0)


FLAKY_HEADER = """# Flaky tests

Written by tools/test/run.py (docs/testing-flow.md): a test that failed, then passed on its one automatic rerun.
A test here twice gets the `flaky` label in CMakeLists.txt (it then never blocks a release) and an owner who fixes or
deletes it; remove its lines once fixed.

| date | test | machine | commit |
|---|---|---|---|
"""


def self_test_work_dirs():
    with tempfile.TemporaryDirectory() as build:
        kept = os.path.join(build, "ui-shots", "a.png")
        left = os.path.join(build, "ui-work", "a", "left.sfproj")
        for f in (kept, left):
            os.makedirs(os.path.dirname(f))
            open(f, "w").close()
        fresh_work_dirs(build, [{"cwd": os.path.join(build, "ui-work", "a")}, {"cwd": os.path.join(build, "ui-work", "new")},
                                {"cwd": build}, {"cwd": os.path.dirname(kept)}])
        assert not os.path.exists(left) and os.path.isdir(os.path.dirname(left)), "a test's own folder is empty before a try"
        assert os.path.isdir(os.path.join(build, "ui-work", "new")), "a missing one is made"
        assert os.path.exists(kept), "nothing outside ui-work is touched"


def self_test_first_try():
    with tempfile.TemporaryDirectory() as build:
        shots = os.path.join(build, "ui-shots", "a")
        os.makedirs(shots)
        for n in ("FAIL-x.png", "replay-1.sfui", "ok.png"):
            open(os.path.join(shots, n), "w").close()
        keep_first_try(build, {"name": "ui_a", "command": ["app", "--ui-test", "a.sfui", "--ui-out", shots]}, "FAIL a.sfui:1: x\n")
        kept = sorted(os.listdir(os.path.join(build, "first-try", "ui_a")))
        assert kept == ["FAIL-x.png", "log.txt", "replay-1.sfui"], kept
        keep_first_try(build, {"name": "unit", "command": ["tests"]}, "boom")
        assert os.listdir(os.path.join(build, "first-try", "unit")) == ["log.txt"]


def self_test():
    self_test_first_try()
    self_test_work_dirs()
    q = {"a": ("qa", "2026-11-18", "x", ""), "b": ("qa", "2026-11-01", "y", ""), "m": ("qa", "2026-11-18", "t", "[monkey 1064]")}
    blocking, tolerated, notes = split_failures(["a", "b", "c", "d"], {"d": ["flaky"]}, q, "2026-11-11")
    assert (blocking, tolerated) == (["b", "c"], ["a", "d"]), (blocking, tolerated)
    assert "ran out 2026-11-01" in notes[1], notes
    out = lambda *cases: {"m": "".join(f"FAIL monkey_many.sfui:3: nothing latched [monkey {c}]\n" for c in cases)}
    assert split_failures(["m"], {}, q, "2026-11-11", out(1064))[:2] == ([], ["m"])
    b, _, nt = split_failures(["m"], {}, q, "2026-11-11", out(1064, 77))
    assert b == ["m"] and "[monkey 77]" in nt[0], nt  # another seed still blocks, and is named
    assert split_failures(["m"], {}, q, "2026-11-11", {})[0] == ["m"]  # no FAIL lines to match: blocks
    assert failure_reason("noise\nFAIL m.sfui:64: render cell x: it differs by 4/255\nmore\n") == "m.sfui:64: render cell x: it differs by 4/255"
    assert failure_reason("a\nlast line\n") == "last line" and failure_reason("") == ""  # (no FAIL line: the last one)
    assert failure_reason("FAIL m.sfui:6: x (picture: /root/wt/r014/src/build/ui-shots/m/FAIL-cell.png)") == \
        "m.sfui:6: x (picture: FAIL-cell.png)"
    assert failure_reason("error: cannot open /home/u/Work/c.txt and C:\\Users\\u\\x\\y.png") == "error: cannot open c.txt and y.png"
    assert failure_reason("error: cannot open /home/<user>") == "error: cannot open ~"  # (2 segments: the home folder itself)
    assert failure_reason("error: cwd /home/<user>/ now") == "error: cwd ~ now"  # (trailing separator)
    assert failure_reason("error: C:\\Users\\<user>") == "error: ~"
    assert failure_reason("error: file:///home/<user>/x.png") == "error: x.png"  # (a URL: the path after file:// like any other)
    assert failure_reason("error: file:///C:/Users/Ann Lee/x.png failed") == "error: x.png failed"
    assert failure_reason("error: C:\\Users\\Ann Lee\\x") == "error: x"  # (a user name with a space)
    assert failure_reason("error: open '/home/ann' failed") == "error: open '~' failed"
    assert failure_reason("error: /home/O'Brien/x.png") == "error: x.png"
    assert failure_reason("error: no /tmp/x/ here") == "error: no x here"  # (any 2-segment path: its last segment)
    assert failure_reason("error: src/app/x.cpp:4 differs 4/255, 58.5%/x") == "error: src/app/x.cpp:4 differs 4/255, 58.5%/x"  # (relative: kept)
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as f:
        f.write("# name | owner | until | task | why\nui_x | qa-lean | 2026-11-18 | fix/x | seed 1064 # leak\n"
                "ui_y | qa | 2026-11-18 |  | no task\nbad line\n")
    assert load_quarantine(f.name) == {"ui_x": ("qa-lean", "2026-11-18", "fix/x", "")}, load_quarantine(f.name)
    os.unlink(f.name)
    # Over budget under load only: rerun alone, warned, a row written; still over alone fails; 3 over alone = the rest fail unmeasured.
    alone = {"unit_a": ("pass", 3.0), "unit_b": ("pass", 25.0), "ui_c": ("fail", 1.0)}
    ran = []

    def fake_alone(n):
        ran.append(n)
        return alone[n]
    left, warned = remeasure([(20.9, "unit_a"), (30.0, "unit_b"), (22.0, "ui_c")], fake_alone, {}, 1.0, 20.0)
    assert left == [(30.0, "unit_b"), (22.0, "ui_c")] and warned == [("unit_a", 20.9, 3.0)] and ran == ["unit_b", "ui_c", "unit_a"], (left, warned, ran)
    left, warned = remeasure([(21, "unit_a")], fake_alone, {"unit_a": 3.0}, 1.0, 20.0)  # known slow: limit 1.5 x 3 s = 4.5 s
    assert left == [] and warned == [("unit_a", 21, 3.0)]
    left, warned = remeasure([(21, "unit_a")], fake_alone, {"unit_a": 1.0}, 1.0, 20.0)  # alone 3.0 s: over 1.5 x 1 s
    assert left == [(21, "unit_a")] and not warned
    ran.clear()
    many = [(21.0 + i, f"u{i}") for i in range(30)]
    alone.update({n: ("pass", 9.0) for _, n in many})
    left, warned = remeasure(many, fake_alone, {}, 1.0, 20.0)
    assert left == [] and len(warned) == 30, "30 over under load only: a busy machine, green"
    alone["u4"] = ("pass", 20.5)
    assert remeasure(many, fake_alone, {}, 1.0, 20.0)[0] == [(25.0, "u4")], "one real one among 30 is still red"
    ran.clear()
    alone.update({n: ("pass", 25.0) for _, n in many})
    assert remeasure(many, fake_alone, {}, 1.0, 20.0) == (many, []) and ran == ["u29", "u28", "u27"], "a slowdown: 3 reruns, all red"
    ran.clear()
    alone.update({n: ("timeout", 0.0) for _, n in many})
    assert remeasure(many, fake_alone, {}, 1.0, 20.0) == (many, []) and len(ran) == 30, "out of time is not a slowdown, and stays"
    with tempfile.TemporaryDirectory() as wd:
        tsv = os.path.join(wd, "budget-warnings.tsv")
        note_budget_warnings([("unit_a", 20.9, 3.04)], tsv, today="2026-12-12")  # (a fake clock: the date is given)
        note_budget_warnings([("ui_x", 41.0, 9.5)], tsv, today="2026-12-13")
        note_budget_warnings([("unit_a", 20.9, 3.0)], os.path.join(wd, "nodir", "w.tsv"), today="2026-12-12")  # no folder: no file
        assert open(tsv).read() == "2026-12-12\tunit_a\t20.9\t3.0\n2026-12-13\tui_x\t41.0\t9.5\n"
        assert not os.path.exists(os.path.join(wd, "nodir"))
        if os.name != "nt":  # (the fake shard program is a #!/bin/sh script: Windows cannot run it; Linux and macOS cover this)
            fake = os.path.join(wd, "fake_tests")  # a program that reports like sculptforge_tests
            open(fake, "w").write("#!/bin/sh\necho \"[ RUN] $1\"\necho \"[ OK ] $1 (2500 ms)\"\n")
            os.chmod(fake, 0o755)
            assert case_alone({"command": [fake, "--shard", "0/8"], "env": [], "cwd": wd}, "mesh_x") == ("pass", 2.5)
            open(fake, "w").write("#!/bin/sh\necho \"[FAIL] $1 (9 ms)\"\n")
            assert case_alone({"command": [fake], "env": [], "cwd": wd}, "mesh_x") == ("fail", 0.009) and case_alone(None, "x")[0] == "fail"
            junit = os.path.join(wd, "only.xml")
            shard = {"command": [fake], "env": [], "cwd": wd}
            open(fake, "w").write("#!/bin/sh\necho \"[ OK ] $1 (2500 ms)\"\n")
            ro = argparse.Namespace(slow_list="none.txt", budget=20.0, junit=junit)
            tests = [{"name": "sculptforge_tests_0of8", "command": [fake], "env": [], "cwd": wd}]
            assert run_only(["case:mesh_x"], wd, [], tests, ro, wd) == 0 and 'name="sculptforge_tests: mesh_x"' in open(junit).read()
            open(fake, "w").write("#!/bin/sh\necho \"[ OK ] $1 (25000 ms)\"\n")
            assert run_only(["case:mesh_x"], wd, [], tests, ro, wd) == 1 and "<failure" in open(junit).read(), "over budget alone: red"
    if ET is None:
        print("run.py self-test: no XML parser in this Python (pyexpat): skipped")
        return 0
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, "src")
        os.makedirs(os.path.join(src, "assets"))
        subprocess.run(["git", "init", "-q", src], check=True)
        open(os.path.join(src, "assets", "a.txt"), "w").write("1")
        script = os.path.join(src, "s.sfui")
        open(script, "w").write("x")
        app = os.path.join(d, "sculptforge")
        open(app, "w").write("bin")
        shots = os.path.join(d, "ui-shots", "s")
        os.makedirs(shots)
        t = {"name": "ui_s", "command": [app, "--ui-test", script, "--ui-out", shots], "labels": ["ui"], "env": [], "cwd": d}
        f1 = fingerprint(t, src, d, {})
        open(os.path.join(shots, "shot.png"), "w").write("new")
        forget()
        assert f1 == fingerprint(t, src, d, {}), "screenshots the test wrote are not inputs"
        open(script, "w").write("y")
        forget()
        f2 = fingerprint(t, src, d, {})
        assert f2 != f1, "the script is an input"
        open(os.path.join(src, "assets", "a.txt"), "w").write("2")
        forget()
        f3 = fingerprint(t, src, d, {})
        assert f3 != f2, "the app's assets are inputs"
        assert fingerprint(t, src, d, {"SF_X": "1"}) != f3, "the environment is an input"
        assert fingerprint({**t, "cwd": os.path.join(d, "ui-work", "s")}, src, d, {}) != f3, "the working folder is an input"
        py = {"name": "unknown_script", "command": [sys.executable, os.path.join(src, "t.py")], "labels": [], "env": [], "cwd": d}
        open(os.path.join(src, "t.py"), "w").write("")
        g1 = fingerprint(py, src, d, {})
        open(os.path.join(src, "other.md"), "w").write("new")  # an unlisted script test may read any file
        forget()
        assert fingerprint(py, src, d, {}) != g1, "unlisted script tests hash the whole tree"
        # A test whose command names the source root (public_email) must neither descend into build/ nor block on a FIFO
        # there (11-09: sorted(os.walk()) pruned too late; a leftover test-tmp pipe hung run.py in open() for a day).
        if hasattr(os, "mkfifo"):
            os.makedirs(os.path.join(src, "build", "test-tmp"))
            os.mkfifo(os.path.join(src, "build", "test-tmp", "pipe.sfdetail"))
            os.mkfifo(os.path.join(src, "assets", "odd.pipe"))
            forget()
            rootcmd = {"name": "walks_root", "command": [sys.executable, os.path.join(src, "t.py"), src], "labels": [], "env": [],
                       "cwd": os.path.join(src, "build")}
            fingerprint(rootcmd, src, os.path.join(src, "build"), {})  # (would hang here)
            os.unlink(os.path.join(src, "assets", "odd.pipe"))
        junit = os.path.join(d, "j.xml")
        open(junit, "w").write('<testsuite><testcase name="a" time="1.5" status="run"/>'
                               '<testcase name="b" time="2" status="fail"><failure message="x"/></testcase></testsuite>')
        assert results(junit) == {"a": ("pass", 1.5), "b": ("fail", 2.0)}
        open(junit, "w").write('<testsuite><testcase name="a" time="1" status="run"/><testcase name="c" time="1" status="notrun"><skipped/>'
                               '<system-out>start\nFAIL x.sfui:6: needs 6 GB\nend\n</system-out></testcase>'
                               '<testcase name="e" time="0" status="notrun"><skipped/></testcase></testsuite>')
        assert skipped_lines(results(junit), outputs(junit)) == [
            "== 2 of them skipped, not passed:", "SKIPPED: c: x.sfui:6: needs 6 GB", "SKIPPED: e: no reason given"]
        assert skipped_lines({"a": ("pass", 1.5)}, {}) == []
        # Nightly tests stay out unless the args pick labels: any -L (bench tests labelled nightly too, pose-all).
        assert without_nightly(["-j3"]) == ["-j3", "-LE", "^nightly$"]
        assert without_nightly(["-LE", "ui", "-R", "x"]) == ["-LE", "(ui)|^nightly$", "-R", "x"]
        assert without_nightly(["-L", "bench", "-j2"]) == ["-L", "bench", "-j2"]
        assert without_nightly(["--label-regex", "nightly"]) == ["--label-regex", "nightly"]
        assert without_nightly(["--label-regex=bench", "-LE", "ui"]) == ["--label-regex=bench", "-LE", "ui"]
        open(junit, "w").write('<testsuite><testcase name="sculptforge_tests_0of2" time="9" status="run">'
                               '<system-out>[ RUN] x\n[ OK ] mesh_io (1200 ms)\n[FAIL] y (3 ms)\n</system-out></testcase></testsuite>')
        assert inner_times(junit) == {"mesh_io": 1.2}
        assert shown_values("INFO: remember shown_help_search_ms = 312\r\nremember shown_moved = -1.5e-05\nremember other = 3\nshown_x = 4\n") == [
            "help_search_ms = 312", "moved = -1.5e-05"]
        open(junit, "w").write('<testsuite><testcase name="sculptforge_tests_1of2" time="600" status="fail">'
                               '<failure message="Timeout"/><system-out>[ RUN] a\n[ OK ] a (1 ms)\n[ RUN] spin\n'
                               '</system-out></testcase><testcase name="ui_x" status="fail"><failure message="Failed"/>'
                               '</testcase><testcase name="ui_y" status="fail"><failure message="Timeout"/></testcase></testsuite>')
        assert timeouts(junit) == {"sculptforge_tests_1of2": "spin", "ui_y": ""}
        open(os.path.join(d, "slow.txt"), "w").write("# x\nui_bake 40 smaller mesh\nsculptforge_tests: lion 50.5 nightly\n")
        assert load_slow_list(os.path.join(d, "slow.txt")) == {"ui_bake": 40.0, "sculptforge_tests: lion": 50.5}
    self_test_second_tries()
    self_test_cases()
    self_test_crashes()
    self_test_rerun_limit()
    assert parallel_jobs(["-j10"]) == 10 and parallel_jobs(["-C", "Release", "-j", "4"]) == 4 and parallel_jobs([]) == 1
    assert rerun_args(["-C", "Release", "-j", "4", "-L", "ui"]) == ["-C", "Release", "-j", "4"]
    assert rerun_args(["-j10", "-CRelease", "-R", "x"]) == ["-j10", "-CRelease"] and rerun_args(["-j"]) == ["-j"]
    assert alone_args("ci_x", ["-C", "Release", "-j4", "-L", "ui"]) == ["-R", "^ci_x$", "-C", "Release", "-j4"]
    assert alone_args("a.b", []) == ["-R", "^a\\.b$"]
    assert names_args(["ui_a_1440", "t.b"], ["-j", "4", "-L", "ui"]) == ["-R", "^(ui_a_1440|t\\.b)$", "-j", "4"]
    print("run.py self-test passed")
    return 0


def self_test_two_steps():
    """--remeasure-later then --remeasure on a real ctest folder: the verdict survives, over budget is red, a forced
    slow remeasure says "not measured" (red) and ends its test's processes, and a missing list is red."""
    import contextlib
    import io
    with tempfile.TemporaryDirectory() as d:
        alive = os.path.join(d, "alive").replace("\\", "/")
        # (4 s against a budget of 3: on a loaded Windows runner red_b's bare Python start took 0.73 s, over the 0.5 it had)
        body = f"import time; time.sleep(4); open('{alive}', 'a').write('x')"
        py = sys.executable.replace("\\", "/")
        open(os.path.join(d, "CTestTestfile.cmake"), "w").write(f'add_test(slow_a "{py}" "-c" [==[{body}]==])\n'
                                                                f'add_test(red_b "{py}" "-c" "raise SystemExit(1)")\n')
        pending = os.path.join(d, "out", "remeasure.json")

        def run(*argv):
            said = io.StringIO()
            with contextlib.redirect_stdout(said):
                rc = run_tests(list(argv))
            return rc, said.getvalue()
        saved = {k: os.environ.pop(k, None) for k in ("GITHUB_STEP_SUMMARY", "CI", "SF_BUDGET_WARNINGS")}
        os.environ["SF_BUDGET_WARNINGS"] = os.path.join(d, "nodir", "w.tsv")
        try:
            rc, said = run("--build", d, "--budget", "3", "--slow-list", "none", "--remeasure-later", pending)
            assert rc == 1 and "tests: 2 run, 1 failed (red_b)" in said and "1 over budget under load" in said, (rc, said)
            left = json.load(open(pending))
            assert [n for _, n, _ in left["slow"]] == ["slow_a"] and left["results"]["slow_a"][0] == "pass", left
            rc, said = run("--remeasure", pending)
            assert rc == 1 and "remeasure: 1 over budget (slow_a)" in said, (rc, said)
            os.unlink(alive)
            rc, said = run("--remeasure", pending, "--time-limit", "0.8")
            assert rc == 1 and "remeasure ran out of time: not measured (slow_a)" in said and "over budget:" not in said, (rc, said)
            time.sleep(4)
            assert not os.path.exists(alive), "the timed-out test's process was left running"
            rc, said = run("--remeasure", pending, os.path.join(d, "absent.json"), "--time-limit", "60")
            assert rc == 1 and "no usable list from the test step (absent.json): not measured" in said and "1 over budget" in said, (rc, said)
            left["slow"] = []
            json.dump(left, open(pending, "w"))
            rc, said = run("--remeasure", pending)
            assert rc == 0 and "remeasure: 0 over budget" in said, (rc, said)
            # Label timing: a red one is red at once (no rerun that could pass), a pass is never cached and shows its numbers.
            timed = os.path.join(d, "timed")
            os.makedirs(timed)
            again = os.path.join(d, "again").replace("\\", "/")
            once = f"import os, sys; print('on 80.0 ms'); n = os.path.exists('{again}'); open('{again}', 'w'); sys.exit(0 if n else 1)"
            open(os.path.join(timed, "CTestTestfile.cmake"), "w").write(f'add_test(gate "{py}" "-c" [==[{once}]==])\n'
                                                                        'set_tests_properties(gate PROPERTIES LABELS "nightly;timing")\n')
            args = ("--build", timed, "--cache", os.path.join(d, "cache"), "--", "-L", "^timing$")
            rc, said = run(*args)
            assert rc == 1 and "FAILED: gate" in said and "rerunning" not in said and "flaky:" not in said, (rc, said)
            for _ in range(2):
                rc, said = run(*args)
                assert rc == 0 and "on 80.0 ms" in said and "== 1 run, 0 cached" in said, (rc, said)
        finally:
            os.environ.pop("SF_BUDGET_WARNINGS", None)
            os.environ.update({k: v for k, v in saved.items() if v is not None})


def self_test_second_tries():
    """--second-tries on a real ctest folder: passed on the rerun, stayed red, a unit test shard by its red case; an empty list is written too."""
    import contextlib
    import io
    with tempfile.TemporaryDirectory() as d:
        py, seen, out = sys.executable.replace("\\", "/"), os.path.join(d, "seen").replace("\\", "/"), os.path.join(d, "second-tries.json")

        def entry(name, body):
            return f'add_test({name} "{py}" "-c" [==[{body}]==])\n'

        once = f"import os, sys; f = '{seen}%s'; n = os.path.exists(f); open(f, 'w'); print('%s'); sys.exit(0 if n else 1)"
        good, red = entry("good", "pass"), entry("red", "print('FAIL r.sfui:1: no'); raise SystemExit(1)")
        shaky = entry("ui_shaky", once % ("1", "FAIL s.sfui:3: a is 1"))
        shard = entry("unit_3of16", once % ("2", "[ OK ] fine (1 ms)\\n[FAIL] odd_case (2 ms)"))
        saved = {k: os.environ.pop(k, None) for k in ("GITHUB_STEP_SUMMARY", "CI", "SF_JOB", "GITHUB_RUN_ATTEMPT")}
        os.environ.update(SF_JOB="Linux ARM64 (1/2)", GITHUB_RUN_ATTEMPT="2")
        try:
            def lists(*entries):
                with open(os.path.join(d, "CTestTestfile.cmake"), "w") as f:
                    f.write("".join(entries))
                with contextlib.redirect_stdout(io.StringIO()):
                    rc = run_tests(["--build", d, "--budget", "0", "--second-tries", out])
                got = json.load(open(out))
                assert (got["job"], got["attempt"]) == ("Linux ARM64 (1/2)", 2), got
                return rc, {t["test"]: t["why"] for t in got["second"]}, {t["test"]: t["why"] for t in got["failed"]}
            rc, second, failed = lists(good, shaky, shard, red)
            assert rc == 1 and set(second) == {"ui_shaky", "case:odd_case"} and second["ui_shaky"] == "s.sfui:3: a is 1", (rc, second)
            assert failed == {"red": "r.sfui:1: no"}, failed
            assert lists(good) == (0, {}, {}), "an empty list is a list, and no older one stands in for it"
        finally:
            for k in ("SF_JOB", "GITHUB_RUN_ATTEMPT"):
                os.environ.pop(k, None)
            os.environ.update({k: v for k, v in saved.items() if v is not None})


def self_test_cases():
    """A red nightly entry repeats only its failed case; one that fails again stays red; a crash, or a result line that
    can't be read, repeats the whole entry."""
    import contextlib
    import io
    with tempfile.TemporaryDirectory() as d:
        prog, log = (os.path.join(d, f).replace("\\", "/") for f in ("prog.py", "log"))
        # Stands in for sculptforge_tests: cases a and b, b fails in the first BAD runs; notes what each run was asked for.
        with open(prog, "w") as f:
            f.write(f"""import os, sys
want = sys.argv[2:]
with open({log!r}, "a") as f:
    f.write(" ".join(want) + "\\n")
runs, red = len(open({log!r}).readlines()), 0
for c in ("case_a", "case_b"):
    if any(w in c for w in want):
        loose = os.environ.get("LOOSE") == "1"  # case_a is red once, and case_b's result follows output without a line end
        bad = runs <= int(os.environ["BAD"]) if c == "case_b" else loose and runs == 1
        if bad and os.environ.get("CRASH"):
            os._exit(9)
        red += bad
        print(("50 %..." if loose and c == "case_b" else "") + ("[FAIL] " if bad else "[ OK ] ") + c + " (5 ms)")
print(f"\\n2 tests, 2 checks, {{red}} failures")
sys.exit(1 if red else 0)
""")
        py = sys.executable.replace("\\", "/")
        with open(os.path.join(d, "CTestTestfile.cmake"), "w") as f:
            f.write(f'add_test(sculptforge_tests_nightly_x "{py}" "{prog}" "--nightly" "case")\n'
                    'set_tests_properties(sculptforge_tests_nightly_x PROPERTIES LABELS "nightly_area")\n')
        saved = {k: os.environ.pop(k, None) for k in ("GITHUB_STEP_SUMMARY", "CI", "BAD", "CRASH", "LOOSE")}
        try:
            for bad, crash, loose, code, asked in (("1", "", "", 0, ["case", "case_b"]), ("9", "", "", 1, ["case", "case_b"]),
                                                   ("1", "1", "", 0, ["case", "case"]),
                                                   ("9", "", "1", 1, ["case", "case"])):  # two red, one of them hard to read: it stays red
                os.environ.update(BAD=bad, CRASH=crash, LOOSE=loose)
                if os.path.exists(log):
                    os.unlink(log)
                said = io.StringIO()
                with contextlib.redirect_stdout(said):
                    rc = run_tests(["--build", d, "--budget", "0"])
                with open(log) as f:
                    got = f.read().splitlines()
                assert (rc, got) == (code, asked), (bad, crash, rc, got, said.getvalue())
                assert ("flaky: sculptforge_tests_nightly_x" in said.getvalue()) == (code == 0), said.getvalue()
        finally:
            for k in ("BAD", "CRASH", "LOOSE"):
                os.environ.pop(k, None)
            os.environ.update({k: v for k, v in saved.items() if v is not None})


def self_test_crashes():
    """A test that crashes on its first try only is red, with both tries' logs; so is a UI test that broke off without a word. A red
    test with a FAIL line, or with the graphics device gone, still counts as passed on its retry; a time limit is no crash."""
    import contextlib
    import io
    with tempfile.TemporaryDirectory() as d:
        prog, py = (p.replace("\\", "/") for p in (os.path.join(d, "prog.py"), sys.executable))
        with open(prog, "w") as f:  # prog.py NAME HOW: ends as HOW says in its first run, passes in every later one
            f.write(f"""import os, sys, time
name, how = sys.argv[1:3]
mark = os.path.join({d!r}, name + ".ran")
if os.path.exists(mark):
    sys.exit(print("fine now"))
open(mark, "w").close()
print("first try of " + name, flush=True)
def die(n):
    if n == 11 and sys.platform == "linux":  # (no core dump for a crash made on purpose)
        import ctypes
        ctypes.CDLL(None).prctl(4, 0, 0, 0, 0)
    os.kill(os.getpid(), n)
if how.isdigit(): die(int(how))
if how == "gpu": print("GL context lost", flush=True); sys.exit(1)
if how == "hang": time.sleep(20)
print({{"warm": "warm_ui: crashed: the warm server ended by signal 11 (SIGSEGV), in x", "fail": "FAIL x.sfui:3: no text", "ended": "sculptforge: exit 1, test folder kept",
       "shell": "run.sh: line 3:  4711 Segmentation fault      (core dumped) ./app", "asan": "==7==ERROR: AddressSanitizer: heap-use-after-free on address 0x1",
       "ubsan": "a.cpp:3:5: runtime error: signed integer overflow"}}.get(how, "about to"))
sys.exit(139 if how in ("warm", "shell") else 1)
""")
        red = {"wrapped": "warm", "in_a_shell": "shell", "asan": "asan", "ubsan": "ubsan", "ui_broke_off": "quiet"}
        if os.name != "nt":
            red.update({"segv": "11", "killed": "9", "aborted": "6", "in_quarantine": "11", "labelled": "11"})
        green = {"unit_red_once": "quiet", "ui_fail_once": "fail", "ui_ended_once": "ended", "ui_gpu_once": "gpu"}
        with open(os.path.join(d, "CTestTestfile.cmake"), "w") as f:
            for n, how in [*red.items(), *green.items(), ("ui_hang", "hang")]:
                f.write(f'add_test({n} "{py}" "{prog}" "{n}" "{how}"' + (' "--ui-test" "x.sfui"' if n.startswith("ui_") else "") + ")\n")
            f.write("set_tests_properties(ui_hang PROPERTIES TIMEOUT 2)\n")
            if "labelled" in red:
                f.write("set_tests_properties(labelled PROPERTIES LABELS flaky)\n")
        q = os.path.join(d, "quarantine.txt")
        with open(q, "w") as f:
            f.write("in_quarantine | qa | 2999-01-01 | task | crashes now and then\n")
        said, result = io.StringIO(), os.path.join(d, "red.tsv")
        saved = {k: os.environ.pop(k, None) for k in ("GITHUB_STEP_SUMMARY", "CI")}
        try:
            with contextlib.redirect_stdout(said):
                rc = run_tests(["--build", d, "--budget", "0", "--quarantine", q, "--result", result, "--", "-j", "4"])
        finally:
            os.environ.update({k: v for k, v in saved.items() if v is not None})
        said = said.getvalue()
        got = dict(re.findall(r"^CRASHED: (\S+) \((.+)\): crashed, passed on retry: RED$", said, re.M))
        assert rc == 1 and got.keys() == red.keys(), (rc, sorted(got.items()), said)
        assert got["ui_broke_off"] == "broke off without a FAIL line" and "SIGSEGV" in got["wrapped"] and "heap-use-after-free" in got["asan"], got
        failed = re.findall(r"^FAILED: (\S+)$", said, re.M)
        assert sorted(failed) == sorted(red) and "FAILED: ui_hang (timed out)" in said, said
        assert sorted(open(result).read().split()) == sorted(["failed"] * (len(red) + 1) + [*red, "ui_hang"]), open(result).read()
        assert set(re.findall(r"^flaky: (\S+) passed after retry", said, re.M)) == set(green) - {"ui_gpu_once"}, said
        assert "gpu: ui_gpu_once failed with the graphics device gone, then passed" in said, said
        if "segv" in red:
            assert "in_quarantine crashed: its quarantine doesn't excuse that" in said and "labelled crashed: the label flaky" in said, said
        for n in red:
            tries = [open(os.path.join(d, "crashes", n, f"try-{i}.txt")).read() for i in (1, 2)]
            assert f"first try of {n}" in tries[0] and "fine now" in tries[1], (n, tries)
        assert sorted(os.listdir(os.path.join(d, "crashes"))) == sorted(red)


def self_test_rerun_limit():
    """A rerun that hangs ends at its limit with all it started, and the first failure stands."""
    import contextlib
    import io
    global RERUN_FLOOR, RERUN_GRACE
    entry = {"shard": {"timeout": None}, "short": {"timeout": 180.0}, "night": {"timeout": 3600.0}}
    first = {"shard": ("fail", 74.0), "short": ("fail", 2.0), "night": ("fail", 3000.0)}
    limits = [rerun_limit(n, entry, first, 4) for n in (["shard"], ["short"], ["night"], ["shard", "short"], ["shard"] * 40)]
    assert limits == [960, 240, 3660, 960, 1860], limits
    floor, grace = RERUN_FLOOR, RERUN_GRACE
    saved = {k: os.environ.pop(k, None) for k in ("GITHUB_STEP_SUMMARY", "CI")}
    with tempfile.TemporaryDirectory() as d:
        ran, alive, py = (p.replace("\\", "/") for p in (os.path.join(d, "ran"), os.path.join(d, "alive"), sys.executable))
        body = f"import os, time; again = os.path.exists('{ran}'); open('{ran}', 'w'); again or os._exit(9); time.sleep(8); open('{alive}', 'w')"
        with open(os.path.join(d, "CTestTestfile.cmake"), "w") as f:
            f.write(f'add_test(dead_driver "{py}" "-c" [==[{body}]==])\n')
        said, t0 = io.StringIO(), time.monotonic()
        try:
            RERUN_FLOOR, RERUN_GRACE = 2, 0
            with contextlib.redirect_stdout(said):
                rc = run_tests(["--build", d, "--budget", "0"])
        finally:
            RERUN_FLOOR, RERUN_GRACE = floor, grace
            os.environ.update({k: v for k, v in saved.items() if v is not None})
        said = said.getvalue()
        assert rc == 1 and "timed out on the rerun after 2 s, the first failure stands: (dead_driver)" in said, (rc, said)
        assert "1 failed" in said and "flaky:" not in said, said
        time.sleep(max(0.0, 12 - (time.monotonic() - t0)))
        assert not os.path.exists(alive), "the timed-out rerun's process was left running"


def disk_tmp():
    """A temp folder on disk: /tmp is RAM (tmpfs) on some machines, and UI tests write hundreds of MB each."""
    for d in ("/var/tmp",):
        if os.path.isdir(d) and os.access(d, os.W_OK):
            return d
    return tempfile.gettempdir()


def main(argv=None):
    # Every test of this run writes its temp files (the app's sculptforge-ui-test-* folders: settings, logs, autosaves of
    # big meshes) under one private folder, removed when the run passes and kept, with its path printed, when it fails
    # (11-06: thousands of leftover folders in a RAM /tmp helped run the laptop out of memory).
    tmp = tempfile.mkdtemp(prefix="sf-tests-", dir=disk_tmp())
    saved = {k: os.environ.get(k) for k in ("TMPDIR", "TMP", "TEMP")}
    os.environ.update(TMPDIR=tmp, TMP=tmp, TEMP=tmp)
    rc = 1
    try:
        rc = run_tests(argv)
        return rc
    finally:
        for k, v in saved.items():
            if v is None: os.environ.pop(k, None)
            else: os.environ[k] = v
        if rc == 0:
            shutil.rmtree(tmp, ignore_errors=True)
        elif os.path.isdir(tmp) and os.listdir(tmp):
            print(f"run.py: the tests' temp files are kept for a look: {tmp}")
        else:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
