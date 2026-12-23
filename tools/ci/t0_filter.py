#!/usr/bin/env python3
"""The filter tier of T0 (docs/testing-flow.md "Filter runs"): a targeted `ctest -R` run on a GitHub runner.

  tools/ci/t0_filter.py pick [--build build] [--file .t0-filter]   prints the regex, then the exclude regex (maybe empty): two lines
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
    print("t0_filter.py self-test ok")
    return 0


if __name__ == "__main__":
    a = sys.argv[1:]
    if a == ["--self-test"]:
        sys.exit(self_test())
    if a[:1] == ["pick"]:
        b, f = "build", ".t0-filter"
        if "--build" in a:
            b = a[a.index("--build") + 1]
        if "--file" in a:
            f = a[a.index("--file") + 1]
        sys.exit(pick(b, f))
    print(__doc__)
    sys.exit(2)
