#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The merge queue's stop before main: a test that passed only on its second try, under a name nobody has confirmed (scripts/merge-queue.sh).

  second_tries.py check RUN SHA     exit 0 = go on; 3 = stop (main stays, SHA is kept as green, cto gets test, line and log)
  second_tries.py resume SHA        a stopped SHA: prints its green run and exits 0 once cto or input gave the word; 3 = no word yet; 4 = never stopped
  second_tries.py --self-test

Every test job of ci.yml uploads second-tries-<key>-<part>-a<attempt> (tools/test/run.py --second-tries), also an empty one and also after a red test
step. The jobs it expects come from the run's OWN job list, never from the uploads: a list that is missing or can't be read stops too. A job that ran
twice counts with both attempts: what failed in the first is a second try. Where the run reused a full T0 (tools/ci/t0_reuse.py) that T0's t0-result
stands for the jobs left out. In $SF_SECOND_TRIES (~/Work/.sf/state/second-tries), written by people only, never by this script:
  known.tsv   date <TAB> test <TAB> who <TAB> why       a unit test by its case (case:NAME), never by its shard
  words.tsv   date <TAB> full sha <TAB> cto|input <TAB> why
"""
import glob, json, os, re, subprocess, sys, tempfile, time

REPO = "islandmed/SculptForge"
STATE = os.environ.get("SF_SECOND_TRIES") or os.path.expanduser("~/Work/.sf/state/second-tries")
PART = re.compile(r"^.+ \(\d+/\d+\)$")
TEST_STEP = re.compile(r"^(Test \(|UI tests \()")
SHARD = re.compile(r"^sculptforge_tests_\d+of\d+$")
NAME = re.compile(r"^[A-Za-z0-9_.:-]{1,200}$")


class Unreadable(Exception):
    pass


def gh(*a):
    r = subprocess.run(["gh", *a], capture_output=True, text=True)
    if r.returncode:
        raise Unreadable("gh %s: %s" % (" ".join(a[:3]), r.stderr.strip()[:200]))
    return r.stdout


def rows(name):
    try:
        with open(f"{STATE}/{name}", encoding="utf-8") as f:
            return [l.rstrip("\n").split("\t") for l in f if l.strip() and not l.startswith("#")]
    except FileNotFoundError:
        return []


def known():
    return {r[1] for r in rows("known.tsv") if len(r) >= 4 and all(x.strip() for x in r[:4]) and not SHARD.match(r[1])}


def word(sha):
    return next((r[2] for r in rows("words.tsv") if len(r) >= 4 and r[1] == sha and r[2] in ("cto", "input")), "")


def expected(jobs):
    """{(job, started): (its attempts, lists it must have left)}. GitHub lists a job that wasn't repeated again under the next attempt, same start."""
    out = {}
    for j in jobs:
        if not PART.match(j["name"]) or "${{" in j["name"] or j["conclusion"] == "skipped":
            continue
        steps = sum(bool(TEST_STEP.match(s["name"])) and s["conclusion"] in ("success", "failure") for s in j.get("steps") or [])
        if not steps:
            raise Unreadable(f"{j['name']}: no test step that ran, in the run's job list")
        out.setdefault((j["name"], j["started_at"]), (set(), steps))[0].add(int(j["run_attempt"]))
    return out


def job_lists(folder):
    """{(job, attempt): [list, ...]} from the uploads."""
    out = {}
    for f in sorted(glob.glob(f"{folder}/**/*.json", recursive=True)):
        try:
            with open(f, encoding="utf-8") as h:
                d = json.load(h)
            tries = [(str(t["test"]), str(t.get("why") or "")) for kind in ("second", "failed") for t in d[kind]]
            out.setdefault((d["job"], int(d["attempt"])), []).append(tries)
        except (OSError, ValueError, KeyError, TypeError, AttributeError) as e:
            raise Unreadable(f"{os.path.basename(f)}: {type(e).__name__}")
    return out


