#!/usr/bin/env python3
"""The filter tier of T0 (docs/testing-flow.md "Filter runs"): a targeted `ctest -R` run on a GitHub runner.

  tools/ci/t0_filter.py pick [--build build] [--file .t0-filter]   prints the regex, then the exclude regex (maybe empty): two lines
  tools/ci/t0_filter.py sized K SHARDS_JSON [--build build]   SF_T0_SHOTS: the size runs of shard K, below; exit 1 + "FAILED: ..." lines
  tools/ci/t0_filter.py --self-test

~/Work/.sf/t0-ci.sh (SF_T0_FILTER='<-R regex>' [SF_T0_EXCLUDE='<-E regex>']) pushes the branch to t0/filter/<branch> with ONE extra commit
that adds `.t0-filter` (line 1 the regex, line 2 the exclude regex, line 3 "shots" with SF_T0_SHOTS=1: tools/ci/t0.sh then puts the
tests' pictures into the result). The file is never in the branch's own tree. tools/ci/t0.sh reads it
here, on a t0/filter/ ref only, and the regexes go on as program arguments, never through a shell. The tests it names must exist
(>= 1) and be few enough for a targeted run (<= MAX_TESTS; more is a job for the plain T0). A filter run is tier `filter`: never a READY
verdict (ready.sh, mergeq, t0_reuse.py ignore it).
"""
import os
import sys

MAX_TESTS = 400
MAX_LEN = 400
SHOT_SIZES = ("1440x900", "2880x1800")  # what a READY's pictures need
MAX_SIZED = 30  # size runs a test job makes, one after the other


def parse(text):
    """-> (regex, exclude) from the file's text; ValueError says what is wrong."""
    lines = text.split("\n")
    rx, ex = lines[0], (lines[1] if len(lines) > 1 else "")
    for what, v in (("regex", rx), ("exclude regex", ex)):
        if len(v) > MAX_LEN:
            raise ValueError(f"the {what} is {len(v)} characters (> {MAX_LEN})")
        if any(ord(c) < 32 or ord(c) == 127 for c in v):
            raise ValueError(f"the {what} has a control character")
    if len(lines) > 2 and lines[2] not in ("", "shots"):
        raise ValueError(f"line 3 is {lines[2][:20]!r}: only \"shots\" or nothing")
    if not rx.strip():
        raise ValueError("no regex (SF_T0_FILTER is empty)")
    return rx, ex


def decide(rx, ex, tests):
    """tests: the names ctest lists for them (None: ctest refused the regex). -> an error text, or None when the run may go on."""
    shown = f"-R {rx!r}" + (f" -E {ex!r}" if ex else "")
    if tests is None:
        return f"ctest refuses the regex ({shown}): check it with `ctest -N -R ...`"
    if not tests:
        return f"no test matches {shown} (ctest -N lists none): a typo, or a nightly/disabled test"
    if len(tests) > MAX_TESTS:
        return f"{shown} matches {len(tests)} tests (> {MAX_TESTS}): that is a plain T0 (no SF_T0_FILTER), not a targeted run"
    return None


def pick(build, path):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import shard
    try:
        rx, ex = parse(open(path, encoding="utf-8").read())
    except (OSError, ValueError, UnicodeDecodeError) as e:
        print(f"t0_filter: {e}", file=sys.stderr)
        return 1
    run = shard.load_run()
    tests = run.load_tests(os.path.abspath(build), run.without_nightly(["-R", rx, "-E", "^marks$" + (f"|({ex})" if ex else "")]))
    names = None if tests is None else [t["name"] for t in tests if not t["disabled"]]
    err = decide(rx, ex, names)
    if err:
        print(f"t0_filter: {err}", file=sys.stderr)
        return 1
    print(f"t0_filter: {len(names)} test(s) match", file=sys.stderr)
    print(rx)
    print(ex)
    return 0


def sized_runs(tests, mine):
    """tests: every test of the filter, mine: this job's names. A UI test registered without --size runs its script again at SHOT_SIZES
    (READY pictures without a CMake entry), except where the filter has that script with the same arguments at that size already.
    -> [(folder name, the test, command without --ui-out)]"""
    plain, have = [], set()
    for t in tests:
        c = t["command"]
        if "--ui-test" not in c:
            continue
        app = c[c.index("--app") + 1] if "--app" in c else c[0]  # (warm_ui.py client ... --app APP -- ARGS, or APP ARGS)
        a = c[c.index("--") + 1:] if "--" in c else c[1:]
        size = ""
        for flag in ("--size", "--ui-out"):
            if flag in a:
                i = a.index(flag)
                size = a[i + 1] if flag == "--size" else size
                a = a[:i] + a[i + 2:]
        if size:
            have.add((tuple(a), size))
        else:
            plain.append((t, app, a))
    return [(f"{t['name']}_{s.split('x')[0]}", t, [app, *a, "--size", s])
            for t, app, a in plain if t["name"] in mine for s in SHOT_SIZES if (tuple(a), s) not in have]


