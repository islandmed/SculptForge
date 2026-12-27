#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Splits a T0 run's tests over runners by measured duration (t0.yml: one build job, N test jobs, one verdict job).

  tools/ci/shard.py plan  --build build --regex RX --out plan.json [--costs tools/ci/test_costs.json] [--target 300] [--max 8] [--inline-s 480] [--areas mesh,site]
  tools/ci/shard.py regex plan.json K          the ctest -R regex of shard K (the plan's own regex when there is one shard)
  tools/ci/shard.py costdata plan.json K FILE  FILE = build/Testing/Temporary/CTestCostData.txt: ctest starts the slowest first
  tools/ci/shard.py costs --old tools/ci/test_costs.json TIMES.tsv...   the new costs file (stdout) from run.py --times files
  tools/ci/shard.py --self-test

The tests are the ones tools/test/run.py would run for `-R RX -E ^marks$` (nightly left out, fixtures come along with -R).
Costs are seconds of one ctest entry on a CI runner with 4 tests at a time (tools/ci/test_costs.json, refreshed from the
`times.tsv` a T0 run leaves in its t0-result artifact); a test without a cost counts DEFAULT_S. The unit groups (sculptforge_tests_*) run only
the changed areas' cases (--areas, t0.sh's SF_TEST_AREA): the file's "area:NAME" entries, the seconds of all unit cases of one area, say which
part of their time that is. "area:?" = cases whose area is not known; they always count. The shard count is the
estimated total over TARGET_S x 4 slots (at most --max), and the tests go longest first onto the least loaded shard.
--inline-s S (the fast tier, tools/ci/t0.sh): when the whole set is estimated at S seconds or less on one runner (total / 4 slots),
the plan is ONE shard and says "inline": true, so the build job runs it itself (no test matrix, no verdict job).
"""
import argparse
import glob
import importlib.util
import json
import math
import os
import re
import subprocess
import sys

DEFAULT_S = 10.0   # a test nobody measured yet
SLOTS = 4          # ctest -j on a 4 vCPU runner
MAX_NAMES = 700    # per -R regex (cmsys' regex compiler has a size limit)


def load_run():
    spec = importlib.util.spec_from_file_location("sf_run", os.path.join(os.path.dirname(__file__), "..", "test", "run.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def read_costs(path):
    try:
        return {k: float(v) for k, v in json.load(open(path)).items()}
    except (OSError, ValueError):
        return {}


def split(names, costs, target_s=420.0, max_shards=8, inline_s=0.0):
    """-> (shards, estimates): the names in n lists, balanced by cost (longest first onto the least loaded).
    With inline_s: a set whose estimate on one runner (total / SLOTS) is within it is one shard (see inline_fits)."""
    cost = {n: costs.get(n, DEFAULT_S) for n in names}
    total = sum(cost.values())
    n = max(1, min(max_shards, math.ceil(total / (target_s * SLOTS)), len(names) or 1))
    n = max(n, min(max_shards, math.ceil(len(names) / MAX_NAMES)))
    if inline_fits(names, costs, inline_s):
        n = 1
    shards, load = [[] for _ in range(n)], [0.0] * n
    for name in sorted(names, key=lambda x: (-cost[x], x)):
        i = load.index(min(load))
        shards[i].append(name)
        load[i] += cost[name]
    return shards, [round(x, 1) for x in load]


def inline_fits(names, costs, inline_s):
    """True when one runner does the whole set within inline_s seconds (4 tests at a time) and one -R regex can name it."""
    if inline_s <= 0 or len(names) > MAX_NAMES:
        return False
    return sum(costs.get(n, DEFAULT_S) for n in names) / SLOTS <= inline_s


def for_areas(names, costs, areas):
    """The costs of these tests when the unit groups run only these areas' cases (areas "": every case)."""
    secs = {k[5:]: v for k, v in costs.items() if k.startswith("area:")}
    total, want = sum(secs.values()), set(areas.split(",")) | {"?"}
    if not areas or total <= 0:
        return costs
    part = sum(v for k, v in secs.items() if k in want) / total
    return {**costs, **{n: costs.get(n, DEFAULT_S) * part for n in names if n.startswith("sculptforge_tests_")}}