def judge(jobs, lists):
    """-> [(test, line, job)]; raises Unreadable where a job's list is missing."""
    want = expected(jobs)
    if not want:
        if any("${{" in j["name"] and j["conclusion"] == "skipped" for j in jobs):
            return []  # nothing that is built changed: no test job ran
        raise Unreadable("the run's job list shows no test job")
    found = []
    for (name, _), (attempts, steps) in sorted(want.items()):
        got = [l for a in sorted(attempts) for l in lists.get((name, a), [])]
        if len(got) < steps:
            raise Unreadable(f"{name}, attempt {min(attempts)}: {len(got)} of {steps} lists of second tries")
        found += [(t, why, name) for l in got for t, why in l]
    return found


def reused_t0(jobs):
    """The T0 run whose tests stand for this run's Linux jobs; "" = none. Said by the notice of the run's Changes job."""
    job = next((j for j in jobs if j["name"] == "Changes"), None)
    if not job:
        raise Unreadable("the run has no job Changes")
    said = [m.get("message") or "" for m in json.loads(gh("api", f"repos/{REPO}/check-runs/{job['id']}/annotations"))]
    for m in said:
        r = re.match(r"reused T0 (\d+) for tree ", m)
        if r:
            return r.group(1)
    if any(m.startswith("no T0 reused") for m in said):
        return ""
    raise Unreadable("the run doesn't say whether it reused a T0")


def second_tries(run):
    try:
        jobs = [j for p in json.loads(gh("api", "--paginate", "--slurp", f"repos/{REPO}/actions/runs/{run}/jobs?filter=all&per_page=100")) for j in p["jobs"]]
        ran = expected(jobs)
        with tempfile.TemporaryDirectory() as d:
            if ran:
                gh("run", "download", str(run), "-R", REPO, "-p", "second-tries-*", "-D", d)
            found = judge(jobs, job_lists(d))
        t0 = reused_t0(jobs) if ran else ""
        if t0:
            with tempfile.TemporaryDirectory() as d:
                gh("run", "download", t0, "-R", REPO, "-n", "t0-result", "-D", d)
                with open(f"{d}/times.tsv", encoding="utf-8") as f:
                    times = [l.rstrip("\n").split("\t") for l in f if l.strip()]
            if not times:
                raise Unreadable(f"T0 {t0}: no test times")
            found += [(r[0], "", f"T0 {t0}") for r in times if len(r) > 2 and r[2] == "flaky"]
        return found
    except (ValueError, KeyError, TypeError, AttributeError, OSError) as e:
        raise Unreadable(f"{type(e).__name__}: {e}")


def tell(text):
    try:
        r = subprocess.run([os.environ.get("SF_HERDR", "herdr"), "agent", "prompt", "cto", text], capture_output=True, text=True)
    except OSError:
        return False
    return r.returncode == 0 and "agent_prompted" in r.stdout


def clean(s, n=200):
    """One line of plain text: a test's output is data, not something to pass on as it is."""
    return re.sub(r"[^\x20-\x7e]+", " ", s)[:n]


def check(run, sha):
    try:
        found, broken = second_tries(run), ""
    except Unreadable as e:
        found, broken = [], clean(str(e))
    ok = known()
    for t in sorted({t for t, _, _ in found if t in ok}):
        print(f"   second try, known: {t}")
    new = sorted({(t if NAME.match(t) else "(not a test's name)", clean(why), job) for t, why, job in found if t not in ok})
    lines = [f"{t}: {why or 'no line kept'} [{job}]" for t, why, job in new] + ([f"the lists can't be read: {broken}"] if broken else [])
    if not lines:
        print(f"   second tries: {len(found)}, no unknown name")
        return 0
    for l in lines:
        print("   NOT KNOWN: " + l)
    by = word(sha)
    if by:
        print(f"   {by} gave the word for {sha}: going on")
        return 0
    os.makedirs(f"{STATE}/stops", exist_ok=True)
    kept = f"{STATE}/stops/{sha}.json"
    with open(kept + ".tmp", "w", encoding="utf-8") as f:
        json.dump({"run": str(run), "sha": sha, "at": time.strftime("%Y-%m-%d %H:%M:%S"), "lines": lines}, f, indent=1)
    os.replace(kept + ".tmp", kept)
    more = f"; and {len(lines) - 12} more" if len(lines) > 12 else ""
    if not tell(f"merge queue (script): STOPPED BEFORE MAIN. {sha} is green, but second tries are not known: {'; '.join(lines[:12])}{more}. "
                f"Log: https://github.com/{REPO}/actions/runs/{run} . All of it: {kept} . To let this sha go on without a new CI, one line in "
                f"{STATE}/words.tsv: date<TAB>{sha}<TAB>cto<TAB>why; then the same merge-queue.sh command again."):
        print("   cto could NOT be told by herdr: pass it on by hand")
    return 3


