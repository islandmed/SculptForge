#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every unit test under the sanitizers (.github/workflows/nightly.yml, job unit-sanitizers).

  tools/ci/sanitize_units.py BINARY --job K/N [--procs P] [--out DIR]   exit 0 = no finding, 1 = findings, 2 = nothing ran
  tools/ci/sanitize_units.py --self-test

BINARY is sculptforge_tests built with -fsanitize=address,undefined and _GLIBCXX_ASSERTIONS. The suite is split into N * P shards; job K
runs P of them at once. A report ends its process, so the shard goes on in a new one after the test that ended it (`--after NAME`): one
finding never hides the tests behind it. Every finding names its test, the first line of the report and the stack:

  sanitizer    a report of AddressSanitizer or UBSan, or a failed assertion of the standard library
  crashed      the process ended by a signal, without a report
  stuck        no test began or ended for STUCK_S seconds: killed, and the shard goes on after it
  failed       the test ran to its end and failed a check (no memory fault: often one that expects a speed or a size)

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

STUCK_S = 600  # one test; the slowest takes about a minute without the sanitizers
KEEP = 400  # lines of output kept for a finding
STACK = 25  # stack lines printed for one
REPORT = re.compile(r"ERROR: AddressSanitizer|AddressSanitizer:DEADLYSIGNAL|: runtime error: |Assertion '.*' failed|Assertion `.*' failed")
FRAME = re.compile(r"^\s+#\d+ ")
RAN = re.compile(r"^\d+ tests, \d+ checks, \d+ failures$")


def one_process(cmd, env, stuck_s):
    """Runs it to its end. -> (exit code, stuck?, ended by itself?, tests begun, [(test, its lines, "OK" | "FAIL" | None)])"""
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, text=True, errors="replace", start_new_session=True)
    stuck = threading.Event()

    def kill():
        stuck.set()
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass

    def armed():
        t = threading.Timer(stuck_s, kill)
        t.daemon = True
        t.start()
        return t

    timer, tests, name, lines, ended = armed(), [], None, [], False
    begun = 0
    for line in p.stdout:
        line = line.rstrip("\n")
        m = re.match(r"^\[(?: RUN| OK |FAIL)\] (\S+)", line)
        if m:
            timer.cancel()
            timer = armed()
        if m and line.startswith("[ RUN]"):
            name, lines, begun = m.group(1), [], begun + 1
        elif m and m.group(1) == name:
            tests.append((name, lines, "OK" if line.startswith("[ OK ]") else "FAIL"))
            name, lines = None, []
        elif name is None and RAN.match(line):
            ended = True
        else:
            lines.append(line)
            if len(lines) > 2 * KEEP:  # a report is at the end, or everything before it is noise
                del lines[:KEEP]
    p.wait()
    timer.cancel()
    if name is not None:
        tests.append((name, lines, None))
    return p.returncode, stuck.is_set(), ended, begun, tests


def first_line(lines):
    return next((l.strip() for l in lines if REPORT.search(l)), next((l.strip() for l in reversed(lines) if l.strip()), ""))


def shard(binary, k, n, stuck_s=STUCK_S):
    """-> (tests begun, findings [(kind, test, first line, lines)], trouble or None)"""
    findings, begun, after, seen = [], 0, None, set()
    with tempfile.TemporaryDirectory(prefix="sf-san-") as tmp:
        env = dict(os.environ, TMPDIR=tmp, TMP=tmp, TEMP=tmp)
        while True:
            cmd = [binary, "--shard", f"{k}/{n}"] + (["--after", after] if after else [])
            rc, stuck, ended, count, tests = one_process(cmd, env, stuck_s)
            begun += count
            for name, lines, how in tests:
                if how == "FAIL":
                    findings.append(("sanitizer" if any(REPORT.search(l) for l in lines) else "failed", name, first_line(lines), lines))
                elif how == "OK" and any(REPORT.search(l) for l in lines):  # (a check that only reports)
                    findings.append(("sanitizer", name, first_line(lines), lines))
            last = tests[-1] if tests else None
            if last is None or last[2] is not None:
                if ended and rc in (0, 1):
                    return begun, findings, None
                return begun, findings, f"shard {k}/{n} ended with {rc} outside a test" + (f" (after {last[0]})" if last else "")
            name, lines, _ = last
            if name in seen:  # --after did not get past it: never the same test for ever
                return begun, findings, f"shard {k}/{n} came back to {name}"
            seen.add(name)
            kind = "stuck" if stuck else "sanitizer" if any(REPORT.search(l) for l in lines) else "crashed"
            what = f"no end within {stuck_s} s" if stuck else first_line(lines) if kind == "sanitizer" else f"exit code {rc}: {first_line(lines)}"
            findings.append((kind, name, what, lines))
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


def run(binary, k, n, procs, out, stuck_s=STUCK_S, say=print):
    os.makedirs(out, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(procs) as pool:
        done = list(pool.map(lambda i: shard(binary, k * procs + i, n * procs, stuck_s), range(procs)))
    begun = sum(d[0] for d in done)
    findings = sorted((f for d in done for f in d[1]), key=lambda f: (["sanitizer", "crashed", "stuck", "failed"].index(f[0]), f[1]))
    trouble = [d[2] for d in done if d[2]]
    with open(os.path.join(out, "findings.tsv"), "w", encoding="utf-8") as tsv:
        for kind, name, what, lines in findings:
            tsv.write("\t".join((kind, name, what.replace("\t", " ")[:300])) + "\n")
            with open(os.path.join(out, f"{kind}-{name}.txt"), "w", encoding="utf-8") as f:
                f.write("\n".join(lines[-KEEP:]) + "\n")
            say(f"\n{kind.upper()}: {name}: {what[:300]}")
            for l in stack(lines):
                say("    " + l[:220])
        for t in trouble:
            tsv.write(f"trouble\t-\t{t}\n")
            say(f"\nTROUBLE: {t}")
    counts = ", ".join(f"{sum(f[0] == x for f in findings)} {x}" for x in ("sanitizer", "crashed", "stuck", "failed"))
    say(f"\nunit sanitizers, job {k}/{n}: {begun} tests begun; {counts}" + (f"; {len(trouble)} shard(s) not run to the end" if trouble else ""))
    if begun == 0:
        return 2
    return 1 if findings or trouble else 0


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
    if w == "hang": time.sleep(60)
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

        def go(tests, k=0, n=1, procs=2, stuck_s=20, deaf=""):
            os.environ.update(FAKE_TESTS=tests, FAKE_DEAF=deaf)
            said, out = [], tempfile.mkdtemp(dir=d)
            rc = run(fake, k, n, procs, out, stuck_s, said.append)
            rows = [l.rstrip("\n").split("\t") for l in open(os.path.join(out, "findings.tsv"), encoding="utf-8")]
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
    ap.add_argument("--out", default="unit-sanitizers")
    a = ap.parse_args()
    jk, jn = map(int, a.job.split("/"))
    if not 0 <= jk < jn or a.procs < 1:
        ap.error("--job wants K/N with 0 <= K < N")
    sys.exit(run(a.binary, jk, jn, a.procs, a.out))
