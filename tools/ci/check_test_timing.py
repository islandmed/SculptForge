#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every wall-clock assert in a test the iPad simulator runs honours SF_IOS (retro 100: palette_knife_big_brush_stack, a stroke-time ratio).

    tools/ci/check_test_timing.py [--root DIR]
    tools/ci/check_test_timing.py --self-test

The simulator job builds every tests/test_*.cpp (CMakeLists.txt SCULPTFORGE_IOS_TESTS) on a loaded shared Mac, 4x to 20x slower than a
runner. A CHECK/expect that compares a time (ms, secs, seconds, elapsed, ...) with `<`/`>` must therefore go through
timeLimit(x) (tests/TestHarness.h: no limit under SF_IOS), sit inside `#ifndef SF_IOS`, only compare with zero, or say why it cannot flake with a
`timing-ok: reason` comment on the statement (a benchmark that only runs with SF_BENCH_LIMITS, a bound on a count that is not a clock).
Reports file:line for each statement that does none of these. Exit 0 ok, 1 refused, 2 usage error.
"""
import os
import re
import sys

ASSERT = re.compile(r"\b(CHECK|expect)\w*\s*\(")
TIME_NAME = r"(?:\w*[a-z0-9_](?:Ms|Secs|Sec|Seconds)|ms|msec|msecs|secs|sec|seconds|elapsed|\w+_ms|\w+_secs|\w+_seconds)"
# a time-named value (optionally a member, a call, an index or .back()/.front()) on either side of an ordering comparison
VALUE = TIME_NAME + r"(?:\(\))?(?:\[[^\]]*\])?(?:\.(?:back|front)\(\))?"
CMP = re.compile(r"(?<![\w.>])(?:\w+\.)*" + VALUE + r"\s*(?:<=?|>=?)(?![<>=])|(?<![<>-])(?:<=?|>=?)\s*(?:\w+\.)*" + VALUE + r"(?![\w(])")
OK_WORDS = ("timeLimit(", "timing-ok", "SF_BENCH_LIMITS")


def statements(lines):
    """Yield (first line number, text, inside #ifndef SF_IOS) for each CHECK/expect statement."""
    depth_ios = []  # one entry per open #if: True when it is an `#ifndef SF_IOS` / `#if !defined(SF_IOS)` block
    i = 0
    while i < len(lines):
        raw = lines[i]
        st = raw.strip()
        if st.startswith("#if"):
            depth_ios.append(bool(re.match(r"#\s*ifndef\s+SF_IOS\b|#\s*if\s+!\s*defined\s*\(?\s*SF_IOS", st)))
        elif st.startswith("#else") and depth_ios:
            depth_ios[-1] = False
        elif st.startswith("#endif") and depth_ios:
            depth_ios.pop()
        m = ASSERT.search(raw)
        if m and not st.startswith("//"):
            text, j, bal = raw[m.start():], i, 0
            prefix = raw[:m.start()]
            while True:
                bal = text.count("(") - text.count(")")
                if bal <= 0 or j + 1 >= len(lines) or j - i >= 6:
                    break
                j += 1
                text += "\n" + lines[j]
            yield i + 1, prefix + text, any(depth_ios)
            i = j
        i += 1


def scan(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().split("\n")
    bad = []
    for n, text, skipped in statements(lines):
        if skipped or any(w in text for w in OK_WORDS):
            continue
        code = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)  # not the message
        code = re.sub(r"//[^\n]*", "", code)
        code = re.sub(r"(?:>=?|<)\s*0(?:\.0*)?f?(?![\w.])", "", code)  # `> 0`: a clock that ran, slower never fails it
        if CMP.search(code):
            bad.append((n, " ".join(text.split())[:140]))
    return bad


def scan_root(root):
    out = []
    tdir = os.path.join(root, "tests")
    for name in sorted(os.listdir(tdir)):
        if name.startswith("test_") and name.endswith(".cpp"):
            for n, t in scan(os.path.join(tdir, name)):
                out.append(f"tests/{name}:{n}: {t}")
    return out


def self_test():
    import tempfile
    cases = [
        ('CHECK(ms < 10.0);', True),
        ('CHECK(ms < timeLimit(10.0));', False),
        ('expect(r.ms.back() < 3.0 * r.ms.front() + 50.0, "x");', True),
        ('expect(secs < timeLimit(20.0), "took %.1f s", secs);', False),
        ('CHECK(r.st.seconds < 30.0); // timing-ok: bench only', False),
        ('CHECK(count < 10);', False),
        ('CHECK(runs[i].first < runs[i].second);', False),
        ('expect(a,\n       elapsed > 5.0, "m");', True),
        ('CHECK(msg.size() < 5);', False),
        ('CHECK(100 > frameMs);', True),
        ('#ifndef SF_IOS\nCHECK(ms < 10.0);\n#endif', False),
        ('#ifndef SF_IOS\n#else\nCHECK(ms < 10.0);\n#endif', True),
        ('#ifdef _WIN32\nCHECK(ms < 10.0);\n#endif', True),
        ('CHECK(ms > 0 && secs > 0.0);', False),
        ('CHECK(ms < 10.0 /* x */);\n// CHECK(ms < 1.0)', True),
    ]
    with tempfile.TemporaryDirectory() as d:
        bad = 0
        for k, (src, want) in enumerate(cases):
            p = os.path.join(d, f"t{k}.cpp")
            with open(p, "w") as f:
                f.write(src + "\n")
            got = bool(scan(p))
            if got != want:
                print(f"self-test case {k} {src!r}: flagged={got}, want {want}")
                bad += 1
    print("self-test:", "FAILED" if bad else f"ok ({len(cases)} cases)")
    return 1 if bad else 0


def main(argv):
    if "--self-test" in argv:
        return self_test()
    root = os.getcwd()
    if "--root" in argv:
        k = argv.index("--root")
        if k + 1 >= len(argv):
            return 2
        root = argv[k + 1]
    if not os.path.isdir(os.path.join(root, "tests")):
        print("no tests/ in", root)
        return 2
    found = scan_root(root)
    for line in found:
        print(line)
    if found:
        print(f"{len(found)} wall-clock assert(s) without timeLimit(), #ifndef SF_IOS or a `timing-ok: why` comment "
              "(the iPad simulator runs this file on a loaded shared Mac).")
        return 1
    print("ok: every wall-clock assert in tests/test_*.cpp honours SF_IOS")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