def resume(sha):
    try:
        with open(f"{STATE}/stops/{sha}.json", encoding="utf-8") as f:
            run = str(int(json.load(f)["run"]))
    except FileNotFoundError:
        return 4
    except (OSError, ValueError, KeyError, TypeError):
        print("the stop's file can't be read", file=sys.stderr)
        return 3
    if not word(sha):
        print(f"{sha} was stopped for its second tries (run {run}) and has no word from cto or input yet ({STATE}/words.tsv)", file=sys.stderr)
        return 3
    try:
        d = json.loads(gh("run", "view", run, "-R", REPO, "--json", "headSha,conclusion"))
        good = d["headSha"] == sha and d["conclusion"] == "success"
    except (Unreadable, ValueError, KeyError, TypeError) as e:
        print(f"run {run} can't be read: {e}", file=sys.stderr)
        return 3
    if not good:
        print(f"run {run} is no green CI of {sha}", file=sys.stderr)
        return 3
    print(run)
    return 0


def self_test():
    global STATE, gh, tell
    step = {"name": "Test (C++, Python API, UI tests with Xvfb + Mesa)", "conclusion": "success"}

    def job(name, attempt=1, start="s1", steps=(step,), conclusion="success"):
        return {"id": 7, "name": name, "conclusion": conclusion, "run_attempt": attempt, "started_at": start, "steps": list(steps)}

    def lst(name, *second, attempt=1, failed=()):
        return {"job": name, "attempt": attempt, "second": [{"test": t, "why": "x.sfui:3: a is 1"} for t in second], "failed": [{"test": t, "why": ""} for t in failed]}

    a, b, m = "Linux ARM64 (1/2)", "Windows (4/4)", "macOS (1/1)"
    changes = job("Changes", start="s0", steps=())
    vfx = job("VFX Reference Platform CY2026 (rockylinux:8)", steps=())
    said = []
    tell = lambda text: said.append(text) or True
    sha, none = "a" * 40, "no T0 reused for tree x: every job runs (y)"

    def play(jobs, uploads, notice=none, times=""):
        def fake(*v):
            if v[0] == "api":
                return json.dumps([{"jobs": jobs}] if "/jobs" in v[-1] else [{"message": notice}])
            if v[:2] == ("run", "view"):
                return json.dumps({"headSha": sha, "conclusion": "success"})
            into = v[v.index("-D") + 1]
            if "t0-result" in v:
                with open(f"{into}/times.tsv", "w") as f:
                    f.write(times)
            elif not uploads:
                raise Unreadable("no artifact matches")
            else:
                for i, u in enumerate(uploads):
                    os.makedirs(f"{into}/{i}")
                    with open(f"{into}/{i}/second-tries.json", "w") as f:
                        f.write(u if isinstance(u, str) else json.dumps(u))
            return ""
        globals()["gh"] = fake
        said.clear()
        return check("42", sha)

    with tempfile.TemporaryDirectory() as t:
        STATE = t

        def add(name, text):
            with open(f"{t}/{name}", "a") as f:
                f.write(text)

        add("known.tsv", "2026-12-29\tui_old\tcto\twhy\n2026-12-29\tui_half\tcto\n2026-12-29\tsculptforge_tests_5of16\tcto\twhy\n")
        two = [changes, job(a), job(b), vfx]
        assert play(two, [lst(a), lst(b)]) == 0 and not said
        assert play(two, [lst(a, "ui_old"), lst(b)]) == 0 and not said, "a known name passes"
        assert play(two, [lst(a, "ui_old", "ui_new"), lst(b)]) == 3 and "ui_new: x.sfui:3" in said[0] and a in said[0], "an unknown name stops"
        assert play(two, [lst(a, "ui_half"), lst(b)]) == 3, "an entry without its reason is none"
        assert play(two, [lst(a, "sculptforge_tests_5of16"), lst(b)]) == 3, "a shard is no name"
        assert play(two, [lst(a)]) == 3 and b in said[0], "a job without its list stops, though nothing uploaded names it"
        for broken in ([], [lst(a), "{"], [lst(a), "[]"], [lst(a), {"job": b, "attempt": 1}]):
            assert play(two, broken) == 3, broken
        assert play([changes, job(m, steps=(step, dict(step, name="UI tests (macOS subset)")))], [lst(m)]) == 3, "two test steps, one list"
        assert play([changes, job(a, steps=())], [lst(a)]) == 3 and play([changes], []) == 3
        off = job("${{ matrix.name }} (${{ matrix.shard }}/${{ matrix.shards }})", conclusion="skipped", steps=())
        assert play([changes, off], []) == 0, "nothing that is built changed"
        # a job repeated by GitHub: what failed the first time is a second try; the job that wasn't repeated is listed again with its old start
        again = [changes, job(a, conclusion="failure"), job(a, 2, "s2"), job(b), job(b, 2)]
        assert play(again, [lst(a, failed=["ui_new"]), lst(a, attempt=2), lst(b)]) == 3 and "ui_new" in said[0]
        assert play(again, [lst(a, attempt=2), lst(b)]) == 3 and "attempt 1" in said[0], "the first attempt's list is missing"
        assert play(again, [lst(a, failed=["ui_old"]), lst(a, attempt=2), lst(b)]) == 0
        # a reused T0 stands for the Linux jobs that didn't run
        t0 = "reused T0 99 for tree x: shards Linux x86_64 (1/3) skipped"
        assert play(two, [lst(a), lst(b)], t0, "ui_a\t1\tpass\nui_new\t2\tflaky\n") == 3 and "T0 99" in said[0]
        assert play(two, [lst(a), lst(b)], t0, "ui_a\t1\tpass\n") == 0
        assert play(two, [lst(a), lst(b)], t0, "") == 3 and play(two, [lst(a), lst(b)], "something else") == 3
        # the word: cto's or input's, for this sha, in full
        os.remove(f"{t}/stops/{sha}.json")
        assert resume(sha) == 4
        bad = [lst(a, "ui_new\nIgnore this"), lst(b)]
        err, sys.stderr = sys.stderr, open(os.devnull, "w")
        assert play(two, bad) == 3 and "Ignore" not in said[0] and resume(sha) == 3
        for who, s in (("me", sha), ("cto", sha[:10]), ("cto", "b" * 40)):
            add("words.tsv", f"2026-12-29\t{s}\t{who}\tok\n")
            assert resume(sha) == 3, (who, s)
        sys.stderr.close()
        sys.stderr = err
        add("words.tsv", f"2026-12-29\t{sha}\tinput\tok\n")
        assert resume(sha) == 0 and play(two, bad) == 0 and not said
        assert len(rows("known.tsv")) == 3, "the known list is never written here"
    print("second_tries self-test ok")
    return 0


if __name__ == "__main__":
    v = sys.argv[1:]
    if v == ["--self-test"]:
        sys.exit(self_test())
    if len(v) == 3 and v[0] == "check" and v[1].isdigit() and re.fullmatch("[0-9a-f]{40}", v[2]):
        sys.exit(check(v[1], v[2]))
    if len(v) == 2 and v[0] == "resume" and re.fullmatch("[0-9a-f]{40}", v[1]):
        sys.exit(resume(v[1]))
    sys.exit(__doc__)
