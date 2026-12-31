#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""All parts of ci.yml's build matrix together ran the whole test list, each test in one part, and no part took too long.

  parts.py write --build build --junit build/ctest.xml [--more build/ctest-ui.xml] [--second-tries build/second-tries.json] --key windows --shard 3 --shards 8
           --out part.json [-- ctest args without -I]
      in each part, after its tests and before the budget's second look: the names it really ran (the first run's JUnit file) and the whole
      list it is a part of (ctest itself). --more: tests run beside that list (macOS: a few UI tests). --second-tries: the list tools/test/run.py left.
  parts.py check DIR
      in job `parts`, after all of them: DIR holds every part's file. Env: MATRIX (the matrix that ran), REPO, RUN_ID (its jobs' times),
      EVENT and REF (where a part that took too long is only a warning).
  parts.py --self-test

Red when: a part left no file (cut by its time limit, cancelled, or its tests never ran), a test ran in no part or in two, a test never
started (a fixture's setup and cleanup run in every part that needs them), the parts don't agree on the whole list, a part didn't pass, or a
part took over LIMIT_MIN minutes. On main, in a release's stage, on a try branch (try/...) and for a pull request (nobody outside can help our
slow machines) that last one is a warning: every test did run.
The summary says the two apart: "Tests: ..." and "Time: ...", with every part over the time and what its build took of it (a slow machine is
slow in both). The first also names what passed only on its second try. Tests that skipped themselves or are disabled are named, and so is the number of UI tests a system leaves out.
"""
import argparse
import glob
import json
import os
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from datetime import datetime

LIMIT_MIN = 55  # (the job's own limit is 75, on Linux and ARM64 90: a part near it is cut on a slow day, and then nobody knows what it would have said)


def outcomes(junit):
    """{"ran", "skipped", "notrun"}: names. ctest writes a testcase for a test it never started, too: only status run and fail ran."""
    out = {"ran": [], "skipped": [], "notrun": []}
    for c in ET.parse(junit).getroot().iter("testcase"):
        status, why = c.get("status"), c.find("skipped")
        if status in ("run", "fail"):
            kind = "ran"
        elif status == "disabled" or (status == "notrun" and why is not None and why.get("message", "").startswith("SKIP_R")):
            kind = "skipped"  # (SKIP_RETURN_CODE, SKIP_REGULAR_EXPRESSION: it started and said so)
        else:
            kind = "notrun"
        out[kind].append(c.get("name"))
    return {k: sorted(v) for k, v in out.items()}


def listed(build, args):
    """What ctest would run with these args and no -I (its own JSON), nightly tests left out as tools/test/run.py leaves them out."""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "test"))
    import run
    out = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1", *run.without_nightly(args)],
                         capture_output=True, text=True, encoding="utf-8", check=True).stdout
    return json.loads(out)["tests"]


def whole_list(build, args):
    return sorted(t["name"] for t in listed(build, args))


def fixtures(tests):
    """The tests that set something up for others or put it away (the warm UI server): ctest runs them in every part that needs them."""
    return sorted(t["name"] for t in tests if any(p["name"] in ("FIXTURES_SETUP", "FIXTURES_CLEANUP") for p in t.get("properties", [])))


def label(m):
    return f"{m['name']} ({m['shard']}/{m['shards']})"


def minutes(job):
    if not job.get("started_at") or not job.get("completed_at"):
        return None
    a, b = (datetime.fromisoformat(job[k].replace("Z", "+00:00")) for k in ("started_at", "completed_at"))
    return (b - a).total_seconds() / 60


def build_minutes(job):
    """What the job's build step took, or None. (Each system has its own step; the others' are skipped, with a time of 0.)"""
    return max((minutes(s) or 0 for s in job.get("steps") or [] if s["name"].split()[0] == "Build" and s.get("conclusion") != "skipped"), default=None)


def slow_is_red(event, ref):
    return event == "schedule" or not (event == "pull_request" or ref in ("refs/heads/main", "refs/heads/staging") or ref.startswith("refs/heads/try/"))


def second_tries(paths):
    """The tests of this part that passed only on the rerun, from the runner's --second-tries files; None when there is no such file."""
    out, seen = [], False
    for p in paths:
        if os.path.exists(p):
            seen = True
            with open(p, encoding="utf-8") as f:
                out += [t["test"] for t in json.load(f)["second"]]
    return sorted(set(out)) if seen else None


