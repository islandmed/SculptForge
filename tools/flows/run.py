#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the scripted flow suite against a built app, no model and no Claude credits (tests/flows/README.md).

  tools/flows/run.py --binary build/sculptforge [--manifest tests/flows/ipad.tsv] [--out DIR] [--only id,id] [--jobs 2]
                     [--mode suite|baseline] [--allow-missing] [--timeout 300]
  tools/flows/run.py --self-test

A flow is a .sfui script (--ui-test) that DRIVES the app (taps, pen, text, resize) and asserts its state (expect_value ...),
never a picture. The manifest (tab separated, '#' comments) lists one flow per row:
  id  script  sizes (WxH,WxH)  env (K=V;K=V or -)  bug (what it guards: '-' = a plain guard, else the owner-found bug it catches)
`suite`: every flow at every size must pass (exit 1 with the red ones named, one line each).
`baseline`: run against an OLD binary (v0.16.9): every flow with a bug must FAIL there, which proves the flow catches the bug
(exit 1 naming each that passed). A flow that dies on a query or verb the old binary lacks is listed as unproven (it needs a binary
with the hook: the old app plus the harness). Guards are not run in this mode.
A script that is not on disk is "absent": an error in suite mode unless --allow-missing (a row can name a fix branch's flow
before it merges), skipped in baseline mode. Results: OUT/results.tsv (id size verdict seconds), one log per run in OUT.
"""
import argparse
import concurrent.futures as cf
import os
import subprocess
import sys
import tempfile
import time


def read_manifest(path):
    rows = []
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.rstrip("\n")
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        c = line.split("\t")
        if len(c) != 5:
            raise SystemExit(f"{path}:{n}: want 5 tab-separated columns (id script sizes env bug), got {len(c)}")
        fid, script, sizes, env, bug = (x.strip() for x in c)
        for s in sizes.split(","):
            w, _, h = s.partition("x")
            if not (w.isdigit() and h.isdigit()):
                raise SystemExit(f"{path}:{n}: bad size '{s}'")
        rows.append(dict(id=fid, script=script, sizes=sizes.split(","), env=env, bug=bug))
    ids = [r["id"] for r in rows]
    dup = sorted({i for i in ids if ids.count(i) > 1})
    if dup:
        raise SystemExit(f"{path}: duplicate ids {dup}")
    return rows


def run_one(binary, root, row, size, out, timeout):
    """-> (verdict, seconds, log path); verdict is pass | fail | timeout | absent."""
    script = os.path.join(root, row["script"])
    if not os.path.isfile(script):
        return "absent", 0.0, ""
    d = os.path.join(out, f"{row['id']}_{size}")
    os.makedirs(d, exist_ok=True)
    env = dict(os.environ, SDL_VIDEO_DRIVER="offscreen", SF_UI_TOPLAYER="1")  # (TOPLAYER: every step also checks the top-layer rule)
    if row["env"] != "-":
        for kv in row["env"].split(";"):
            k, _, v = kv.partition("=")
            env[k] = v
    log = os.path.join(d, "run.log")
    t0 = time.time()
    try:
        with open(log, "w") as lf:
            p = subprocess.run([binary, "--ui-test", script, "--size", size, "--ui-out", d], env=env, stdout=lf,
                               stderr=subprocess.STDOUT, timeout=timeout, cwd=d)
        verdict = "pass" if p.returncode == 0 else "fail"
        if verdict == "fail" and no_hook(log):
            verdict = "nohook"
    except subprocess.TimeoutExpired:
        verdict = "timeout"
    return verdict, time.time() - t0, log


def no_hook(log):
    """The run died on a query, verb or command this binary does not have (a flow of a fix branch run on the old app): it proves nothing."""
    try:
        text = open(log, errors="replace").read()
    except OSError:
        return False
    return "unknown value '" in text or "Unknown command:" in text or "unknown step" in text or "unknown verb" in text


def last_fail(log):
    try:
        lines = [l.strip() for l in open(log, errors="replace") if "FAIL" in l]
    except OSError:
        return ""
    return lines[0][:200] if lines else ""


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--binary")
    ap.add_argument("--manifest", default=None)
    ap.add_argument("--out", default=None)
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--mode", choices=("suite", "baseline"), default="suite")
    ap.add_argument("--allow-missing", action="store_true")
    ap.add_argument("--timeout", type=int, default=300)
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args(argv)
    if a.self_test:
        return self_test()
    if not a.binary:
        ap.error("--binary is required")
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    manifest = a.manifest or os.path.join(root, "tests", "flows", "ipad.tsv")
    out = a.out or tempfile.mkdtemp(prefix="flows-", dir=os.path.join(root, "build-flows") if os.path.isdir(os.path.join(root, "build-flows")) else None)
    os.makedirs(out, exist_ok=True)
    rows = read_manifest(manifest)
    only = {x for x in a.only.split(",") if x}
    if only:
        unknown = only - {r["id"] for r in rows}
        if unknown:
            raise SystemExit(f"unknown flow ids: {sorted(unknown)}")
        rows = [r for r in rows if r["id"] in only]
    if a.mode == "baseline":
        rows = [r for r in rows if r["bug"] != "-"]
    jobs = [(r, s) for r in rows for s in r["sizes"]]
    binary = os.path.abspath(a.binary)
    results = {}
    with cf.ThreadPoolExecutor(max_workers=max(1, a.jobs)) as ex:
        futs = {ex.submit(run_one, binary, root, r, s, out, a.timeout): (r, s) for r, s in jobs}
        for f in cf.as_completed(futs):
            r, s = futs[f]
            results[(r["id"], s)] = f.result()
    bad, unproven = [], []
    with open(os.path.join(out, "results.tsv"), "w") as tsv:
        for r, s in jobs:
            verdict, secs, log = results[(r["id"], s)]
            tsv.write(f"{r['id']}\t{s}\t{verdict}\t{secs:.0f}\n")
            if a.mode == "suite":
                if verdict == "absent" and not a.allow_missing:
                    bad.append(f"{r['id']} {s}: absent ({r['script']})")
                elif verdict in ("fail", "timeout"):
                    bad.append(f"{r['id']} {s}: {verdict}  {last_fail(log)}")
            else:
                if verdict == "nohook":
                    unproven.append(f"{r['id']} {s}: needs a query/verb this binary lacks (not proven here)")
                elif verdict == "pass":
                    bad.append(f"{r['id']} {s}: PASSED on this binary but guards '{r['bug']}': the flow misses the bug")
                elif verdict == "timeout":
                    bad.append(f"{r['id']} {s}: timeout (a hang is not a clean fail)")
    ran = sum(1 for v in results.values() if v[0] != "absent")
    print(f"flows {a.mode}: {ran} runs, {len(bad)} bad, results in {out}/results.tsv")
    for b in bad:
        print("  " + b)
    for u in unproven:
        print("  unproven: " + u)
    return 1 if bad else 0


def self_test():
    with tempfile.TemporaryDirectory() as d:
        m = os.path.join(d, "m.tsv")
        open(m, "w").write("# c\nok\ta.sfui\t100x100,200x200\t-\t-\nbug\tb.sfui\t100x100\tX=1;Y=2\tthe bug\n")
        rows = read_manifest(m)
        assert [r["id"] for r in rows] == ["ok", "bug"] and rows[1]["env"] == "X=1;Y=2" and rows[0]["sizes"] == ["100x100", "200x200"]
        open(m, "w").write("a\tb\tc\n")
        try:
            read_manifest(m)
            raise AssertionError("short row accepted")
        except SystemExit:
            pass
        fake = os.path.join(d, "app.sh")  # a fake app: exit code = 1 when the script contains BAD
        open(fake, "w").write('#!/bin/sh\ngrep -q BAD "$2" && { echo "FAIL expect x"; exit 1; }\nexit 0\n')
        os.chmod(fake, 0o755)
        open(os.path.join(d, "good.sfui"), "w").write("ok\n")
        open(os.path.join(d, "bad.sfui"), "w").write("BAD\n")
        rows = dict(id="g", script="good.sfui", sizes=["1x1"], env="-", bug="-")
        assert run_one(fake, d, rows, "1x1", d, 20)[0] == "pass"
        rows["script"] = "bad.sfui"
        v, _, log = run_one(fake, d, rows, "1x1", d, 20)
        assert v == "fail" and last_fail(log).startswith("FAIL"), (v, last_fail(log))
        rows["script"] = "nope.sfui"
        assert run_one(fake, d, rows, "1x1", d, 20)[0] == "absent"
    print("flows run.py self-test ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
