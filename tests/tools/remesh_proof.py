#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs sf_remesh_proof over a list of cases, one process each, and makes the tables.

  remesh_proof.py run BIN OUT CASES    CASES (also the SF_REMESH_PROOF variable): sets split by "/", each
                                       MODELS:TRIS:METHODS:TARGETS[:RUNS[:OPTIONS]] with commas inside a field, e.g.
                                       head,bust:2m:today:25k,1m or cloth:10m:today,layered:1m:3:view+obj
                                       OPTIONS: view (pictures of today and layered), save (keep the results), obj.
                                       MODELS "sweep" and "proof" are the lists below.
  remesh_proof.py table OUT/rows.txt   Markdown: every case, then a verdict per model where both methods ran

Results are appended to OUT/rows.txt as they finish; a case that is already there is skipped, so a stopped run goes on
where it was. Only the first run of a case is measured (the result's hash says whether the others were the same mesh).
Meshes are big: a sculpt is deleted after its cases, a result after its pictures (unless saved), and the run stops with exit
code 3 while the disk (on WSL also the Windows disk under it) has less than SF_REMESH_PROOF_DISK_GB free (60).
Every row has the machine's load before and after: a time taken beside other work says so.
"""
import os
import shutil
import statistics
import subprocess
import sys

SWEEP = ["head-sym", "head", "body", "bust", "bumpy", "groove", "cloth", "hard"]
PROOF = ["cloth", "teeth", "grooves", "pits", "open", "horns", "hand", "ear", "shells", "creature", "body"]
LIMIT = 900  # seconds; past that the run is cancelled and the row says so


def number(text):
    text = text.lower()
    scale = {"k": 1000, "m": 1000000}.get(text[-1])
    return int(float(text[:-1]) * scale) if scale else int(text)


def load():
    try:
        return "%.1f" % os.getloadavg()[0]
    except OSError:
        return "?"


def disk_free_gb(out):
    return min(shutil.disk_usage(p).free / 1e9 for p in (out, "/mnt/c") if os.path.exists(p))


def rows(path):
    out = []
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                if line.startswith("ROW "):
                    out.append(dict(w.split("=", 1) for w in line.split()[1:] if "=" in w))
    return out


def run(binary, out, cases):
    os.makedirs(out, exist_ok=True)
    table = os.path.join(out, "rows.txt")
    done = {(r["model"], r["size"], r["method"], r["target"], r["run"]) for r in rows(table)}
    code = 0
    for case in cases.split("/"):
        f = case.split(":")
        models = {"sweep": SWEEP, "proof": PROOF}.get(f[0], f[0].split(","))
        methods, targets = f[2].split(","), f[3].split(",")
        runs = int(f[4]) if len(f) > 4 and f[4] else 1
        options = f[5].split("+") if len(f) > 5 else []
        for model in models:
            for size in f[1].split(","):
                todo = [(r, m, t) for t in targets for r in range(runs) for m in methods
                        if (model, size, m, str(number(t)), str(r)) not in done]
                kept = {m: os.path.join(out, "%s-%s-%s-%s.mesh" % (model, size, m, targets[-1])) for m in ("today", "layered")}
                wants_view = "view" in options and not os.path.exists(os.path.join(out, "shots", "%s-%s-%s-whole-sculpt.png" % (model, size, targets[-1])))
                if not todo and not wants_view:
                    continue
                free = disk_free_gb(out)
                if free < float(os.environ.get("SF_REMESH_PROOF_DISK_GB", "60")):
                    print("STOPPED: %.0f GB free on the disk" % free, flush=True)
                    return 3
                source = os.path.join(out, "%s-%s.mesh" % (model, size))
                made = subprocess.run([binary, "make", model, str(number(size)), source], stdout=subprocess.PIPE, text=True, check=False)
                print(made.stdout.strip(), flush=True)
                if made.returncode != 0:
                    print("FAILED to make %s %s" % (model, size), flush=True)
                    code = 1
                    continue
                for r, method, target in todo:
                    args = [binary, "run", model, source, method, str(number(target)), "--limit", str(LIMIT)]
                    if r > 0:
                        args.append("--no-measure")
                    elif target == targets[-1] and {"save", "view", "obj"} & set(options):
                        args += ["--save", kept[method]]
                    before = load()
                    with open(os.path.join(out, "log.txt"), "a", encoding="utf-8") as log:
                        log.write("== %s %s %s %s run %d\n" % (model, size, method, target, r))
                        log.flush()
                        p = subprocess.run(args, stdout=subprocess.PIPE, stderr=log, text=True, check=False)
                    line = next((x for x in p.stdout.splitlines() if x.startswith("ROW ")), None)
                    if line is None:  # (it died: that is a result too)
                        line = "ROW model=%s in=0 method=%s target=%d ok=0 s=0 error=exit_%d" % (model, method, number(target), p.returncode)
                    line += " size=%s run=%d load=%s/%s" % (size, r, before, load())
                    with open(table, "a", encoding="utf-8") as t:
                        t.write(line + "\n")
                    print(line, flush=True)
                if wants_view:
                    shots = os.path.join(out, "shots")
                    os.makedirs(shots, exist_ok=True)
                    files = [kept[m] if os.path.exists(kept[m]) else "-" for m in ("today", "layered")]
                    subprocess.run([binary, "view", model, source] + files + [os.path.join(shots, "%s-%s-%s" % (model, size, targets[-1]))], check=False)
                if "obj" in options:
                    for m in ("today", "layered"):
                        if os.path.exists(kept[m]):
                            subprocess.run([binary, "obj", kept[m], kept[m][:-5] + ".obj"], check=False)
                for path in [source] + ([] if "save" in options else list(kept.values())):
                    if os.path.exists(path):
                        os.remove(path)
    return code


def value(r, key):
    try:
        return float(r[key])
    except (KeyError, ValueError):
        return float("nan")


# What must not be there at all, and what may be a little worse without a reader caring: (key, slack as a factor, floor).
DEFECTS = ["new_open", "lost_open", "nm_e", "nm_v", "flipped", "noarea"]
QUALITY = [("to_999", 1.1, 0.005), ("to_max", 1.1, 0.02), ("from_max", 1.1, 0.02), ("angle", 1.05, 0.2), ("angle99", 1.05, 1.0),
           ("poles", 1.05, 10), ("concave", 1.05, 5), ("stretched", 1.05, 5), ("selfx", 1.05, 5)]


def shape(r):
    """How many shells, openings and handles are off against the sculpt."""
    return abs(value(r, "shells") - value(r, "shells_in")) + abs(value(r, "loops") - value(r, "loops_in")) + abs(value(r, "euler") - value(r, "euler_in"))


def verdict(a, b):
    """Layered (b) against today (a). Worse on any defect or measure = worse, whatever else got better; the reasons are listed."""
    if a["ok"] != "1" or b["ok"] != "1":
        return ("same" if a["ok"] == b["ok"] else "better" if b["ok"] == "1" else "worse"), ["today %s, layered %s" % tuple(r.get("error", "done") for r in (a, b))]
    worse, better = [], []
    pairs = [(k, value(a, k), value(b, k), 1.0, 0) for k in DEFECTS] + [("form", shape(a), shape(b), 1.0, 0)]
    pairs += [(k, value(a, k), value(b, k), s, f) for k, s, f in QUALITY]
    for key, x, y, slack, floor in pairs:
        text = "%s %g -> %g" % (key, x, y)
        if y > x * slack + floor:
            worse.append(text)
        elif x > y * slack + floor:
            better.append(text)
    return ("worse" if worse else "better" if better else "same"), ["worse: " + ", ".join(worse)] * bool(worse) + ["better: " + ", ".join(better)] * bool(better)


def table(path):
    cases = {}
    for r in rows(path):
        cases.setdefault((r["model"], r["size"], int(r["target"]), r["method"]), []).append(r)
    print("| Model | Input | Target | Method | s (min-max, runs) | Peak MB | Quads | Tris | New open | Lost open | NM e/v | Flipped | No area | "
          "Shells | Loops | Euler | Legacy | To sculpt max / 99.9 % / in quads | From max | Angle / p99 | Poles | Concave | Stretched | Self-x | Load |")
    print("|" + "---|" * 25)
    for (model, size, target, method), rs in sorted(cases.items()):
        a = next((r for r in rs if r["run"] == "0"), rs[0])
        s = [value(r, "s") for r in rs]
        loads = [float(x) for r in rs for x in r["load"].split("/") if x != "?"]
        g = lambda k: a.get(k, "")
        name = method if len({r.get("hash") for r in rs}) == 1 else method + " (runs differ)"
        if g("ok") != "1":
            print("| %s | %s | %d | %s | %.0f | %s | %s |" % (model, size, target, name, s[0], g("peak"), g("error")) + " |" * 18)
            continue
        print("| %s | %s | %d | %s | %.1f (%.1f-%.1f, %d) | %s | %s | %s | %s | %s | %s/%s | %s | %s | %s of %s | %s of %s | %s of %s | %s | %s / %s / %s | %s | %s / %s | %s | %s | %s | %s | %s |" % (
            model, g("in"), target, name, statistics.median(s), min(s), max(s), len(s), g("peak"), g("quads"), g("tris"), g("new_open"), g("lost_open"), g("nm_e"), g("nm_v"),
            g("flipped"), g("noarea"), g("shells"), g("shells_in"), g("loops"), g("loops_in"), g("euler"), g("euler_in"), g("legacy"), g("to_max"), g("to_999"), g("to_max_q"), g("from_max"),
            g("angle"), g("angle99"), g("poles"), g("concave"), g("stretched"), g("selfx"), "%.0f-%.0f" % (min(loads), max(loads)) if loads else "?"))
    print("\n| Model | Input | Target | Layered is | Time | Why |\n|---|---|---|---|---|---|")
    for (model, size, target, method), rs in sorted(cases.items()):
        other = cases.get((model, size, target, "today"))
        if method != "layered" or not other:
            continue
        a, b = (next((r for r in x if r["run"] == "0"), x[0]) for x in (other, rs))
        what, why = verdict(a, b)
        ts = [[value(r, "s") for r in x] for x in (other, rs)]
        print("| %s | %s | %d | **%s** | %.1f -> %.1f s | %s |" % (model, size, target, what, statistics.median(ts[0]), statistics.median(ts[1]), "; ".join(why)))


if __name__ == "__main__":
    if len(sys.argv) == 5 and sys.argv[1] == "run":
        sys.exit(run(sys.argv[2], sys.argv[3], os.environ.get("SF_REMESH_PROOF") or sys.argv[4]))
    if len(sys.argv) == 3 and sys.argv[1] == "table":
        sys.exit(table(sys.argv[2]))
    sys.exit(__doc__)