def again(files, matrix):
    """What the summary says of second tries. (A fixture runs again with every test that needs it: that is no second try of its own.)"""
    of = {(m["key"], m["shard"]): label(m) for m in matrix}
    got = [f"{n} [{of.get((f['key'], f['shard']), f['key'])}]" for f in files for n in f.get("second") or [] if n not in f["fixtures"]]
    unknown = sum(f.get("second") is None for f in files)
    return (f"{len(got)} passed only on the second try" + (": " + ", ".join(sorted(got)) if got else "")
            + (f"; {unknown} part(s) didn't say" if unknown else ""))


def verdicts(errs, slow, tries):
    """The summary's first lines: whether the tests are good and whether the time is are two questions."""
    return [f"Tests: {'RED, ' + str(len(errs)) + ' thing(s) wrong, named below' if errs else 'green, the whole list ran and every part passed'}; {tries}",
            f"Time: {len(slow)} part(s) over {LIMIT_MIN} minutes" + (":" if slow else ""), *(f"  {s}" for s in slow)]


def judge(matrix, files, jobs):
    """(errors, parts that took too long, lines for the summary)."""
    errs, slow, lines = [], [], []
    by = {(f["key"], f["shard"], f["shards"]): f for f in files}
    job = {j["name"]: j for j in jobs}
    if not matrix:
        errs.append("the matrix is empty")
    for key in sorted({m["key"] for m in matrix}):
        mine = [m for m in matrix if m["key"] == key]
        shards = {m["shards"] for m in mine}
        if len(shards) != 1 or sorted(m["shard"] for m in mine) != list(range(1, max(shards) + 1)):
            errs.append(f"{key}: the matrix doesn't hold parts 1 to {max(shards)} once each")
        ran, whole, skipped, notrun, more, ui, every = {}, None, set(), set(), set(), set(), set()
        for m in mine:
            j = job.get(label(m)) or {}
            took = minutes(j)
            if j.get("conclusion") != "success":
                errs.append(f"{label(m)}: {j.get('conclusion') or 'no result'}, not passed")
            if took is None:
                errs.append(f"{label(m)}: its time is unknown")
            elif took > LIMIT_MIN:
                built = build_minutes(j)
                slow.append(f"{label(m)}: {took:.0f} minutes, over {LIMIT_MIN}{'' if built is None else f' (its build {built:.0f})'}: split its dearest tests or add a part")
            f = by.get((key, m["shard"], m["shards"]))
            lines.append(f"{label(m)}: {len(f['ran']) if f else 'no list of'} tests, {'?' if took is None else round(took)} min")
            if f is None:
                errs.append(f"{label(m)}: left no list of the tests it ran (cut, cancelled, or its tests never started)")
                continue
            if whole is None:
                whole = f["whole"]
            elif whole != f["whole"]:
                errs.append(f"{label(m)}: its whole test list is not the one of the part before it")
            for n in f["ran"] + f["skipped"]:
                ran.setdefault(n, []).append(m["shard"])
            skipped |= set(f["skipped"])
            notrun |= set(f["notrun"])
            more |= set(f["more"])
            ui |= set(f["ui"])
            every |= set(f["fixtures"])
        whole = set(whole or [])
        if not whole:
            errs.append(f"{key}: no test list at all")
        for what, names in (("never started", notrun), ("ran in no part", whole - set(ran) - notrun), ("ran but not in the list", set(ran) - whole),
                            ("ran more than once", {n for n, s in ran.items() if len(s) > 1 and n not in every})):
            if names:
                errs.append(f"{key}: {len(names)} test(s) {what}: {', '.join(sorted(names)[:8])}{' ...' if len(names) > 8 else ''}")
        lines.append(f"{key}: {len(whole)} tests in the list, {len((set(ran) & whole) - skipped)} of them ran in {len(mine)} part(s)")
        if skipped:
            lines.append(f"{key}: {len(skipped)} skipped themselves or are disabled: {', '.join(sorted(skipped))}")
        out = ui - whole - more
        if out:
            lines.append(f"{key}: {len(out)} of {len(ui)} UI tests are NOT in its list and never run there")
    return errs, slow, lines


def jobs_of(repo, run_id):
    out = subprocess.run(["gh", "api", "--paginate", f"repos/{repo}/actions/runs/{run_id}/jobs?per_page=100", "--jq", ".jobs[]"],
                         capture_output=True, text=True, check=True).stdout
    return [json.loads(line) for line in out.splitlines() if line.strip()]


def check(folder):
    files = []
    for p in sorted(glob.glob(os.path.join(folder, "**", "*.json"), recursive=True)):
        with open(p, encoding="utf-8") as f:
            files.append(json.load(f))
    matrix = json.loads(os.environ["MATRIX"])["include"]
    errs, slow, lines = judge(matrix, files, jobs_of(os.environ["REPO"], os.environ["RUN_ID"]))
    red = slow_is_red(os.environ["EVENT"], os.environ["REF"])
    print("\n".join(verdicts(errs, slow, again(files, matrix)) + [""] + lines))
    for s in slow:
        print(f"::{'error' if red else 'warning'}::{s}")
    for e in errs:
        print(f"::error::{e}")
    return 1 if errs or (slow and red) else 0


