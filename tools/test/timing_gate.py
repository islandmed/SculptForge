#!/usr/bin/env python3
"""timing_gate.py EXE: the strict speed checks, on fixed hardware with nothing beside them (docs/testing-flow.md "Timing gate").

Runs the TESTS below from the unit test program at their own limits (SF_BENCH_LIMITS=1: no slack for a loaded machine), prints every
number they print, and says one of:
  green    exit 0   every test ran and passed, and other programs used at most BUSY cores while they ran
  red      exit 1   a test failed (or didn't run: renamed or removed) on a quiet machine
  NOT RUN  exit 3   the machine was busy (it never got quiet within --wait seconds, or got busy during the run) or its load could not
                    be read. The numbers mean nothing then: never a pass, and never blamed on the code.
A pass during which the machine got busy says nothing: it waits for quiet and measures again, at most TRIES times in all and within LIMIT
seconds. That is for NOT RUN only: a red from a quiet machine is final, and only a quiet pass can be green. ctest has it as `timing_gate` (label timing) only on the maintainers' PC and on a Mac that is no hosted runner:
scripts/release.sh --stage runs it on both, as a slowdown can show on one system alone.
The load is the whole machine's: under WSL Windows' own counter (typeperf), as /proc/stat there only sees the Linux side; top on macOS.
  timing_gate.py --self-test
"""
import argparse, os, re, subprocess, sys, threading, time

TESTS = [
    "nightly_smooth_fold_speed_dense_sphere_costs_the_same_with_the_fold_step",
    "nightly_smooth_seam_speed_dense_sphere_symmetry_on_the_plane_costs_one_dab",
    "nightly_qremesh_small_mesh_at_the_defaults_is_fast",
]
BUSY = 2.0  # cores other programs may use
TRIES = 3
LIMIT = 540  # seconds for all tries (ctest stops timing_gate at 600)
TYPEPERF = "/mnt/c/Windows/System32/typeperf.exe"
GREEN, RED, NOT_RUN = 0, 1, 3


def typeperf_percent(text):
    """The values of typeperf's CSV lines ("time","12.3"), in percent of the whole CPU."""
    return [float(v) for v in re.findall(r'^"\d[^"]*","\s*([\d.]+)"', text.replace("\r", ""), re.M)]


def top_percent(text):
    """CPU in use from macOS' `top -l 2`: its last report (the first one counts from boot); None without two of them."""
    idle = re.findall(r"^CPU usage:.*?([\d.]+)% idle", text, re.M)
    return 100.0 - float(idle[-1]) if len(idle) > 1 else None


def busy_cores(seconds=3):
    """Cores in use on the whole machine, averaged over some seconds; None when it can't be read."""
    cores = os.cpu_count() or 1
    try:
        if os.path.exists(TYPEPERF):
            out = subprocess.run([TYPEPERF, r"\Processor(_Total)\% Processor Time", "-si", "1", "-sc", str(seconds)],
                                 capture_output=True, text=True, timeout=seconds + 30, cwd="/mnt/c").stdout
            got = typeperf_percent(out)
            return sum(got) / len(got) * cores / 100 if got else None
        if sys.platform == "darwin":
            got = top_percent(subprocess.run(["/usr/bin/top", "-l", "2", "-n", "0", "-s", str(seconds)],
                                             capture_output=True, text=True, timeout=seconds + 30).stdout)
            return None if got is None else got * cores / 100

        def stat():
            v = [int(x) for x in open("/proc/stat").readline().split()[1:9]]
            return sum(v) - v[3] - v[4], sum(v)
        b0, t0 = stat()
        time.sleep(seconds)
        b1, t1 = stat()
        return (b1 - b0) / max(1, t1 - t0) * cores
    except (OSError, ValueError, subprocess.SubprocessError):
        return None