def sized_seconds(tests, names, costs):
    """What a shots run's size runs add, one after the other (tools/ci/t0_filter.py sized): each costs about its test."""
    spec = importlib.util.spec_from_file_location("sf_t0_filter", os.path.join(os.path.dirname(os.path.abspath(__file__)), "t0_filter.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return sum(costs.get(t["name"], DEFAULT_S) for _, t, _ in mod.sized_runs([t for t in tests if not t["disabled"]], set(names)))


def plan(a):
    run = load_run()
    # (an exclude regex joins the one -E ctest honours; the filter tier's -E, tools/ci/t0.sh)
    args = run.without_nightly(["-R", a.regex, "-E", "^marks$" + (f"|({a.exclude})" if a.exclude else "")])
    tests = run.load_tests(os.path.abspath(a.build), args)
    if tests is None:
        print("shard.py: ctest can't list the tests", file=sys.stderr)
        return 2
    names = sorted(t["name"] for t in tests if not t["disabled"])
    costs = for_areas(names, read_costs(a.costs), a.areas)
    extra = sized_seconds(tests, names, costs) if a.sized else 0
    room = max(a.inline_s - extra, 0)  # (0: never inline)
    shards, est = split(names, costs, a.target, a.max, room)
    inline = inline_fits(names, costs, room)
    # With an exclude regex every shard (one too) names its tests: shard_regex() of a lone shard would otherwise give -R without the -E.
    regex = "^(" + "|".join(re.escape(n) for n in names) + ")$" if a.exclude and len(names) <= MAX_NAMES else a.regex
    json.dump({"regex": regex, "tests": len(names), "n": len(shards), "estimate_s": est, "sized_s": extra, "inline": inline, "shards": shards},
              open(a.out, "w"), indent=1)
    print(f"shard.py: {len(names)} tests -> {len(shards)} shard(s), estimated {', '.join(str(int(x // SLOTS)) for x in est)} s each"
          + (f", size runs {int(extra)} s more" if extra else "") + (" (inline: the build job runs them)" if inline else ""))
    return 0


def shard_regex(p, k):
    if p["n"] == 1:
        return p["regex"]
    return "^(" + "|".join(re.escape(n) for n in sorted(p["shards"][k])) + ")$"


def case_areas(root):
    """{unit case: area} from tests/test_*.cpp and tests/areas.map, as tests/test_main.cpp picks them for SF_TEST_AREA"""
    spec = importlib.util.spec_from_file_location("sf_affected", os.path.join(root, "tools", "test", "affected.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    amap, out = mod.AreaMap.load(root), {}
    for f in glob.glob(os.path.join(root, "tests", "**", "test_*.cpp"), recursive=True):
        area = amap.unit_area(os.path.basename(f)[:-4]) or "?"
        for m in re.finditer(r'^\s*TEST\((\w+)\)|\baddTest\("(\w+)"', open(f, encoding="utf-8", errors="replace").read(), re.M):
            out[m.group(1) or m.group(2)] = area
    return out


def costs(a):
    """The old costs, with every test the TIMES files measured replaced by its mean over them. The files must be from runs of every test:
    the unit groups' times and the "area:" sums are those of all cases."""
    out, seen = read_costs(a.old), {}
    areas, sums = case_areas(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")), {}
    for path in a.times:
        for line in open(path):
            f = line.rstrip("\n").split("\t")
            if len(f) >= 3 and f[0].startswith("case:"):
                k = "area:" + areas.get(f[0][5:], "?")
                sums[k] = sums.get(k, 0.0) + float(f[1]) / len(a.times)
            if len(f) >= 3 and f[2] in ("pass", "flaky") and not f[0].startswith("case:"):  # (case: lines are single TEST cases inside a unit shard)
                try:
                    seen.setdefault(f[0], []).append(float(f[1]))
                except ValueError:
                    pass
    out.update({n: round(sum(v) / len(v), 1) for n, v in seen.items()})
    out.update({k: round(v, 1) for k, v in sums.items()})
    print(json.dumps(dict(sorted(out.items())), indent=0))
    return 0


def max_jobs_test(script=os.path.join(os.path.dirname(os.path.abspath(__file__)), "t0.sh")):
    """tools/ci/t0.sh's own lines that say on how many runners the tests may run, for every kind of T0"""
    m = re.search(r"^  full=false;.*?^  maxs=.*?^  fi$", open(script, encoding="utf-8").read(), re.M | re.S)
    assert m, "t0.sh: the lines from full=false to maxs are not where this test looks"
    for want, why, regex, areas, tier, forced, ref, env in (
            (8, "every test picked, no [t0 full]", ".", "", "ready", "false", "t0/x", ""),
            (8, "[t0 full]", ".", "", "ready", "true", "t0/x", ""),
            (8, "a release batch", "a|b", "", "ready", "false", "t0/release/1", ""),
            (3, "a partial set", "a|b", "", "ready", "false", "t0/x", ""),
            (3, "every entry, but only some areas' unit cases", ".", "mesh", "ready", "false", "t0/x", ""),
            (3, "a push smoke", ".", "", "push", "false", "t0/push/x", ""),
            (4, "a filter run", ".", "", "filter", "false", "t0/filter/x", ""),
            (1, "SF_T0_MAX_SHARDS wins over every test", ".", "", "ready", "false", "t0/x", "1"),
            (2, "SF_T0_MAX_SHARDS wins over [t0 full]", ".", "", "ready", "true", "t0/x", "2")):
        got = subprocess.run(["bash", "-c", m.group(0) + '\necho "$maxs"'], capture_output=True, text=True, env={
            "PATH": os.environ.get("PATH", ""), "regex": regex, "unit_areas": areas, "tier": tier, "forced_full": forced,
            "GITHUB_REF_NAME": ref, "SF_T0_MAX_SHARDS": env}).stdout.strip()
        assert got == str(want), f"{why}: at most {want} test jobs, t0.sh says {got or 'nothing'}"


def self_test():
    names = [f"t{i}" for i in range(40)]
    c = {"t0": 600, "t1": 300, "t2": 300}
    shards, est = split(names, c, target_s=100, max_shards=4)
    assert sorted(sum(shards, [])) == sorted(names) and len(shards) == 4, shards
    assert max(est) - min(est) <= 600, est   # the 600 s test alone is a shard's longest piece
    assert split(names[:5], {}, 420, 8)[0] == [sorted(names[:5])], "few tests: one shard"
    assert len(split([f"x{i}" for i in range(1500)], {}, 1e9, 8)[0]) == 3, "name cap per regex"
    # inline (the fast tier): a set of at most inline_s on one runner is one shard, a longer one keeps its shards
    big = {f"t{i}": 100 for i in range(40)}                       # 4000 s / 4 slots = 1000 s on one runner
    assert not inline_fits(list(big), big, 480) and len(split(list(big), big, 240, 3, 480)[0]) == 3
    assert inline_fits(list(big), big, 1000) and len(split(list(big), big, 60, 8, 1000)[0]) == 1, "fits: one shard, whatever the target"
    assert not inline_fits(list(big), big, 0), "inline off"
    assert not inline_fits([f"x{i}" for i in range(MAX_NAMES + 1)], {}, 1e9), "one regex can't name more than MAX_NAMES"
    # the unit groups cost what the changed areas' cases take, every other test its own time
    g = {"sculptforge_tests_0of2": 400, "sculptforge_tests_1of2": 200, "ui_a": 50, "area:mesh": 300, "area:sculpt": 240, "area:site": 0, "area:?": 60}
    n = ["sculptforge_tests_0of2", "sculptforge_tests_1of2", "ui_a"]
    est = lambda areas: [round(for_areas(n, g, areas)[x], 6) for x in n]
    assert est("") == [400, 200, 50], "every case: the full times"
    assert est("mesh") == [240, 120, 50], "one area: its share and the unknown cases'"
    assert est("site") == [40, 20, 50], "an area without unit time: the unknown cases only"
    assert est("mesh,sculpt,site") == [400, 200, 50], "all areas: the full times"
    assert [for_areas(n, {k: v for k, v in g.items() if "area:" not in k}, "site")[x] for x in n] == [400, 200, 50], "no area sums: the full times"
    assert inline_fits(n, for_areas(n, g, "site"), 60) and not inline_fits(n, for_areas(n, g, ""), 60), "the same tests: inline for one area only"
    known = case_areas(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    assert len(known) > 1000 and "mesh" in known.values() and "sculpt" in known.values(), "unit cases found in tests/"
    p = {"regex": "a|b", "n": 1, "shards": [["a", "b"]]}
    assert shard_regex(p, 0) == "a|b"
    p = {"regex": ".", "n": 2, "shards": [["a.b", "c"], ["d"]]}
    assert shard_regex(p, 0) == r"^(a\.b|c)$" and shard_regex(p, 1) == "^(d)$"
    ui = [{"name": "ui_a", "disabled": False, "command": ["app", "--ui-test", "a.sfui"]},
          {"name": "ui_b", "disabled": False, "command": ["app", "--ui-test", "b.sfui", "--size", "1440x900"]}]
    assert sized_seconds(ui, ["ui_a", "ui_b"], {"ui_a": 100, "ui_b": 100}) == 200, "one test without --size runs at both sizes"
    if os.name != "nt":
        max_jobs_test()
    print("shard.py self-test ok")
    return 0


def main():
    if "--self-test" in sys.argv:
        return self_test()
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("plan")
    p.add_argument("--build", default="build")
    p.add_argument("--regex", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--costs", default=os.path.join(os.path.dirname(__file__), "test_costs.json"))
    p.add_argument("--target", type=float, default=240.0)
    p.add_argument("--max", type=int, default=8)
    p.add_argument("--inline-s", type=float, default=0.0)
    p.add_argument("--exclude", default="")
    p.add_argument("--areas", default="")
    p.add_argument("--sized", action="store_true")
    p = sub.add_parser("regex")
    p.add_argument("plan")
    p.add_argument("k", type=int)
    p = sub.add_parser("costdata")
    p.add_argument("plan")
    p.add_argument("k", type=int)
    p.add_argument("file")
    p.add_argument("--costs", default=os.path.join(os.path.dirname(__file__), "test_costs.json"))
    p = sub.add_parser("costs")
    p.add_argument("--old", default=os.path.join(os.path.dirname(__file__), "test_costs.json"))
    p.add_argument("times", nargs="*")
    a = ap.parse_args()
    if a.cmd == "plan":
        return plan(a)
    if a.cmd == "costs":
        return costs(a)
    pl = json.load(open(a.plan))
    if a.cmd == "regex":
        print(shard_regex(pl, a.k))
        return 0
    c = read_costs(a.costs)  # CTestCostData.txt: "name runs cost", then "---": ctest orders the longest first with it
    os.makedirs(os.path.dirname(a.file), exist_ok=True)
    with open(a.file, "w") as f:
        for n in pl["shards"][a.k]:
            f.write(f"{n} 1 {c.get(n, DEFAULT_S)}\n")
        f.write("---\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
