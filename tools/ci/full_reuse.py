#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""A tree some earlier run of ci.yml already passed in FULL is not run through the full matrix again (.github/workflows/ci.yml, job Changes).

  tools/ci/full_reuse.py                 (ci.yml, step reuse): reads REPO, HEAD (the commit under test) and GH_TOKEN; writes
                                         `reused=<run id>` (empty: nothing to reuse) to $GITHUB_OUTPUT, a ::notice:: line and a step summary
  tools/ci/full_reuse.py --sha SHA [--repo OWNER/NAME]
                                         for the daily cut (scripts of the train): prints the id and URL of the newest full-green ci.yml
                                         run on SHA's tree and exits 0, or says why not and exits 1. A main sha whose own run reused a tree
                                         (its jobs are skipped) is full-green through this lookup, not through its own run.
  tools/ci/full_reuse.py --last-green    (ci.yml, step diff, a push to main): prints the newest main commit whose ci.yml run passed (REPO,
                                         GITHUB_RUN_ID); exit 1 = none or no answer, and then everything runs
  tools/ci/full_reuse.py --self-test

The rule is the same as t0.yml's tree reuse (tools/ci/t0_notes.py, t0_reuse.py): identical TREE hash, identical bytes. The step runs
only for the full matrix on a push to main or the nightly schedule, never for a pull request (a pull request builds its merge
with main, not its own tree) and never for a dispatch (the merge queue has tools/ci/t0_reuse.py). A candidate is a finished, successful
ci.yml run of this repository whose head commit has this tree, and its jobs prove that the whole matrix ran and passed:
Windows 8/8, macOS, Linux ARM64 4/4, Linux x86_64 (its shards, or its result job when a full T0 stood for them), the oldest-Linux job, both VFX Reference Platform builds and the Blender add-on.
A run that skipped them (a fast-tier pull request run, a run that itself reused another) is no candidate. Any API error finds
nothing and the whole matrix runs: a lookup that fails is no evidence.
Why: a release bump or a fast-forward merge of a branch that passed `full-ci` has the same tree as a commit whose full run is
green already; the daily cut asks for a full green on the exact tree, and this is that, without 100 job-minutes.
"""
import json
import os
import re
import subprocess
import sys

NEED = (  # (what, job-name regex, how many must have succeeded)
    ("Windows", r"^Windows \(\d+/8\)$", 8),
    ("macOS", r"^macOS \(\d+/1\)$", 1),
    ("Linux ARM64", r"^Linux ARM64 \(\d+/4\)$", 4),
    # (4 shards; or none when the staging dispatch stood on a full green T0 for them, tools/ci/t0_reuse.py: then the result job
    # `Linux x86_64` passed and every other platform job above ran. A run of the old ci.yml, e.g. 50551919300, looks like that.)
    ("Linux x86_64", r"^Linux x86_64 \(\d+/4\)$|^Linux x86_64$", 1),
    ("Oldest Linux", r"^Oldest Linux headers", 1),
    ("VFX Reference Platform", r"^VFX Reference Platform .* build \(", 2),
    ("Blender add-on", r"^Blender add-on \(", 1),
)
# (no pull_request: its run builds the merge of the head with main, not the head's own tree, so a tree match would not be the bytes
# that were tested; the full matrix of a pull request still counts once it lands as the main push or the staging dispatch)
EVENTS = {"push", "schedule", "workflow_dispatch"}
MAX_CANDIDATES = 5


def gh_api(path):
    p = subprocess.run(["gh", "api", path], capture_output=True)
    if p.returncode != 0:
        raise RuntimeError(f"gh api {path}: {p.stderr.decode(errors='replace').strip()[:200]}")
    return json.loads(p.stdout)


def is_full(jobs):
    """(True, None) when these jobs prove a whole full matrix passed, else (False, what is missing)."""
    for what, rx, need in NEED:
        got = sum(1 for j in jobs if j.get("conclusion") == "success" and re.search(rx, j.get("name", "")))
        if got < need:
            return False, f"{what}: {got} of {need} passed"
    return True, None


def matrix_errors(ci_yml):
    """Where NEED and the parts in ci.yml's build matrix don't say the same."""
    parts, errs = {}, []
    for name, k, n in re.findall(r'"name":"([^"]+)","key":"[^"]+","shard":(\d+),"shards":(\d+)', ci_yml):
        parts.setdefault(name, []).append(f"{name} ({k}/{n})")
    for name, jobs in parts.items():
        rule = [(rx, need) for what, rx, need in NEED if what == name]
        if len(rule) != 1:
            errs.append(f"{name}: {len(rule)} lines in NEED")
            continue
        rx, need = rule[0]
        errs += [f"{j}: NEED looks for {rx}" for j in jobs if not re.search(rx, j)]
        if need != len(jobs) and "|" not in rx:  # (Linux x86_64: its result job alone is proof too)
            errs.append(f"{name}: {len(jobs)} parts in ci.yml, NEED asks for {need}")
    return errs if parts else ["ci.yml: no build matrix found"]


def candidates(runs, repo, tree, this_run):
    out = [r for r in runs
           if r.get("path") == ".github/workflows/ci.yml" and r.get("status") == "completed" and r.get("conclusion") == "success"
           and r.get("event") in EVENTS and str(r.get("id")) != str(this_run)
           and (r.get("head_repository") or {}).get("full_name") == repo
           and (r.get("head_commit") or {}).get("tree_id") == tree]
    return sorted(out, key=lambda r: r.get("created_at", ""), reverse=True)[:MAX_CANDIDATES]


def find(repo, head, this_run="", api=None):
    """(run, None) for the newest full-green run on the tree of `head`, else (None, why)."""
    api = api or gh_api
    tree = api(f"repos/{repo}/commits/{head}")["commit"]["tree"]["sha"]
    runs = api(f"repos/{repo}/actions/workflows/ci.yml/runs?status=success&per_page=100").get("workflow_runs", [])
    cands = candidates(runs, repo, tree, this_run)
    if not cands:
        return None, f"no successful ci.yml run has tree {tree}", tree
    why = []
    for r in cands:
        jobs = api(f"repos/{repo}/actions/runs/{r['id']}/jobs?per_page=100").get("jobs", [])
        ok, missing = is_full(jobs)
        if ok:
            return r, None, tree
        why.append(f"run {r['id']}: {missing}")
    return None, "; ".join(why), tree


def main():
    repo, head = os.environ["REPO"], os.environ["HEAD"]
    try:
        run, why, tree = find(repo, head, os.environ.get("GITHUB_RUN_ID", ""))
    except Exception as e:  # noqa: BLE001
        run, why, tree = None, f"lookup failed: {e}", "?"
    if run is not None:
        url = f"https://github.com/{repo}/actions/runs/{run['id']}"
        line = (f"full matrix not run again: tree {tree} passed in full in run {run['id']} "
                f"({run.get('event')} on {run.get('head_branch')} @ {run['head_sha'][:8]}, {url})")
        print(f"::notice::{line}")
    else:
        line = f"full matrix runs: tree {tree} has no full-green earlier run ({why})"
        print(f"::notice::{line}")
    for target in (os.environ.get("GITHUB_OUTPUT"), ):
        if target:
            open(target, "a").write(f"reused={run['id'] if run else ''}\n")
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        open(os.environ["GITHUB_STEP_SUMMARY"], "a").write(f"- {line}\n")
    return 0


def last_green(repo, this_run="", api=None):
    """The newest main commit whose ci.yml run passed. A cancelled, replaced, red or unfinished run is none: what it left untested is then
    part of the next push's diff (12-22: a stats push replaced a landing's waiting run, tested nothing and was green)."""
    runs = (api or gh_api)(f"repos/{repo}/actions/workflows/ci.yml/runs?branch=main&status=success&per_page=50").get("workflow_runs", [])
    ok = [r for r in runs if r.get("path") == ".github/workflows/ci.yml" and r.get("conclusion") == "success" and r.get("head_branch") == "main"
          and r.get("event") in ("push", "schedule") and (r.get("head_repository") or {}).get("full_name") == repo and str(r.get("id")) != str(this_run)]
    return max(ok, key=lambda r: r["created_at"])["head_sha"] if ok else ""


def self_test():
    repo, tree = "o/r", "t" * 40
    full = [{"name": n, "conclusion": "success"} for n in
            [*(f"Windows ({k}/8)" for k in range(1, 9)), "macOS (1/1)", *(f"Linux ARM64 ({k}/4)" for k in range(1, 5)),
             *(f"Linux x86_64 ({k}/4)" for k in range(1, 5)), "Oldest Linux headers (Ubuntu 22.04, SDL, no PCH)",
             "VFX Reference Platform CY2026 build (rockylinux:8)", "VFX Reference Platform CY2027 build (rockylinux:9)", "Blender add-on (bpy 4.5)",
             "Windows", "Linux x86_64"]]  # (the two result jobs count for nothing)
    assert is_full(full) == (True, None)
    fast = [j for j in full if j["name"].startswith("Linux x86_64 (") or j["name"] == "Linux x86_64"]
    assert not is_full(fast)[0] and "Windows" in is_full(fast)[1]
    skipped = [dict(j, conclusion="skipped") if j["name"].startswith("Windows (") else j for j in full]
    assert not is_full(skipped)[0], "a skipped Windows leg is no proof"
    assert not is_full([j for j in full if "Blender" not in j["name"]])[0]
    old = [j for j in full if not j["name"].startswith("Linux x86_64 (")]  # staging run 50551919300: the x86_64 shards stood on T0
    assert is_full(old)[0], "a full run whose Linux x86_64 shards were T0's still counts"

    def run(i, t=tree, **kw):
        r = {"id": i, "path": ".github/workflows/ci.yml", "status": "completed", "conclusion": "success", "event": "push", "created_at": f"2026-12-19T0{i}:00:00Z",
             "head_repository": {"full_name": repo}, "head_commit": {"tree_id": t}, "head_sha": "a" * 40, "head_branch": "main"}
        r.update(kw)
        return r
    jobs_of = {1: fast, 2: full, 3: full, 4: full, 8: full}

    def api(path):
        if path.startswith(f"repos/{repo}/commits/"):
            return {"commit": {"tree": {"sha": tree}}}
        if "/workflows/ci.yml/runs" in path:
            return {"workflow_runs": [run(1), run(2), run(3, t="u" * 40), run(4, head_repository={"full_name": "x/fork"}), run(5, conclusion="failure"),
                                      run(6, path=".github/workflows/t0.yml"), run(7, event="release"), run(8, event="pull_request")]}
        m = re.search(r"/runs/(\d+)/jobs", path)
        return {"jobs": jobs_of[int(m.group(1))]}
    got, why, t = find(repo, "h" * 40, "", api)
    assert got and got["id"] == 2 and t == tree, (got, why)  # run 1 ran the fast tier only, 3 is another tree, 4 a fork, 5 red, 6 not ci.yml, 7 no such event, 8 a pull request (it tested a merge, not this tree)
    got, why, _ = find(repo, "h" * 40, "2", api)  # (this very run is never its own proof)
    assert got is None and "run 1" in why, why
    jobs_of[2] = skipped
    got, why, _ = find(repo, "h" * 40, "", api)
    assert got is None and "Windows" in why, why

    def green(*runs):
        return last_green(repo, "9", lambda path: {"workflow_runs": list(runs)})
    assert green(run(1, head_sha="1" * 40), run(3, head_sha="3" * 40), run(2, head_sha="2" * 40)) == "3" * 40, "the newest one"
    assert green(run(1, head_sha="1" * 40), run(2, conclusion="cancelled"), run(3, conclusion="failure"), run(4, conclusion=None), run(5, event="workflow_dispatch"),
                 run(6, head_branch="staging"), run(7, head_repository={"full_name": "x/fork"}), run(8, path=".github/workflows/t0.yml"), run(9)) == "1" * 40
    assert green(run(2, event="schedule", head_sha="2" * 40)) == "2" * 40 and green() == ""
    ci = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".github", "workflows", "ci.yml")
    with open(ci, encoding="utf-8") as f:
        text = f.read()
    ignored = re.findall(r"^    paths-ignore: (.*?)(?: #.*)?$", text, re.M)
    assert ignored == ["['website/stats/*.json']"], f"ci.yml: only the hourly numbers may start no run, not {ignored}"
    # NEED asks for the parts ci.yml's matrix has (12-29: Windows and ARM64 had got more parts, and only the release script's test saw it).
    errs = matrix_errors(text)
    assert not errs, errs
    more = text.replace('"shard":1,"shards":4', '"shard":1,"shards":5')
    assert more != text and matrix_errors(more), "a part count the rule doesn't know is told"
    assert matrix_errors(re.sub(r'\{"name":"Windows","key":"windows","shard":8,[^}]*\}', "", text)), "a missing part is told"
    print("full_reuse.py self-test ok")
    return 0


def by_sha(argv):
    sha = argv[argv.index("--sha") + 1]
    repo = argv[argv.index("--repo") + 1] if "--repo" in argv else os.environ.get("REPO") or subprocess.run(
        ["gh", "repo", "view", "--json", "nameWithOwner", "-q", ".nameWithOwner"], capture_output=True, text=True, check=True).stdout.strip()
    try:
        run, why, tree = find(repo, sha)
    except Exception as e:  # noqa: BLE001
        print(f"lookup failed: {e}")
        return 1
    if run is None:
        print(f"no full green on tree {tree} of {sha[:8]}: {why}")
        return 1
    print(f"{run['id']} https://github.com/{repo}/actions/runs/{run['id']} (tree {tree}, run of {run['head_sha'][:8]})")
    return 0


if __name__ == "__main__":
    if sys.argv[1:] == ["--self-test"]:
        sys.exit(self_test())
    if sys.argv[1:] == ["--last-green"]:
        found = last_green(os.environ["REPO"], os.environ.get("GITHUB_RUN_ID", ""))
        print(found)
        sys.exit(0 if found else 1)
    sys.exit(by_sha(sys.argv[1:]) if "--sha" in sys.argv else main())