def self_test():
    matrix = [{"name": "Windows", "key": "windows", "shard": k, "shards": 2} for k in (1, 2)] + [{"name": "macOS", "key": "macos", "shard": 1, "shards": 1}]

    def part(key, shard, shards, ran, whole, **more):
        return {"key": key, "shard": shard, "shards": shards, "ran": ran, "whole": whole, "skipped": [], "notrun": [], "more": [], "ui": [], "fixtures": [], **more}

    def files():
        whole = ["a", "b", "c"]
        return [part("windows", 1, 2, ["a", "c"], whole), part("windows", 2, 2, ["b"], whole), part("macos", 1, 1, ["a"], ["a"], more=["ui_x"], ui=["ui_x", "ui_y", "ui_z"])]

    def jobs(end="2026-01-01T00:55:00Z", how="success"):
        out = [{"name": label(m), "conclusion": "success", "started_at": "2026-01-01T00:00:00Z", "completed_at": "2026-01-01T00:20:00Z"} for m in matrix]
        out[0].update(conclusion=how, completed_at=end)
        return out

    def red(want, m=matrix, f=None, j=None):
        errs = judge(m, files() if f is None else f, jobs() if j is None else j)[0]
        assert any(want in e for e in errs), f"wanted '{want}', got {errs}"

    errs, slow, lines = judge(matrix, files(), jobs())
    assert not errs and not slow, (errs, slow)
    assert verdicts(errs, slow, "none") == ["Tests: green, the whole list ran and every part passed; none", "Time: 0 part(s) over 55 minutes"]
    assert "macos: 2 of 3 UI tests are NOT in its list and never run there" in lines, lines
    late = jobs(end="2026-01-01T00:56:00Z")
    late[0]["steps"] = [{"name": "Build", "conclusion": "skipped", "started_at": "2026-01-01T00:01:00Z", "completed_at": "2026-01-01T00:01:00Z"},
                        {"name": "Build (Windows; the compiler)", "conclusion": "success", "started_at": "2026-01-01T00:01:00Z", "completed_at": "2026-01-01T00:26:00Z"}]
    errs, slow, _ = judge(matrix, files(), late)  # (a part over the time is no error of the tests)
    assert not errs and slow == ["Windows (1/2): 56 minutes, over 55 (its build 25): split its dearest tests or add a part"], (errs, slow)
    assert verdicts(errs, slow, "none")[:2] == ["Tests: green, the whole list ran and every part passed; none", "Time: 1 part(s) over 55 minutes:"]
    errs, slow, _ = judge(matrix, files()[1:], late)  # (and a lost part stays one, however long another took)
    assert errs and slow and verdicts(errs, slow, "none")[0].startswith("Tests: RED"), (errs, slow)
    for event, ref, want in (("push", "main", False), ("push", "staging", False), ("workflow_dispatch", "try/line10", False), ("workflow_dispatch", "try", True),
                             ("workflow_dispatch", "feat/try/x", True), ("schedule", "main", True), ("schedule", "try/x", True)):
        assert slow_is_red(event, "refs/heads/" + ref) == want, (event, ref)
    assert not slow_is_red("pull_request", "refs/pull/1/merge")
    three = files()
    three[0]["second"], three[1]["second"], three[2]["second"] = ["b", "up"], [], ["case:odd"]
    three[0]["fixtures"] = ["up"]
    assert again(three, matrix) == "2 passed only on the second try: b [Windows (1/2)], case:odd [macOS (1/1)]", again(three, matrix)
    three[0]["second"], three[2]["second"] = [], None
    assert again(three, matrix) == "0 passed only on the second try; 1 part(s) didn't say", again(three, matrix)
    red("cancelled, not passed", j=jobs(how="cancelled"))
    red("timed_out, not passed", j=jobs(how="timed_out"))
    red("no result, not passed", j=jobs()[1:])
    red("left no list", f=files()[1:])
    red("ran in no part: a, c", f=files()[1:])
    lost, twice, other, never, skip = files(), files(), files(), files(), files()
    lost[0]["ran"] = ["a"]
    red("1 test(s) ran in no part: c", f=lost)
    twice[1]["ran"] = ["a", "b"]
    red("ran more than once: a", f=twice)
    warm = [part("windows", k, 2, ["up", *own], ["a", "b", "c", "up"], fixtures=["up"]) for k, own in ((1, ["a", "c"]), (2, ["b"]))] + files()[2:]
    errs, _, lines = judge(matrix, warm, jobs())
    assert not errs and "windows: 4 tests in the list, 4 of them ran in 2 part(s)" in lines, (errs, lines)
    red("ran in no part: up", f=[dict(f, ran=[n for n in f["ran"] if n != "up"]) for f in warm])
    red("windows: 1 test(s) ran in no part: c", f=[dict(f, ran=[n for n in f["ran"] if n != "c"]) for f in warm])
    warm[1]["ran"].append("a")  # (a fixture beside it excuses no other test)
    red("windows: 1 test(s) ran more than once: a", f=warm)
    assert fixtures([{"name": "up", "properties": [{"name": "FIXTURES_SETUP", "value": ["w"]}]}, {"name": "down", "properties": [{"name": "FIXTURES_CLEANUP", "value": ["w"]}]},
                     {"name": "t", "properties": [{"name": "FIXTURES_REQUIRED", "value": ["w"]}]}, {"name": "bare"}]) == ["down", "up"]
    other[1]["whole"] = ["a", "b", "c", "d"]
    red("not the one of the part before", f=other)
    never[0].update(ran=["a"], notrun=["c"])
    red("1 test(s) never started: c", f=never)
    skip[0].update(ran=["a"], skipped=["c"])
    errs, _, lines = judge(matrix, skip, jobs())
    assert not errs and "windows: 1 skipped themselves or are disabled: c" in lines and "windows: 3 tests in the list, 2 of them ran in 2 part(s)" in lines, (errs, lines)
    red("doesn't hold parts 1 to 2", m=matrix[1:])
    red("the matrix is empty", m=[])
    try:
        ET.XMLParser()
    except ImportError:  # some system Pythons (Rocky 8's 3.12) ship a pyexpat that doesn't load; no job that counts parts runs on one, and there it would fail
        print("parts.py self-test ok but for reading ctest's file: no XML parser in this Python (pyexpat)")
        return 0
    with tempfile.TemporaryDirectory() as d:
        x = os.path.join(d, "ctest.xml")
        with open(x, "w", encoding="utf-8") as f:
            f.write('<testsuite><testcase name="ok" status="run"/><testcase name="bad" status="fail"><failure message=""/></testcase>'
                    '<testcase name="off" status="disabled"><skipped message="Disabled"/></testcase>'
                    '<testcase name="skip" status="notrun"><skipped message="SKIP_RETURN_CODE=77"/></testcase>'
                    '<testcase name="gone" status="notrun"><skipped message="Unable to find executable"/></testcase>'
                    '<testcase name="bare" status="notrun"/><testcase name="odd"/></testsuite>')
        got = outcomes(x)
        lists = [os.path.join(d, n) for n in ("one.json", "two.json", "none.json")]
        for path, names in zip(lists, (["b", "a"], ["a", "case:c"])):
            with open(path, "w", encoding="utf-8") as f:
                json.dump({"second": [{"test": n, "why": ""} for n in names], "failed": [{"test": "red", "why": ""}]}, f)
        assert second_tries(lists) == ["a", "b", "case:c"] and second_tries(lists[2:]) is None and second_tries([]) is None
        assert got == {"ran": ["bad", "ok"], "skipped": ["off", "skip"], "notrun": ["bare", "gone", "odd"]}, got
    print("parts.py self-test ok")
    return 0