def sized(k, shards, build, path):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import json
    import shutil
    import subprocess
    import shard
    build = os.path.abspath(build)
    rx, ex = parse(open(path, encoding="utf-8").read())
    run = shard.load_run()
    tests = run.load_tests(build, run.without_nightly(["-R", rx, "-E", "^marks$" + (f"|({ex})" if ex else "")]))
    runs = sized_runs([t for t in tests or [] if not t["disabled"]], set(json.load(open(shards))["shards"][int(k)]))
    if tests is None or len(runs) > MAX_SIZED:
        print("FAILED: " + ("size runs: ctest lists no tests" if tests is None else f"size runs: {len(runs)} in one job (> {MAX_SIZED}), name fewer tests"))
        return 1
    bad = 0
    for name, t, cmd in runs:
        cwd = t["cwd"]
        if os.path.realpath(cwd).startswith(os.path.join(os.path.realpath(build), "ui-work") + os.sep):  # (a folder of its own, as CMake gives each test)
            cwd = os.path.join(build, "ui-work", name)
            shutil.rmtree(cwd, ignore_errors=True)
            os.makedirs(cwd)
        env = {**os.environ, "SF_NETWORK_GUARD": "1", **dict(e.split("=", 1) for e in t["env"])}
        try:
            r = subprocess.run([*cmd, "--ui-out", os.path.join(build, "ui-shots", name)], cwd=cwd, env=env, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, text=True, errors="replace", timeout=300)
            rc, said = r.returncode, r.stdout
        except subprocess.TimeoutExpired:
            rc, said = "timeout 300 s", ""
        print(f"size run {name}: " + ("ok" if rc == 0 else f"exit {rc}"))
        if rc != 0:
            bad = 1
            print(f"FAILED: {name}\n" + "\n".join(said.splitlines()[-40:]))
    return bad


def self_test():
    assert parse("^a_.*\n") == ("^a_.*", "") and parse("a\nb\nshots\n") == ("a", "b")
    for bad in ("", "  \n", "a" * (MAX_LEN + 1), "a\x00b", "a\x1bb", "ok\n" + "b" * (MAX_LEN + 1), "a\nb\nshot"):
        try:
            parse(bad)
        except ValueError:
            continue
        raise AssertionError(f"accepted {bad[:20]!r}")
    assert parse("$(touch /x); `id` && \"q'")[0] == "$(touch /x); `id` && \"q'", "shell syntax is only data"
    assert decide("a", "", ["a"]) is None and decide("a", "", ["t"] * MAX_TESTS) is None
    assert "no test matches" in decide("zz", "", []) and "refuses" in decide("(", "", None)
    assert "plain T0" in decide(".", "", ["t"] * (MAX_TESTS + 1))
    def ui(name, *a, warm=True):
        c = ["py", "warm_ui.py", "client", "--dir", "d", "--app", "app", "--"] if warm else ["app"]
        return {"name": name, "command": [*c, "--ui-test", *a, "--ui-out", "o/" + name], "cwd": "b", "env": []}
    ts = [ui("a", "a.sfui"), ui("a_1440", "a.sfui", "--size", "1440x900"), ui("b", "b.sfui", "--lang", "de", warm=False),
          ui("pad", "p.sfui", "--size", "1180x820"), {"name": "unit", "command": ["t"], "cwd": "b", "env": []}]
    assert [(n, c) for n, _, c in sized_runs(ts, {"a", "b", "pad", "unit"})] == [
        ("a_2880", ["app", "--ui-test", "a.sfui", "--size", "2880x1800"]),
        ("b_1440", ["app", "--ui-test", "b.sfui", "--lang", "de", "--size", "1440x900"]),
        ("b_2880", ["app", "--ui-test", "b.sfui", "--lang", "de", "--size", "2880x1800"])]
    assert [n for n, *_ in sized_runs(ts, {"a_1440", "a"})] == ["a_2880"] and sized_runs(ts, {"pad"}) == []
    print("t0_filter.py self-test ok")
    return 0


if __name__ == "__main__":
    a = sys.argv[1:]
    if a == ["--self-test"]:
        sys.exit(self_test())
    if a[:1] == ["sized"] and len(a) >= 3:
        sys.exit(sized(a[1], a[2], a[a.index("--build") + 1] if "--build" in a else "build", ".t0-filter"))
    if a[:1] == ["pick"]:
        b, f = "build", ".t0-filter"
        if "--build" in a:
            b = a[a.index("--build") + 1]
        if "--file" in a:
            f = a[a.index("--file") + 1]
        sys.exit(pick(b, f))
    print(__doc__)
    sys.exit(2)
