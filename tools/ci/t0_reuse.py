#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The stage reuses the Linux x86_64 test shards of a green full T0 on the identical tree (.github/workflows/ci.yml, job Changes).

  tools/ci/t0_reuse.py                 (ci.yml, step t0): reads MATRIX (ci.yml's build matrix, a JSON list), REPO, GH_TOKEN and
                                       the checked-out commit's tree; writes `matrix` ({"include": [...]}), `t0_run` and
                                       `t0_skipped` to $GITHUB_OUTPUT and a ::notice:: line (merge-queue.sh prints it in the stage output)
  tools/ci/t0_reuse.py --self-test

ci.yml's Linux x86_64 shards run the whole suite on the CPU (Mesa llvmpipe), which a full T0 (t0.yml, `[t0 full]` or a
change that picks everything) already ran on the same build. A shard job is dropped from the matrix only when ALL of this holds:
  - the commit's TREE hash (not the commit: a squash, a merge or a reworded subject has another hash) equals the tree of the
    head commit of a t0.yml run of this repository on a t0/<branch> ref (never t0/push/..., the per-push smoke tier, nor t0/filter/... or t0/guide/..., targeted test runs);
  - that run is recent (T0 artifacts live 7 days; MAX_AGE_H), completed, and its artifact t0-result says result green,
    full true (every test: regex ".", no unit-case areas), a tier other than push, and a sha equal to the run's own head;
  - the caller is a full dispatch (workflow_dispatch with full=true: the merge queue's staging batch, never a push or a pull
    request), which ci.yml's step condition enforces and tools/release/check_workflows.py checks.
