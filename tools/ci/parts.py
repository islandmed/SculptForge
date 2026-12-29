#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""All parts of ci.yml's build matrix together ran the whole test list, each test in one part, and no part took too long.

  parts.py write --build build --junit build/ctest.xml --key windows --shard 3 --shards 8 --out part.json [-- ctest args without -I]
      in each part, after its tests: the names it really ran (the first run's JUnit file) and the whole list it is a part of (ctest itself)
  parts.py check DIR
      in job `parts`, after all of them: DIR holds every part's file. Env: MATRIX (the matrix that ran), REPO, RUN_ID (its jobs' times).
  parts.py --self-test

Red when: a part left no file (cut by its time limit, cancelled, or its tests never ran), a test ran in no part or in two, the parts don't
agree on the whole list, a part didn't pass, or a part took over LIMIT_MIN minutes: split its dearest tests or add a part.
"""
import argparse
import glob
import json
import os
import subprocess
import sys
import xml.etree.ElementTree as ET
from datetime import datetime

LIMIT_MIN = 55  # (the job's own limit is 75: a part near it is cut on a slow day, and then nobody knows what it would have said)


def run_names(junit):
    return sorted(c.get("name") for c in ET.parse(junit).getroot().iter("testcase"))


def whole_list(build, args):
    """What ctest would run with these args and no -I, nightly tests left out as tools/test/run.py leaves them out."""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "test"))
    import run
    out = subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1", *run.without_nightly(args)],
                         capture_output=True, text=True, encoding="utf-8", check=True).stdout
    return sorted(t["name"] for t in json.loads(out)["tests"])


def label(m):
    return f"{m['name']} ({m['shard']}/{m['shards']})"


def minutes(job):
    if not job.get("started_at") or not job.get("completed_at"):
        return None
    a, b = (datetime.fromisoformat(job[k].replace("Z", "+00:00")) for k in ("started_at", "completed_at"))
    return (b - a).total_seconds() / 60


def judge(matrix, files, jobs):
    """(errors, lines for the summary)."""
    errs, lines = [], []
    by = {(f["key"], f["shard"], f["shards"]): f for f in files}
    job = {j["name"]: j for j in jobs}
    if not matrix:
        errs.append("the matrix is empty")
    for key in sorted({m["key"] for m in matrix}):
        mine = [m for m in matrix if m["key"] == key]
        shards = {m["shards"] for m in mine}
        if len(shards) != 1 or sorted(m["shard"] for m in mine) != list(range(1, max(shards) + 1)):
            errs.append(f"{key}: the matrix doesn't hold parts 1 to {max(shards)} once each")
        ran, whole = {}, None
        for m in mine:
            j = job.get(label(m)) or {}
            took = minutes(j)
            if j.get("conclusion") != "success":
                errs.append(f"{label(m)}: {j.get('conclusion') or 'no result'}, not passed")
            if took is None:
                errs.append(f"{label(m)}: its time is unknown")
            elif took > LIMIT_MIN:
                errs.append(f"{label(m)}: {took:.0f} minutes, over {LIMIT_MIN}: split its dearest tests or add a part")
            f = by.get((key, m["shard"], m["shards"]))
            lines.append(f"{label(m)}: {len(f['ran']) if f else 'no list of'} tests, {'?' if took is None else round(took)} min")
            if f is None:
                errs.append(f"{label(m)}: left no list of the tests it ran (cut, cancelled, or its tests never started)")
                continue
            if whole is None:
                whole = f["whole"]
            elif whole != f["whole"]:
                errs.append(f"{label(m)}: its whole test list is not the one of the part before it")
            for n in f["ran"]:
                ran.setdefault(n, []).append(m["shard"])
        whole = set(whole or [])
        if not whole:
            errs.append(f"{key}: no test list at all")
        for what, names in (("ran in no part", whole - set(ran)), ("ran but not in the list", set(ran) - whole),
                            ("ran more than once", {n for n, s in ran.items() if len(s) > 1})):
            if names:
                errs.append(f"{key}: {len(names)} test(s) {what}: {', '.join(sorted(names)[:8])}{' ...' if len(names) > 8 else ''}")
        lines.append(f"{key}: {len(whole)} tests in the list, {len(set(ran) & whole)} of them ran in {len(mine)} part(s)")
    return errs, lines


def jobs_of(repo, run_id):
    out = subprocess.run(["gh", "api", "--paginate", f"repos/{repo}/actions/runs/{run_id}/jobs?per_page=100", "--jq", ".jobs[]"],
                         capture_output=True, text=True, check=True).stdout
    return [json.loads(line) for line in out.splitlines() if line.strip()]


def check(folder):
    files = []
    for p in sorted(glob.glob(os.path.join(folder, "**", "*.json"), recursive=True)):
        with open(p, encoding="utf-8") as f:
            files.append(json.load(f))
    errs, lines = judge(json.loads(os.environ["MATRIX"])["include"], files, jobs_of(os.environ["REPO"], os.environ["RUN_ID"]))
    print("\n".join(lines))
    for e in errs:
        print(f"::error::{e}")
    return 1 if errs else 0


def self_test():
    matrix = [{"name": "Windows", "key": "windows", "shard": k, "shards": 2} for k in (1, 2)] + [{"name": "macOS", "key": "macos", "shard": 1, "shards": 1}]
    whole = ["a", "b", "c"]

    def files():
        return [{"key": "windows", "shard": 1, "shards": 2, "ran": ["a", "c"], "whole": whole}, {"key": "windows", "shard": 2, "shards": 2, "ran": ["b"], "whole": whole},
                {"key": "macos", "shard": 1, "shards": 1, "ran": ["a"], "whole": ["a"]}]

    def jobs(end="2026-01-01T00:55:00Z", how="success"):
        out = [{"name": label(m), "conclusion": "success", "started_at": "2026-01-01T00:00:00Z", "completed_at": "2026-01-01T00:20:00Z"} for m in matrix]
        out[0].update(conclusion=how, completed_at=end)
        return out

    def red(want, m=matrix, f=None, j=None):
        errs = judge(m, files() if f is None else f, jobs() if j is None else j)[0]
        assert any(want in e for e in errs), f"wanted '{want}', got {errs}"

    assert judge(matrix, files(), jobs())[0] == [], judge(matrix, files(), jobs())[0]
    red("over 55", j=jobs(end="2026-01-01T00:56:00Z"))
    red("cancelled, not passed", j=jobs(how="cancelled"))
    red("timed_out, not passed", j=jobs(how="timed_out"))
    red("no result, not passed", j=jobs()[1:])
    red("left no list", f=files()[1:])
    red("ran in no part: a, c", f=files()[1:])
    lost, twice, other = files(), files(), files()
    lost[0]["ran"] = ["a"]
    red("1 test(s) ran in no part: c", f=lost)
    twice[1]["ran"] = ["a", "b"]
    red("ran more than once: a", f=twice)
    other[1]["whole"] = ["a", "b", "c", "d"]
    red("not the one of the part before", f=other)
    red("doesn't hold parts 1 to 2", m=matrix[1:])
    red("the matrix is empty", m=[])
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
    for a in ("--shard", "--shards"):
        w.add_argument(a, type=int, required=True)
    sub.add_parser("check").add_argument("folder")
    a = ap.parse_args(argv[:at])
    if a.cmd == "check":
        return check(a.folder)
    d = {"key": a.key, "shard": a.shard, "shards": a.shards, "ran": run_names(a.junit), "whole": whole_list(a.build, argv[at + 1:])}
    with open(a.out, "w", encoding="utf-8") as f:
        json.dump(d, f)
    print(f"{len(d['ran'])} of {len(d['whole'])} tests ran in part {a.shard} of {a.shards}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