def run_tests(exe):
    """Runs TESTS in one process; (output, cores other programs used meanwhile or None)."""
    import resource  # (not on Windows, where only the self-test runs)
    env = {k: v for k, v in os.environ.items() if k not in ("SF_THREADS", "SF_TIME_LIMIT_SCALE", "SF_TEST_AREA")}
    env["SF_BENCH_LIMITS"] = "1"
    samples, done = [], threading.Event()

    def watch():
        while not done.is_set():
            samples.append(busy_cores())
    own0, t0 = resource.getrusage(resource.RUSAGE_CHILDREN), time.time()
    p = subprocess.Popen([exe, "--nightly", *TESTS], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", env=env)
    w = threading.Thread(target=watch)
    w.start()
    out = p.communicate()[0]
    wall, own1 = time.time() - t0, resource.getrusage(resource.RUSAGE_CHILDREN)
    done.set()
    own = (own1.ru_utime + own1.ru_stime - own0.ru_utime - own0.ru_stime) / max(wall, 0.01)
    w.join()
    full = samples[:-1] or samples  # the last sample runs on past the end of the tests
    return out + (f"\nended with code {p.returncode}\n" if p.returncode not in (0, 1) else ""), \
        None if None in full else max(0.0, sum(full) / len(full) - own)


def verdict(out, others):
    """(exit code, why)"""
    missing = [t for t in TESTS if not re.search(rf"^\[(?: OK |FAIL)\] {t} \(", out, re.M)]
    failed = [t for t in TESTS if re.search(rf"^\[FAIL\] {t} \(", out, re.M)]
    if others is None:
        return NOT_RUN, "the machine's load could not be read during the run"
    if others > BUSY:
        return NOT_RUN, f"other programs used {others:.1f} cores during the run (at most {BUSY:g})"
    if missing:
        return RED, "did not run to its end (crashed, renamed or removed?): " + " ".join(missing)
    if failed:
        return RED, "over the limit: " + " ".join(failed)
    return GREEN, f"{len(TESTS)} tests at their own limits, other programs used {others:.1f} cores"


def gate(exe, wait, load=busy_cores, run=run_tests, sleep=time.sleep, clock=time.time):
    """(exit code, why). `took` = the longest pass so far: no wait and no further pass that would go past LIMIT."""
    last, took, busy_run = clock() + LIMIT, 0.0, ""
    for n in range(1, TRIES + 1):
        t0 = clock()
        end = min(t0 + wait, last - took)
        while True:
            busy = load()
            if busy is not None and busy <= BUSY:
                break
            if clock() >= end:
                why = "the machine's load could not be read" if busy is None else f"{busy:.1f} cores busy, not quiet within {clock() - t0:.0f} s"
                return NOT_RUN, why + (f" (before that: {busy_run})" if busy_run else "")
            sleep(5)
        print(f"timing gate: quiet ({busy:.1f} cores busy), pass {n} of at most {TRIES}", flush=True)
        t0 = clock()
        out, others = run(exe)
        took = max(took, clock() - t0)
        print(out, flush=True)
        code, why = verdict(out, others)
        if code != NOT_RUN:
            return code, why
        busy_run = why
        if n == TRIES or clock() + took > last:
            return NOT_RUN, why + (f", in each of {n} passes" if n > 1 else "")
        print(f"timing gate: pass {n} does not count: {why}; measuring again once it is quiet", flush=True)


def self_test():
    ok = "".join(f"[ OK ] {t} (5 ms)\n" for t in TESTS)
    bad = ok.replace(f"[ OK ] {TESTS[0]}", f"[FAIL] {TESTS[0]}")
    quiet = lambda: 0.5
    import io
    shown, sys.stdout = sys.stdout, io.StringIO()
    no = lambda exe: (_ for _ in ()).throw(AssertionError("ran on a busy machine"))
    assert gate("x", 0, quiet, lambda e: (ok, 0.3))[0] == GREEN
    assert gate("x", 0, quiet, lambda e: (bad, 0.3))[0] == RED
    assert gate("x", 0, quiet, lambda e: (ok.split("\n", 1)[1], 0.3))[0] == RED, "a test that didn't run passed"
    assert gate("x", 0, quiet, lambda e: ("", 0.3))[0] == RED, "an empty run passed"
    assert gate("x", 0, quiet, lambda e: (ok, 2.5))[0] == NOT_RUN, "a pass on a busy machine counted"
    assert gate("x", 0, quiet, lambda e: (bad, 2.5))[0] == NOT_RUN, "a red on a busy machine counted"
    assert gate("x", 0, quiet, lambda e: (ok, None))[0] == NOT_RUN
    assert gate("x", 0, lambda: 5.0, no)[0] == NOT_RUN
    assert gate("x", 0, lambda: None, no)[0] == NOT_RUN
    def passes(*runs):  # the runs one after the other: (verdict, how many were taken)
        left = list(runs)
        return gate("x", 0, quiet, lambda e: left.pop(0))[0], len(runs) - len(left)
    assert passes((bad, 2.6), (ok, 0.3), (bad, 0.3)) == (GREEN, 2), "busy, then green on a quiet machine"
    assert passes((ok, 2.6), (bad, 0.3), (ok, 0.3)) == (RED, 2), "busy, then red on a quiet machine"
    assert passes((bad, 0.3), (ok, 0.3)) == (RED, 1), "a red on a quiet machine was measured again"
    assert passes((ok, 2.6), (bad, 2.6), (ok, None), (ok, 0.3)) == (NOT_RUN, 3), "more than three passes, or a busy one counted"
    now = [0.0]
    def slow(e):  # 300 s a pass: a second one would go past LIMIT
        now[0] += 300
        return ok, 2.6
    assert gate("x", 0, quiet, slow, clock=lambda: now[0])[0] == NOT_RUN and now[0] == 300, "a pass past the time limit"
    loads = iter([1.0] + [5.0] * 1000)
    now[0] = 0.0
    def tick(s):
        now[0] += s
    code, why = gate("x", 180, lambda: next(loads), lambda e: (tick(60), (ok, 2.6))[1], tick, lambda: now[0])
    assert code == NOT_RUN and "before that: other programs used 2.6" in why and now[0] <= 245, (why, now)
    loads = iter([5.0, None, 1.0])
    assert gate("x", 60, lambda: next(loads), lambda e: (ok, 0.0), lambda s: None)[0] == GREEN, "it did not wait for quiet"
    assert typeperf_percent('\r\n"(PDH-CSV 4.0)","\\\\PC\\x"\r\n"12/22/2026 04:36:02.843","53.5"\r\n"12/22/2026 04:36:05.2"," 1.5"\r\nExiting') == [53.5, 1.5]
    cpu = "CPU usage: 9.52% user, 14.28% sys, 76.19% idle \nSharedLibs: 1M\n"
    assert top_percent(cpu + cpu.replace("76.19", "95.0")) == 5.0 and top_percent(cpu) is None and top_percent("") is None
    import glob  # each test of the list exists
    src = "".join(open(f, encoding="utf-8").read() for f in glob.glob(os.path.join(os.path.dirname(__file__), "../../tests/test_*.cpp")))
    for t in TESTS:
        assert f"TEST({t})" in src, f"{t} is not in tests/"
    sys.stdout = shown
    print("timing_gate self-test ok")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("exe", nargs="?")
    ap.add_argument("--wait", type=float, default=180, help="seconds to wait for a quiet machine")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    if not a.exe:
        ap.error("which test program?")
    print("CTEST_FULL_OUTPUT")  # (ctest cuts a passing test's output at 1 KB without this)
    code, why = gate(a.exe, a.wait)
    print(f"timing gate: {'green' if code == GREEN else 'RED' if code == RED else 'NOT RUN'}: {why}")
    return code


if __name__ == "__main__":
    sys.exit(main())