Any difference, even one byte of one file, finds no such run and the whole matrix runs. Only the jobs of REUSABLE keys are
ever dropped: ARM64, macOS, Windows, the VFX legs, sanitizers and packaging are not T0's, whatever it ran.
"""
import io
import json
import os
import subprocess
import sys
import zipfile
from datetime import datetime, timedelta, timezone

REUSABLE = {"linux-x86_64"}   # the matrix `key`s whose jobs a full T0 covers
MAX_AGE_H = 72                # a t0-result artifact is kept 7 days; a stage uses a T0 of this batch, not last week's


def gh_api(path, binary=False):
    p = subprocess.run(["gh", "api", path], capture_output=True)
    if p.returncode != 0:
        raise RuntimeError(f"gh api {path}: {p.stderr.decode(errors='replace').strip()[:200]}")
    return p.stdout if binary else json.loads(p.stdout)


def ts(s):
    return datetime.fromisoformat(s.replace("Z", "+00:00"))


def candidates(runs, repo, tree, now):
    """The finished T0 runs of this repository on t0/<branch> (not t0/push/) whose head commit has this tree, newest first."""
    out = []
    for r in runs:
        branch = r.get("head_branch") or ""
        if (r.get("path") != ".github/workflows/t0.yml" or r.get("event") != "push" or r.get("status") != "completed"
                or not branch.startswith("t0/") or branch.startswith(("t0/push/", "t0/filter/", "t0/guide/"))
                or (r.get("head_repository") or {}).get("full_name") != repo
                or (r.get("head_commit") or {}).get("tree_id") != tree
                or now - ts(r["created_at"]) > timedelta(hours=MAX_AGE_H)):
            continue
        out.append(r)
    return sorted(out, key=lambda r: r["created_at"], reverse=True)


def covers(result, run):
    """Why the t0-result of `run` does not stand for a whole suite (None when it does)."""
    if result.get("result") != "green":
        return f"result {result.get('result')}"
    if result.get("full") is not True:
        return "not a full run (only the tests the change could break)"
    if result.get("tier") in ("push", "filter", "guide"):
        return f"{result['tier']} tier"
    if result.get("sha") != run.get("head_sha"):
        return "the artifact is not this run's"
    return None


def find(repo, tree, now, api=None):
    """(run, None) for the newest T0 run whose green full result covers the tree, else (None, why)."""
    api = api or gh_api
    runs = api(f"repos/{repo}/actions/workflows/t0.yml/runs?event=push&status=completed&per_page=100").get("workflow_runs", [])
    cands = candidates(runs, repo, tree, now)
    if not cands:
        return None, "no finished T0 run on a t0/ ref has this tree"
    why = []
    for r in cands:
        arts = api(f"repos/{repo}/actions/runs/{r['id']}/artifacts?name=t0-result").get("artifacts", [])
        arts = [a for a in arts if a.get("name") == "t0-result" and not a.get("expired")]
        if not arts:
            why.append(f"run {r['id']}: no t0-result artifact (expired or never made)")
            continue
        try:
            z = zipfile.ZipFile(io.BytesIO(api(f"repos/{repo}/actions/artifacts/{arts[0]['id']}/zip", binary=True)))
            result = json.loads(z.read("result.json"))
        except (RuntimeError, OSError, KeyError, ValueError, zipfile.BadZipFile) as e:
            why.append(f"run {r['id']}: t0-result unreadable ({e})")
            continue
        bad = covers(result, r)
        if bad is None:
            return r, None
        why.append(f"run {r['id']}: {bad}")
    return None, "; ".join(why)


def plan(matrix, run, tree):
    """(kept entries, skipped job names). Nothing is dropped without a run."""
    if run is None:
        return list(matrix), []
    kept = [m for m in matrix if m.get("key") not in REUSABLE]
    skipped = [f"{m['name']} ({m['shard']}/{m['shards']})" for m in matrix if m.get("key") in REUSABLE]
    return kept, skipped


def main(now=None):
    # `now`: the self-test's fixed clock (its fake runs are dated against it); the workflow passes nothing and the real clock is read.
    now = now or datetime.now(timezone.utc)
    repo, matrix = os.environ["REPO"], json.loads(os.environ["MATRIX"])
    tree = subprocess.run(["git", "rev-parse", "HEAD^{tree}"], capture_output=True, text=True, check=True).stdout.strip()
    try:
        run, why = find(repo, tree, now)
    except Exception as e:  # noqa: BLE001 (a lookup that fails is no evidence: everything runs)
        run, why = None, f"lookup failed: {e}"
    kept, skipped = plan(matrix, run, tree)
    if run is not None:
        print(f"::notice::reused T0 {run['id']} for tree {tree}: shards {', '.join(skipped)} skipped "
              f"(full green T0 of {run['head_branch']} @ {run['head_sha'][:8]}, https://github.com/{repo}/actions/runs/{run['id']})")
    else:
        print(f"::notice::no T0 reused for tree {tree}: every job runs ({why})")
    out = os.environ.get("GITHUB_OUTPUT")
    lines = [f"matrix={json.dumps({'include': kept}, separators=(',', ':'))}", f"t0_run={run['id'] if run else ''}",
             f"t0_skipped={', '.join(skipped)}"]
    if out:
        with open(out, "a") as f:
            f.write("\n".join(lines) + "\n")
    else:
        print("\n".join(lines))
    return 0


def self_test():
    repo, tree, other = "o/r", "t" * 40, "u" * 40
    now = datetime(2026, 12, 12, 12, 0, tzinfo=timezone.utc)
    matrix = [{"name": "Linux x86_64", "key": "linux-x86_64", "shard": 1, "shards": 4}, {"name": "Linux x86_64", "key": "linux-x86_64", "shard": 2, "shards": 4},
              {"name": "Linux x86_64", "key": "linux-x86_64", "shard": 3, "shards": 4}, {"name": "Linux x86_64", "key": "linux-x86_64", "shard": 4, "shards": 4},
              {"name": "Linux ARM64", "key": "linux-arm64", "shard": 1, "shards": 2}, {"name": "macOS", "key": "macos", "shard": 1, "shards": 1},
              {"name": "Windows", "key": "windows", "shard": 1, "shards": 4}]

    def run(id=1, branch="t0/release/0.17.0", tree_id=tree, age_h=2, **kw):
        r = {"id": id, "path": ".github/workflows/t0.yml", "event": "push", "status": "completed", "head_branch": branch, "head_sha": "a" * 40,
             "head_repository": {"full_name": repo}, "head_commit": {"tree_id": tree_id},
             "created_at": (now - timedelta(hours=age_h)).strftime("%Y-%m-%dT%H:%M:%SZ")}
        r.update(kw)
        return r

    def result(**kw):
        r = {"result": "green", "full": True, "tier": "ready", "sha": "a" * 40}
        r.update(kw)
        return r

    def fake(runs, results, expired=()):
        calls = []

        def api(path, binary=False):
            calls.append(path)
            if "/workflows/t0.yml/runs" in path:
                return {"workflow_runs": runs}
            if path.endswith("/artifacts?name=t0-result"):
                rid = int(path.split("/runs/")[1].split("/")[0])
                return {"artifacts": [{"id": rid * 10, "name": "t0-result", "expired": rid in expired}] if rid in results else []}
            if path.endswith("/zip"):
                buf = io.BytesIO()
                with zipfile.ZipFile(buf, "w") as z:
                    z.writestr("result.json", json.dumps(results[int(path.split("/artifacts/")[1].split("/")[0]) // 10]))
                return buf.getvalue()
            raise RuntimeError("unexpected " + path)
        api.calls = calls
        return api

    def got(runs, results, tr=tree, expired=()):
        r, why = find(repo, tr, now, fake(runs, results, expired))
        return (r["id"] if r else None), why

    # reuse: the tree equals a green full T0's
    assert got([run()], {1: result()})[0] == 1
    kept, skipped = plan(matrix, run(), tree)
    assert [m["key"] for m in kept] == ["linux-arm64", "macos", "windows"], kept
    assert skipped == ["Linux x86_64 (1/4)", "Linux x86_64 (2/4)", "Linux x86_64 (3/4)", "Linux x86_64 (4/4)"], skipped
    # one byte different: a different tree finds nothing and the whole matrix stays
    rid, why = got([run()], {1: result()}, tr=other)
    assert rid is None and "no finished T0 run" in why, why
    assert plan(matrix, None, other) == (matrix, []), "no run: nothing dropped"
    # a run is no proof when it is not green, not full, push tier, another sha, old, expired, foreign, another ref kind
    for label, runs, results, expired in (
            ("red", [run()], {1: result(result="red")}, ()),
            ("not full", [run()], {1: result(full=False)}, ()),
            ("no full field (a T0 from before this)", [run()], {1: {"result": "green", "tier": "ready", "sha": "a" * 40}}, ()),
            ("push tier result", [run()], {1: result(tier="push")}, ()),
            ("another sha in the artifact", [run()], {1: result(sha="b" * 40)}, ()),
            ("push-tier ref", [run(branch="t0/push/fix/x")], {1: result()}, ()),
            ("filter ref (a targeted test run)", [run(branch="t0/filter/fix/x")], {1: result()}, ()),
            ("filter tier result", [run()], {1: result(tier="filter")}, ()),
            ("guide ref (the guide tier: a delta run, never a full one)", [run(branch="t0/guide/fix/x")], {1: result()}, ()),
            ("guide tier result", [run()], {1: result(tier="guide")}, ()),
            ("not a t0 ref", [run(branch="main")], {1: result()}, ()),
            ("older than the limit", [run(age_h=MAX_AGE_H + 1)], {1: result()}, ()),
            ("expired artifact", [run()], {1: result()}, (1,)),
            ("no artifact", [run()], {}, ()),
            ("foreign repository", [run(head_repository={"full_name": "evil/r"})], {1: result()}, ()),
            ("another workflow", [run(path=".github/workflows/ci.yml")], {1: result()}, ()),
            ("still running", [run(status="in_progress")], {1: result()}, ()),
            ("a pull request run", [run(event="pull_request")], {1: result()}, ())):
        assert got(runs, results, expired=expired)[0] is None, label
    # the newest covering run wins; a newer red one on the same tree does not hide an older green one
    assert got([run(id=2, age_h=1), run(id=1, age_h=3)], {1: result(), 2: result(result="red")})[0] == 1
    assert got([run(id=1, age_h=3), run(id=2, age_h=1)], {1: result(), 2: result()})[0] == 2
    # a failing lookup is no evidence
    def boom(path, binary=False):
        raise RuntimeError("HTTP 502")
    try:
        find(repo, tree, now, boom)
        raise AssertionError("a failing lookup must raise (main() then runs everything)")
    except RuntimeError:
        pass
    # only REUSABLE keys are ever dropped
    assert all(m["key"] in REUSABLE or m in plan(matrix, run(), tree)[0] for m in matrix)
    # main(): the output file and the notice
    import contextlib
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, "out")
        subprocess.run(["git", "init", "-q", d], check=True)
        subprocess.run(["git", "-C", d, "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "--allow-empty", "-m", "x"], check=True)
        tr = subprocess.run(["git", "-C", d, "rev-parse", "HEAD^{tree}"], capture_output=True, text=True, check=True).stdout.strip()
        global gh_api
        saved, cwd = gh_api, os.getcwd()
        env = dict(os.environ)
        try:
            os.chdir(d)
            os.environ.update({"REPO": repo, "MATRIX": json.dumps(matrix), "GITHUB_OUTPUT": out})
            buf = io.StringIO()
            gh_api = fake([run(tree_id=tr)], {1: result()})
            with contextlib.redirect_stdout(buf):
                assert main(now) == 0
            text = open(out).read()
            assert "reused T0 1 for tree " + tr + ": shards Linux x86_64 (1/4), Linux x86_64 (2/4), Linux x86_64 (3/4), Linux x86_64 (4/4) skipped" in buf.getvalue(), buf.getvalue()
            assert "t0_run=1" in text and '"key":"linux-x86_64"' not in text and '"key":"windows"' in text, text
            os.remove(out)
            buf = io.StringIO()
            gh_api = fake([run(tree_id=other)], {1: result()})   # the commit's tree is not the T0's
            with contextlib.redirect_stdout(buf):
                assert main(now) == 0
            text = open(out).read()
            assert "no T0 reused" in buf.getvalue() and "t0_run=\n" in text and text.count('"key":"linux-x86_64"') == 4, text
            os.remove(out)
            gh_api = boom
            with contextlib.redirect_stdout(io.StringIO()):
                assert main(now) == 0
            assert open(out).read().count('"key":"linux-x86_64"') == 4, "a lookup that fails runs everything"
            os.remove(out)
            # The self-test's dates are fixed, so it must not depend on today's date (12-15: it went red three days after it was written):
            # main(now) with the clock moved weeks on still reads only the `now` it is given, and a main() with no clock reads the real one.
            real = globals()["datetime"]

            class Later(real):
                @classmethod
                def now(cls, tz=None):
                    return now + timedelta(days=30)
            globals()["datetime"] = Later
            try:
                gh_api = fake([run(tree_id=tr)], {1: result()})
                with contextlib.redirect_stdout(buf := io.StringIO()):
                    assert main(now) == 0
                assert "reused T0 1 for tree " in buf.getvalue(), "the self-test depends on the real clock: " + buf.getvalue()
                os.remove(out)
                with contextlib.redirect_stdout(buf := io.StringIO()):
                    assert main() == 0  # (the workflow: no `now`; 30 days later the run is past MAX_AGE_H)
                assert "no T0 reused" in buf.getvalue(), buf.getvalue()
            finally:
                globals()["datetime"] = real
        finally:
            os.chdir(cwd)
            gh_api = saved
            os.environ.clear()
            os.environ.update(env)
    print("t0_reuse self-test ok")
    return 0


if __name__ == "__main__":
    sys.exit(self_test() if sys.argv[1:] == ["--self-test"] else main())
