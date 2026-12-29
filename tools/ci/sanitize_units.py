#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every unit test under the sanitizers (.github/workflows/nightly.yml, job unit-sanitizers).

  tools/ci/sanitize_units.py BINARY --job K/N [--procs P] [--minutes M] [--out DIR]   exit 0 = no finding, 1 = findings, 2 = nothing ran
  tools/ci/sanitize_units.py --self-test

BINARY is sculptforge_tests built with -fsanitize=address,undefined and _GLIBCXX_ASSERTIONS. The suite is split into N * P shards; job K
runs P of them at once. A report ends its process, so the shard goes on in a new one after the test that ended it (`--after NAME`): one
finding never hides the tests behind it. Every finding names its test, the first line of the report and the stack:

  sanitizer    a report of AddressSanitizer or UBSan, or a failed assertion of the standard library
  crashed      the process ended by a signal, without a report
  stuck        no test began or ended for STUCK_S seconds: killed, and the shard goes on after it
  failed       the test ran to its end and failed a check (no memory fault: often one that expects a speed or a size)

A finding is printed and written as soon as its process ended. After M minutes the job ends by itself and says which tests it was in: red, as
those behind them did not run, but nothing found until then is lost (12-29: three of four jobs were cut by GitHub's limit and said nothing).
DIR gets each finding's whole output (KIND-TEST.txt) and findings.tsv (kind, test, first line). Leaks are not looked for: they are only
known when the whole process ends and name no test.
"""
import argparse
import concurrent.futures
import os
import re
import signal
import subprocess
import sys
import tempfile
import threading
import time

STUCK_S = 1200  # one test; the slowest take about a minute without the sanitizers (12-29: two of them needed more than 600 s with them)
KEEP = 400  # lines of output kept for a finding
STACK = 25  # stack lines printed for one
REPORT = re.compile(r"ERROR: AddressSanitizer|AddressSanitizer:DEADLYSIGNAL|: runtime error: |Assertion '.*' failed|Assertion `.*' failed")
FRAME = re.compile(r"^\s+#\d+ ")
RAN = re.compile(r"^\d+ tests, \d+ checks, \d+ failures$")


def one_process(cmd, env, stuck_s, end, times):
    """Runs it to its end, or to the moment `end`. -> (exit code, "stuck" | "late" | "", ended by itself?, tests begun, [(test, its lines, "OK" | "FAIL" | None)])"""
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, text=True, errors="replace", start_new_session=True)
    why = []

    def kill(reason):
        why.append(reason)
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass

    def armed():
        t = threading.Timer(stuck_s, kill, ("stuck",))
        t.daemon = True
        t.start()
        return t

    limit = threading.Timer(max(0.0, end - time.monotonic()), kill, ("late",))
    limit.daemon = True
    limit.start()
    timer, tests, name, lines, ended, since = armed(), [], None, [], False, time.monotonic()
    begun = 0
    for line in p.stdout:
        line = line.rstrip("\n")
        m = re.match(r"^\[(?: RUN| OK |FAIL)\] (\S+)", line)
        if m:
            timer.cancel()
            timer = armed()
        if m and line.startswith("[ RUN]"):
            name, lines, begun, since = m.group(1), [], begun + 1, time.monotonic()
        elif m and m.group(1) == name:
            tests.append((name, lines, "OK" if line.startswith("[ OK ]") else "FAIL"))
            times.append((time.monotonic() - since, name))
            name, lines = None, []
        elif name is None and RAN.match(line):
            ended = True
        else:
            lines.append(line)
            if len(lines) > 2 * KEEP:  # a report is at the end, or everything before it is noise
                del lines[:KEEP]
    p.wait()
    timer.cancel()
    limit.cancel()
    if name is not None:
        tests.append((name, lines, None))
    return p.returncode, why[0] if why else "", ended, begun, tests


def first_line(lines):
    return next((l.strip() for l in lines if REPORT.search(l)), next((l.strip() for l in reversed(lines) if l.strip()), ""))


def shard(binary, k, n, stuck_s, end, times, found):
    """found(kind, test, first line, lines) for each finding, as soon as its process ended. -> (tests begun, trouble or None)"""
    begun, after, seen = 0, None, set()
    with tempfile.TemporaryDirectory(prefix="sf-san-") as tmp:
        env = dict(os.environ, TMPDIR=tmp, TMP=tmp, TEMP=tmp)
        while True:
            cmd = [binary, "--shard", f"{k}/{n}"] + (["--after", after] if after else [])
            rc, why, ended, count, tests = one_process(cmd, env, stuck_s, end, times)
            begun += count
            for name, lines, how in tests:
                if how == "FAIL":
                    found("sanitizer" if any(REPORT.search(l) for l in lines) else "failed", name, first_line(lines), lines)
                elif how == "OK" and any(REPORT.search(l) for l in lines):  # (a check that only reports)
                    found("sanitizer", name, first_line(lines), lines)
            last = tests[-1] if tests else None
            if why == "late":
                at = f"in {last[0]}" if last and last[2] is None else f"after {last[0] if last else after}"
                cut = last[1] if last and last[2] is None else []
                if any(REPORT.search(l) for l in cut):  # (a report was already there: a finding like any other)
                    found("sanitizer", last[0], first_line(cut), cut)
                    cut = []
                said = "".join("\n    " + l[:220] for l in cut[-12:])
                return begun, f"shard {k}/{n} stopped at the job's time limit {at}: the tests behind it did not run{said}"
            if last is None or last[2] is not None:
                if ended and rc in (0, 1):
                    return begun, None
                return begun, f"shard {k}/{n} ended with {rc} outside a test" + (f" (after {last[0]})" if last else "")
            name, lines, _ = last
            if name in seen:  # --after did not get past it: never the same test for ever
                return begun, f"shard {k}/{n} came back to {name}"
            seen.add(name)
            kind = "stuck" if why else "sanitizer" if any(REPORT.search(l) for l in lines) else "crashed"
            what = f"no end within {stuck_s} s" if why else first_line(lines) if kind == "sanitizer" else f"exit code {rc}: {first_line(lines)}"
            found(kind, name, what, lines)
            after = name


def stack(lines):
    """The report's own first stack (what to read first); the whole output is in the file."""
    at = next((i for i, l in enumerate(lines) if REPORT.search(l)), None)
    if at is None:
        return lines[-8:]
    out = [lines[at]]
    for l in lines[at + 1:]:
        if FRAME.match(l):
            out.append(l)
        elif len(out) > 1 and FRAME.match(out[-1]):
            break
        elif l.strip() and len(out) < 4:
            out.append(l)
        if len(out) >= STACK:
            break
    return out


def aloud(text):
    print(text, flush=True)


def run(binary, k, n, procs, out, stuck_s=STUCK_S, say=aloud, limit_s=10**6):
    os.makedirs(out, exist_ok=True)
    lock, kinds, times, end = threading.Lock(), [], [], time.monotonic() + limit_s
    with open(os.path.join(out, "findings.tsv"), "w", encoding="utf-8") as tsv:
        def found(kind, name, what, lines):
            with lock:
                kinds.append(kind)
                tsv.write("\t".join((kind, name, what.replace("\t", " ")[:300])) + "\n")
                tsv.flush()
                with open(os.path.join(out, f"{kind}-{name}.txt"), "w", encoding="utf-8") as f:
                    f.write("\n".join(lines[-KEEP:]) + "\n")
                say(f"\n{kind.upper()}: {name}: {what[:300]}\n" + "\n".join("    " + l[:220] for l in stack(lines)))

        with concurrent.futures.ThreadPoolExecutor(procs) as pool:
            done = list(pool.map(lambda i: shard(binary, k * procs + i, n * procs, stuck_s, end, times, found), range(procs)))
        begun = sum(d[0] for d in done)
        trouble = [d[1] for d in done if d[1]]
        for t in trouble:
            tsv.write("trouble\t-\t" + t.split("\n")[0] + "\n")
            say(f"\nTROUBLE: {t}")
    if times:
        say("\nslowest: " + ", ".join(f"{name} {s:.0f} s" for s, name in sorted(times, reverse=True)[:12]))
    counts = ", ".join(f"{kinds.count(x)} {x}" for x in ("sanitizer", "crashed", "stuck", "failed"))
    say(f"\nunit sanitizers, job {k}/{n}: {begun} tests begun; {counts}" + (f"; {len(trouble)} shard(s) not run to the end" if trouble else ""))
    if begun == 0:
        return 2
    return 1 if kinds or trouble else 0


FAKE = r'''#!/usr/bin/env python3
import os, signal, sys, time
a = sys.argv[1:]
k, n = map(int, a[a.index("--shard") + 1].split("/"))
after = a[a.index("--after") + 1] if "--after" in a else None
T = os.environ["FAKE_TESTS"].split()
if after:
    T = T[T.index(after) + 1:] if after in T and os.environ.get("FAKE_DEAF") != "1" else T
ran = bad = 0
for i, t in enumerate(T):
    if int(t.split("_")[1]) % n != k: continue
    ran += 1
    print(f"[ RUN] {t}", flush=True)
    w = t.split("_")[2]
    if w == "asan":
        print("=" * 65 + "\n==7==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x1\nREAD of size 4 at 0x1 thread T0\n    #0 0x1 in looker /s/a.cpp:3\n    #1 0x2 in main /s/m.cpp:9\n\n0x1 is located 0 bytes after\n    #0 0x3 in malloc", flush=True); os._exit(1)
    if w == "ubsan": print("/s/b.cpp:4:2: runtime error: index 9 out of bounds\n    #0 0x1 in adder /s/b.cpp:4", flush=True); os._exit(1)
    if w == "assert": print("/usr/include/c++/13/bits/stl_vector.h:1125: Assertion '__n < this->size()' failed.", flush=True); os.kill(os.getpid(), signal.SIGABRT)
    if w == "segv": print("just talk", flush=True); os.kill(os.getpid(), signal.SIGSEGV)
    if w == "hang": print("dab 7 of 9", flush=True); time.sleep(60)
    if w == "slowreport": print("/s/c.cpp:5:1: runtime error: shift exponent 32 is too large\n    #0 0x1 in turner /s/c.cpp:5", flush=True); time.sleep(60)
    if w == "fail": bad += 1; print("  FAILED t.cpp:1: x"); print(f"[FAIL] {t} (1 ms)", flush=True); continue
    if w == "atexit": print(f"[ OK ] {t} (1 ms)", flush=True); os._exit(9)
    print(f"[ OK ] {t} (1 ms)", flush=True)
print(f"\n{ran} tests, 5 checks, {bad} failures")
sys.exit(1 if bad else 0)
'''


def self_test():
    with tempfile.TemporaryDirectory() as d:
        fake = os.path.join(d, "fake")
        with open(fake, "w", encoding="utf-8") as f:
            f.write(FAKE)
        os.chmod(fake, 0o755)

        def go(tests, k=0, n=1, procs=2, stuck_s=20, deaf="", limit_s=100):
            os.environ.update(FAKE_TESTS=tests, FAKE_DEAF=deaf)
            said, out = [], tempfile.mkdtemp(dir=d)
            rc = run(fake, k, n, procs, out, stuck_s, said.append, limit_s)
            rows = [l.rstrip("\n").split("\t") for l in open(os.path.join(out, "findings.tsv"), encoding="utf-8")]
            order = ["sanitizer", "crashed", "stuck", "failed", "trouble"]
            rows.sort(key=lambda r: (order.index(r[0]), int(r[1].split("_")[1]) if "_" in r[1] else 0))
            return rc, [r[:2] for r in rows], "\n".join(said), out

        rc, rows, said, _ = go("t_0_ok t_1_ok t_2_ok")
        assert (rc, rows) == (0, []) and "3 tests begun; 0 sanitizer" in said, (rc, rows, said)
        # each way to end, one after the other in ONE shard: every one is found, and the tests behind them still run
        rc, rows, said, out = go("t_0_asan t_2_ok t_4_ubsan t_6_assert t_8_segv t_10_fail t_12_ok t_1_ok")
        assert rc == 1 and "8 tests begun; 3 sanitizer, 1 crashed, 0 stuck, 1 failed" in said, (rc, said)
        assert rows == [["sanitizer", "t_0_asan"], ["sanitizer", "t_4_ubsan"], ["sanitizer", "t_6_assert"], ["crashed", "t_8_segv"], ["failed", "t_10_fail"]], rows
        assert "looker /s/a.cpp:3" in said and "in malloc" not in said, said  # the report's own stack, not the allocation's
        assert "in malloc" in open(os.path.join(out, "sanitizer-t_0_asan.txt"), encoding="utf-8").read()
        rc, rows, said, _ = go("t_0_hang t_2_ok", stuck_s=2)
        assert (rc, rows) == (1, [["stuck", "t_0_hang"]]) and "2 tests begun" in said, (rc, rows, said)
        # the job's own limit: what was found before it is there, the test it was in is named, and it is red
        rc, rows, said, out = go("t_0_asan t_2_fail t_4_hang t_6_ok t_1_ok", limit_s=3)
        assert rc == 1 and rows == [["sanitizer", "t_0_asan"], ["failed", "t_2_fail"], ["trouble", "-"]], (rc, rows, said)
        assert "stopped at the job's time limit in t_4_hang" in said and "\n    dab 7 of 9" in said and "t_6_ok" not in said and "slowest: " in said, said
        rc, rows, said, _ = go("t_0_slowreport t_2_ok", procs=1, limit_s=2)  # (cut while a report was already out: it is a finding)
        assert rc == 1 and rows == [["sanitizer", "t_0_slowreport"], ["trouble", "-"]] and "turner /s/c.cpp:5" in said, (rc, rows, said)
        rc, rows, said, _ = go("t_0_asan t_2_ok", deaf="1")  # a binary that doesn't get past it: said, never for ever
        assert rc == 1 and ["trouble", "-"] in rows and "came back to t_0_asan" in said, (rc, rows, said)
        rc, rows, said, _ = go("t_0_ok t_2_atexit")
        assert rc == 1 and rows == [["trouble", "-"]] and "ended with 9 outside a test (after t_2_atexit)" in said, (rc, rows, said)
        rc, _, said, _ = go("t_9_ok", k=0, n=1, procs=2)
        assert rc == 0 and "1 tests begun" in said, (rc, said)  # (an empty shard beside a full one)
        assert go("", procs=1)[0] == 2  # nothing ran at all is never green
        begun = [go("t_0_ok t_1_ok t_2_ok t_3_ok t_4_ok", k=k, n=2)[2] for k in (0, 1)]  # the jobs share the tests: 0 1 4 and 2 3
        assert "3 tests begun" in begun[0] and "2 tests begun" in begun[1], begun
    print("sanitize_units: self-test passed")


if __name__ == "__main__":
    if sys.argv[1:] == ["--self-test"]:
        sys.exit(self_test())
    ap = argparse.ArgumentParser()
    ap.add_argument("binary")
    ap.add_argument("--job", required=True)
    ap.add_argument("--procs", type=int, default=3)
    ap.add_argument("--minutes", type=float, default=10**4)
    ap.add_argument("--out", default="unit-sanitizers")
    a = ap.parse_args()
    jk, jn = map(int, a.job.split("/"))
    if not 0 <= jk < jn or a.procs < 1:
        ap.error("--job wants K/N with 0 <= K < N")
    sys.exit(run(a.binary, jk, jn, a.procs, a.out, limit_s=a.minutes * 60))