def main(argv):
    if argv == ["--self-test"]:
        return self_test()
    at = argv.index("--") if "--" in argv else len(argv)
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    w = sub.add_parser("write")
    for a in ("--build", "--junit", "--key", "--out"):
        w.add_argument(a, required=True)
    w.add_argument("--more", default="")
    w.add_argument("--second-tries", action="append", default=[])
    for a in ("--shard", "--shards"):
        w.add_argument(a, type=int, required=True)
    sub.add_parser("check").add_argument("folder")
    a = ap.parse_args(argv[:at])
    if a.cmd == "check":
        return check(a.folder)
    rest = argv[at + 1:]
    config = rest[rest.index("-C"):rest.index("-C") + 2] if "-C" in rest else []
    tests = listed(a.build, rest)
    d = {"key": a.key, "shard": a.shard, "shards": a.shards, **outcomes(a.junit), "whole": sorted(t["name"] for t in tests), "fixtures": fixtures(tests), "second": second_tries(a.second_tries),
         "more": outcomes(a.more)["ran"] if a.more and os.path.exists(a.more) else [],
         "ui": [n for n in whole_list(a.build, config) if n.startswith("ui_")]}
    with open(a.out, "w", encoding="utf-8") as f:
        json.dump(d, f)
    print(f"{len(d['ran'])} of {len(d['whole'])} tests ran in part {a.shard} of {a.shards}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
