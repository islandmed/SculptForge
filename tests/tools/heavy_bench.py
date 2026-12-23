#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The heavy-sculpting bench: a build against the base build, on one machine, the same dabs, runs taken in turn.

  heavy_bench.py base BIN  [--name main]            keep BIN (sf_heavy_bench) as the base and save its shapes
  heavy_bench.py judge BIN --name mylane            BIN against the base -> HOME/NAME/table.md
  heavy_bench.py app BIN --name mylane              the app itself (sculptforge), pen to picture, per tier
  heavy_bench.py replay BIN --name mylane --app ./sculptforge --file F   the live stroke against its serial replay, 1 and all threads
  heavy_bench.py night BIN --name mylane --app ./sculptforge --file F    base against itself, judge, replay, in one job (--parts noise,judge,replay,null)
Options: --file model.sfproj  --home DIR  --runs 3 (base 1)  --brush standard,clay,move,smooth  --px 25,120,240,400  --dabs 60
         --tiers full,floor,one   (base: full,one; app: floor,8gb,soft,full)
Tiers of judge: full = every thread; floor = 4 threads (the floor tier's); one = 1 thread, one run, the shape only.
Tiers of app: full = as installed; floor = SF_HW_SIMULATE=floor; 8gb = floor in 5 GB of memory without swap (an 8 GB
computer less its system and a browser); soft = floor drawn by the processor (no graphics card at all).
A median is of all dabs of all runs; beside it the lowest and highest run. Times count only from a quiet machine: each run's
busy cores before it began are kept, and a table with a busy run says so.
"""
import argparse, json, os, re, shutil, statistics, subprocess, sys, time
from pathlib import Path

QUIET = 2.0        # busy cores before a run
GATE = (16.0, 33.0)  # ms: median, p99


def busy_cores():
    def read():
        with open("/proc/stat") as f:
            v = [int(x) for x in f.readline().split()[1:9]]
        return sum(v), v[3] + v[4]
    a = read()
    time.sleep(2)
    b = read()
    return (1 - (b[1] - a[1]) / max(1, b[0] - a[0])) * os.cpu_count()


def capped(cmd, gb):
    """cmd inside a memory limit, or None where this system has no way to set one."""
    lead = ["systemd-run", "--user", "--scope", "-q", "-p", f"MemoryMax={gb}G", "-p", "MemorySwapMax=0"]
    try:
        ok = subprocess.run(lead + ["true"], capture_output=True, timeout=20).returncode == 0
    except (OSError, subprocess.TimeoutExpired):
        ok = False
    return lead + cmd if ok else None


def rows_of(text):
    head, out = None, []
    for line in text.splitlines():
        cells = line.split("\t")
        if cells[0] == "HEAD":
            head = cells[1:]
        elif cells[0] == "ROW" and head and len(cells) == len(head) + 1:
            out.append(dict(zip(head, cells[1:])))
    return out


def run_core(a, binary, label, tier, runs, extra, log):
    env = dict(os.environ)
    env.pop("SF_THREADS", None)
    if tier == "floor":
        env.update(SF_THREADS="4", SF_HW_SIMULATE="floor")
    elif tier == "one":
        env.update(SF_THREADS="1")
    cmd = [str(binary), "--label", label, "--runs", str(runs), "--brush", a.brush, "--px", a.px, "--dabs", str(a.dabs)] + extra
    cmd += ["--file", a.file] if a.file else ["--tris", str(a.tris)]
    busy = busy_cores()
    p = subprocess.run(cmd, env=env, capture_output=True, text=True)
    log.write(f"$ {' '.join(cmd)}\nexit {p.returncode}, busy cores before {busy:.1f}\n{p.stderr}\n")
    log.flush()
    rows = rows_of(p.stdout)
    want = runs * len(a.brush.split(",")) * len(a.px.split(","))
    if len(rows) != want:
        sys.exit(f"heavy bench: {label} {tier}: {len(rows)} rows of {want}, exit {p.returncode}\n{p.stderr[-2000:]}")
    for r in rows:
        r.update(tier=tier, busy=f"{busy:.2f}")
    return rows


def key(r):
    brush, px = r["case"].rsplit("-", 1)
    return ("full", "floor", "one").index(r["tier"]), ("standard", "clay", "move", "smooth").index(brush), int(px)


def f(r, name):
    return float(r[name])


def table(a, rows, base):
    out = [f"# {a.name} against {base}, {a.file or str(a.tris) + ' triangles'}", ""]
    noisy = [r for r in rows if r["tier"] != "one" and f(r, "busy") >= QUIET]
    out += [f"{a.dabs} dabs a run, {a.runs} runs of each build in turn; ms a dab on the processor (no GPU copy, no frame). Gate: median < {GATE[0]:.0f}, p99 < {GATE[1]:.0f}."]
    if noisy:
        out += ["", f"**NOT QUIET: {len(noisy)} of {len(rows)} rows began with {max(f(r, 'busy') for r in noisy):.1f} cores busy (limit {QUIET:.0f}): the times don't count, the shapes do.**"]
    out += ["", "| tier | case | threads | base median (runs) | new median (runs) | new p99 / worst | times faster | kernel / normals / BVH / pick / rest | pen-up base -> new | undo base -> new | shape | gate |",
            "|---|---|---|---|---|---|---|---|---|---|---|---|"]
    bad = 0
    for k in sorted({key(r) for r in rows}):
        mine = [r for r in rows if key(r) == k]
        old, new = ([r for r in mine if r["build"] == b] for b in ("base", "new"))
        if not new:
            continue
        differs = [r for r in new if r["shape"] != "identical"]
        undo = max(int(r["undo_pos"]) for r in new)
        shape = "identical"
        if differs:
            w = max(differs, key=lambda r: f(r, "max_radii"))
            shape = f"**{w['shape']}**"
            if w["shape"] == "DIFFERENT":
                shape += f": {w['diff_pos']} vertices, up to {f(w, 'max_radii'):.3g} radii, {w['diff_nrm']} normals up to {f(w, 'angle_deg'):.3g} deg, {w['flipped']} flipped"
        if undo:
            shape += f"; **undo leaves {undo} vertices moved**"
        bad += bool(differs or undo)
        if new[0]["tier"] == "one":
            out.append(f"| one | {new[0]['case']} | 1 | | | | | | | | {shape} | |")
            continue
        med = lambda rs, n: statistics.median(f(r, n) for r in rs)
        span = lambda rs: f"{med(rs, 'median'):.1f} ({min(f(r, 'median') for r in rs):.1f}-{max(f(r, 'median') for r in rs):.1f})"
        p99, worst = max(f(r, "p99") for r in new), max(f(r, "worst") for r in new)
        gate = "pass" if med(new, "median") < GATE[0] and p99 < GATE[1] else "no"
        # Faster only when the runs don't overlap: the slowest new run beats the fastest base run.
        sure = old and max(f(r, "median") for r in new) < min(f(r, "median") for r in old)
        slower = old and min(f(r, "median") for r in new) > max(f(r, "median") for r in old)
        ratio = f"{med(old, 'median') / max(1e-9, med(new, 'median')):.2f}" + ("" if sure else " SLOWER" if slower else " (runs overlap)") if old else "-"
        parts = " / ".join(f"{med(new, n):.1f}" for n in ("kernel", "normals", "bvh", "pick", "rest"))
        arrow = lambda n: (f"{med(old, n):.0f} -> " if old else "") + f"{med(new, n):.0f}"
        out.append(f"| {new[0]['tier']} | {new[0]['case']} | {new[0]['threads']} | {span(old) if old else '-'} | {span(new)} | {p99:.1f} / {worst:.1f} | {ratio} | {parts} | "
                   f"{arrow('pen_up')} | {arrow('undo')} | {shape} | {gate} |")
    out += ["", "Every shape is the base's, bit for bit." if not bad else f"**{bad} cases are not the base's shape.**"]
    return "\n".join(out) + "\n", bad


def judge(a, home, is_base):
    ref = home / "shapes"
    kept = home / "base" / "sf_heavy_bench"
    d = home / a.name
    d.mkdir(parents=True, exist_ok=True)
    new = d / "sf_heavy_bench"
    if is_base:
        kept.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(a.bin, kept)
        shutil.rmtree(ref, ignore_errors=True)
        ref.mkdir(parents=True)
        (home / "base" / "name").write_text(a.name)
    elif not kept.exists():
        sys.exit("heavy bench: no base here yet (heavy_bench.py base BIN)")
    if not is_base:
        shutil.copy2(a.bin, new)
    base = (home / "base" / "name").read_text()
    rows = []
    with open(d / "log.txt", "w") as log:
        if is_base:
            rows += run_core(a, kept, "new", "full", 1, ["--save", str(ref)], log)
        for tier in a.tiers.split(","):
            if tier == "one":
                rows += run_core(a, kept if is_base else new, "new", tier, 1, ["--ref", str(ref)], log)
                continue
            for k in range(a.runs):
                order = [("new", kept)] if is_base else [("base", kept), ("new", new)][:: 1 if k % 2 == 0 else -1]
                for label, binary in order:
                    rows += run_core(a, binary, label, tier, 1, ["--ref", str(ref)], log)
    if is_base:
        rows = [r for r in rows if r["shape"] != "-"]
    names = list(rows[0])
    (d / "rows.tsv").write_text("\n".join(["\t".join(names)] + ["\t".join(r[n] for n in names) for r in rows]) + "\n")
    text, bad = table(a, rows, base)
    (d / "table.md").write_text(text)
    print(text)
    return 1 if bad else 0


def app(a, home):
    d = home / a.name
    d.mkdir(parents=True, exist_ok=True)
    out = [f"# {a.name}: the app, pen to picture, {a.file}", "", "Lag = pointer sample to the frame that shows its dab. A slow build places fewer dabs: read placed / wanted first.", "",
           "| tier | stroke | runs | lag median / p99 / max | frame p99 | dabs placed / wanted | gap px median (asked) | triangles drawn | pen-up | peak RAM MB | busy cores |", "|---|---|---|---|---|---|---|---|---|---|---|"]
    for tier in a.tiers.split(","):
        env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_BENCH_HEAVY="1", SDL_VIDEO_DRIVER=os.environ.get("SDL_VIDEO_DRIVER", "offscreen"))
        if tier != "full":
            env.update(SF_HW_SIMULATE="floor", SF_GOVERNOR="0")
        if tier == "soft":
            env.update(LIBGL_ALWAYS_SOFTWARE="1", GALLIUM_DRIVER="llvmpipe")
        seen = {}
        for k in range(a.runs):
            j = d / f"app-{tier}-{k + 1}.json"
            j.unlink(missing_ok=True)
            cmd = [str(a.bin), "--benchmark-file", a.file, "--benchmark-no-video", "--benchmark-out", str(j)]
            if tier == "8gb":
                cmd = capped(cmd, 5)
                if not cmd:
                    out.append("| 8gb | not run: no memory limit can be set on this system | | | | | | | | | |")
                    break
            busy = busy_cores()
            with open(d / f"app-{tier}-{k + 1}.log", "w") as log:
                try:
                    rc = subprocess.run(cmd, env=env, stdout=log, stderr=log, timeout=2400).returncode
                except subprocess.TimeoutExpired:
                    rc = "timeout"
            if not j.exists():
                out.append(f"| {tier} | **run {k + 1} gave no result (exit {rc}): killed by the memory limit or failed, see its log** | | | | | | | | | |")
                continue
            r = json.loads(j.read_text())["runs"][0]
            for ph in r.get("phases", []):
                seen.setdefault(ph["name"], []).append((ph, r, busy))
        for name, got in seen.items():
            med = lambda g: statistics.median([g(*x) for x in got])
            busy = max(x[2] for x in got)
            peak = f"{max(x[1].get('peak_ram_mb', 0) for x in got):.0f}"
            if "command" in got[0][0]:
                ok = all(x[0].get("command_ok") for x in got)
                out.append(f"| {tier} | {name} | {len(got)} | {med(lambda p, r, b: p['command_ms']):.0f} call, {med(lambda p, r, b: p['command_shown_ms']):.0f} shown{'' if ok else ' **FAILED**'} | | | | | | {peak} | {busy:.1f} |")
                continue
            lag = lambda q: f"{med(lambda p, r, b: p['lag_ms'][q]):.0f}" if all("lag_ms" in x[0] for x in got) else "-"
            dabs = "-"
            if all(x[0].get("dab_spacing_px") for x in got):
                dabs = f"{med(lambda p, r, b: p['dabs']):.0f} / {med(lambda p, r, b: p['path_px'] / p['dab_spacing_px']):.0f}"
            gap = f"{med(lambda p, r, b: p['dab_gap_px']['p50']):.0f} ({got[0][0].get('dab_spacing_px', 0):.0f})" if all("dab_gap_px" in x[0] for x in got) else "-"
            drawn = med(lambda p, r, b: p["triangles_drawn"]["p50"]) if all("triangles_drawn" in x[0] for x in got) else 0
            pen = f"{med(lambda p, r, b: p['release_done_ms']):.0f}" if all("release_done_ms" in x[0] for x in got) else "-"
            out.append(f"| {tier} | {name} | {len(got)} | {lag('p50')} / {lag('p99')} / {lag('max')} | {med(lambda p, r, b: p['frame_ms']['p99']):.0f} | {dabs} | {gap} | {drawn / 1e6:.1f}M | {pen} | {peak} | "
                       f"{busy:.1f}{' **not quiet**' if busy >= QUIET else ''} |")
    text = "\n".join(out) + "\n"
    (d / "app.md").write_text(text)
    print(text)
    return 0


# replay's four setups. Each preview row has its control beside it: the same without the preview. "today" is what ships: Fast Big
# Brushes (SF_ADAPTIVE_DABS) is off there, and with it on the mesh is another one (Config.h: within about 2 %).
SETUPS = [("today", "0", "0"), ("today + preview", "0", "1"), ("fast big brushes", "1", "0"), ("fast big brushes + preview", "1", "1")]


def replay(a, home):
    """The app itself with everything it shows during a stroke: the live stroke's mesh against the same dabs placed serially, bit for bit,
    and its undo. No dab is dropped (SF_STROKE_BACKLOG=0): under load the app thins the waiting ones. The pointer takes the same path in
    every run and the same seconds (SF_MEASURE_STEP, SF_MEASURE_PACE), so the times can be compared and the meshes of a quiet run, a run with every core kept busy and a run on one thread must be one mesh."""
    d = home / a.name
    d.mkdir(parents=True, exist_ok=True)
    out = [f"# {a.name}: the live stroke replayed (--measure-stroke 3,PX, SF_MEASURE_VERIFY=1, SF_STROKE_BACKLOG=0), {a.file}", "",
           "| brush | px | threads | setup | exit | what the app says | |", "|---|---|---|---|---|---|---|"]
    bad = 0
    along = [""]
    same = ["", "| brush | px | setup | the same dabs in every run | one mesh: quiet, under load, 1 thread | the mesh of its control |", "|---|---|---|---|---|---|"]
    for brush in a.brush.split(","):
        for px in a.replay_px.split(","):
            made = {}
            for threads in ("all", "all, under load", "1"):
                control = {}
                for setup, fast, preview in [x for x in SETUPS if not a.setups or x[0] in a.setups.split(",")]:
                    if px.startswith("edge") and fast == "0" and threads != "all":
                        continue # (dab by dab: the 240 px rows run it under load and on one thread)
                    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_MEASURE_VERIFY="1", SF_MEASURE_CIRCLE="0.06", SF_MEASURE_BRUSH=brush.capitalize(),
                               SF_HW_SIMULATE="floor", SF_STROKE_BACKLOG="0", SF_MEASURE_STEP="0.05", SF_MEASURE_PACE="1", SF_STROKE_LOG="1", SF_ADAPTIVE_DABS=fast, SF_COARSE_PREVIEW=preview,
                               SDL_VIDEO_DRIVER=os.environ.get("SDL_VIDEO_DRIVER", "offscreen"))
                    env.pop("SF_THREADS", None)
                    if threads == "1":
                        env["SF_THREADS"] = "1"
                    keep = d / f"stroke-{fast}{preview}.bin"
                    if px.startswith("edge"):
                        env["SF_MEASURE_EDGE"] = px[5:]
                        if threads == "all":
                            env["SF_MEASURE_OUT"] = str(keep)
                    log = d / f"replay-{brush}-{px}-{threads.split(' ')[-1]}-{setup.replace(' ', '')}.log"
                    load = [subprocess.Popen([sys.executable, "-c", "while True: pass"]) for _ in range(os.cpu_count() or 4)] if "load" in threads else []
                    with open(log, "w") as f:
                        try:
                            rc = subprocess.run([str(a.app), a.file, "--zoom", "4", "--measure-stroke", "3,60" if px.startswith("edge") else f"3,{px}"], env=env, stdout=f, stderr=subprocess.STDOUT, timeout=900).returncode
                        except subprocess.TimeoutExpired:
                            rc = "timeout"
                        finally:
                            for q in load:
                                q.kill()
                                q.wait()
                    lines = log.read_text(errors="replace").splitlines()
                    said = [x[8:] for x in lines if x.startswith("verify: ")]
                    mesh = [x.split() for x in said if x.startswith("mesh ") and " of dabs " in x]
                    made.setdefault(setup, []).append((mesh[0][4], mesh[0][1]) if mesh else (None, None))
                    shown = [x for x in lines if re.fullmatch(r"coarse preview: \d+ dabs", x.strip())] # (shown ones; a log line of the same start counts queued ones)
                    dabs = [int(x.split(" dabs replayed")[0].split()[-1]) for x in said if " dabs replayed" in x]
                    # (no dabs, or no answer at all, proves nothing: not a pass)
                    if preview == "1" and shown and dabs and shown[0].split()[2].isdigit() and 0 < int(shown[0].split()[2]) < 0.9 * dabs[0]:
                        shown.append(f"ONLY {shown[0].split()[2]} of {dabs[0]} dabs were shown: the rest of the stroke did not test the preview")
                    # Fast Big Brushes puts dabs together, so its mesh is not the dab-by-dab one and the app exits 1: the undo must be
                    # right, and the table below asks for one mesh in every run.
                    # Undo: every position back. A stale normal or a few (a known fault of main, faces without area) is said, not failed.
                    back = next((re.match(r"after the undo (\d+) positions and (\d+) normals", x) for x in said if x.startswith("after the undo")), None)
                    undone = bool(back) and int(back[1]) == 0 and int(back[2]) <= 100
                    good = (rc in (0, 1) and undone and dabs and dabs[0] > 1 and any(x.startswith("positions identical; 0 normals differ") for x in said)
                            and any("dabs replayed" in x and "thread: identical" in x and "twice: identical" in x for x in said))
                    if px == "edge-on" and preview == "1" and any(x.split()[2:3] == ["0"] for x in shown):
                        shown.append("NO PREVIEW on this stroke (right only for a build that decides at the first dab)")
                    ran = px == "edge-on" and bool(shown) or any(x.split()[2].isdigit() and int(x.split()[2]) > 0 for x in shown if len(x.split()) > 2)
                    if fast == "1" and not good:
                        ok = undone and dabs and dabs[0] > 1 and (preview == "0" or ran)
                        word = "not dab by dab (as expected), undo right" if ok else "**undo wrong, no dabs, or the preview did not run**"
                    elif preview == "0":
                        control[fast] = good
                        word = "pass" if good else "**fails without the preview**"
                    elif good:
                        word = "pass" if ran else "**NOT proven: the app does not say the preview ran**"
                    else:
                        word = "**FAILS**" if control[fast] else "**says nothing: its control fails too**"
                    bad += "**" in word
                    out.append(f"| {brush} | {px} | {threads} | {setup} | {rc} | {' / '.join(said + shown) or 'nothing'} | {word} |")
                    print(out[-1], flush=True)
                    if px == "edge-shrink" and setup == "today + preview" and threads == "all" and mesh:
                        # Today a waiting dab takes the size of when its batch starts, the preview's dabs that of when they were queued: with a pen slow
                        # enough that nothing waits, today must give the preview's mesh.
                        slow = dict(env, SF_COARSE_PREVIEW="0", SF_MEASURE_PACE="0.1")
                        slow.pop("SF_MEASURE_OUT", None)
                        try:
                            t = subprocess.run([str(a.app), a.file, "--zoom", "4", "--measure-stroke", "3,60"], env=slow, capture_output=True, text=True, timeout=900)
                            (d / f"replay-{brush}-{px}-slow-today.log").write_text(t.stdout + t.stderr)
                            m = next((x.split() for x in (t.stdout + t.stderr).splitlines() if x.startswith("verify: mesh ")), None)
                        except subprocess.TimeoutExpired:
                            m = None
                        verdict = "no answer" if not m else "other dabs: not comparable" if m[5] != mesh[0][4] else "the same mesh" if m[2] == mesh[0][1] else "ANOTHER mesh"
                        along.append(f"{px}, {brush}, today at a tenth of the pace against today + preview: {verdict}")
                    if len(made) == 1 and len(made[setup]) == 1 and len(out) == 5 and not (dabs and dabs[0] > 0): # the first stroke of all
                        out += ["", f"STOPPED at the first setup: no dab was placed ({([z for z in lines if z.strip()] or ['no output'])[-1][:160]}). Nothing here is proven."]
                        print(out[-1], flush=True)
                        (d / "replay.md").write_text("\n".join(out) + "\n")
                        return 1
            if px.startswith("edge"): # how far fused + preview lies from exact + preview along the stroke
                for title, x, y in (("today + preview against fast big brushes + preview", "01", "11"), ("today against today + preview (must be 0)", "00", "01")):
                    q = subprocess.run([str(a.bin), "--along", str(d / f"stroke-{x}.bin"), str(d / f"stroke-{y}.bin")], capture_output=True, text=True)
                    text = q.stdout + q.stderr
                    (d / f"along-{px}-{x}-{y}.tsv").write_text(text)
                    last = [z for z in text.splitlines() if z.strip()][-1:] or ["nothing"]
                    along.append(f"{px}, {brush}, {title}: {last[0].removeprefix('ALONG ')} (every dab: along-{px}-{x}-{y}.tsv)")
                    bad += q.returncode != 0
                for z in d.glob("stroke-*.bin"):
                    z.unlink()
            for setup, fast, preview in [x for x in SETUPS if not a.setups or x[0] in a.setups.split(",")]:
                dabs, meshes = ({x[i] for x in made[setup]} for i in (0, 1))
                known = None not in dabs
                one = known and len(dabs) == 1 and len(meshes) == 1
                own = next(k for k, f, v in SETUPS if f == fast and v == "0")
                fair = known and dabs == {x[0] for x in made[own]} and len(dabs) == 1
                like = fair and all(x == y for x, y in zip(made[setup], made[own]))
                if fast == "1": # (today's fused batches take whatever waits: that control is shown, not judged)
                    bad += preview == "1" and not one
                else:
                    bad += not one or not like
                same.append(f"| {brush} | {px} | {setup} | {'yes' if known and len(dabs) == 1 else '**no: not comparable**'} | "
                            f"{'quiet run only' if len(made[setup]) == 1 else 'yes' if one else '**' + str(len(meshes)) + ' meshes**' if known and len(dabs) == 1 else '-'} | "
                            f"{'-' if preview == '0' else 'yes' if like else '**no**' if fair else '**not comparable**'} |")
    print("\n".join(same + along), flush=True)
    (d / "replay.md").write_text("\n".join(out + same + along) + "\n")
    return 1 if bad else 0


def two_times(runs, alone):
    """The limits for the second stroke, pen to picture, every run inside: its first dab at most 100 ms and at most stroke 1's first + 10 ms; its
    median and p99 at most stroke 1's + 10 %. The gate (median 16, p99 33 ms) fails it only once stroke 1 meets the gate alone (the run with a pause)."""
    wrong, met = [], alone and alone["median"] <= 16 and alone["p99"] <= 33
    for n, t in enumerate(runs, 1):
        a, b = t.get("1"), t.get("2")
        if not a or not b:
            wrong.append(f"run {n}: no times")
            continue
        if b["first"] > 100:
            wrong.append(f"run {n}: first dab {b['first']:.0f} ms, over 100")
        if b["first"] > a["first"] + 10:
            wrong.append(f"run {n}: first dab {b['first']:.0f} ms, stroke 1's {a['first']:.0f} + 10")
        for k in ("median", "p99"):
            if b[k] > a[k] * 1.1:
                wrong.append(f"run {n}: {k} {b[k]:.0f} ms, stroke 1's {a[k]:.0f} + 10 %")
        if met and (b["median"] > 16 or b["p99"] > 33):
            wrong.append(f"run {n}: over the gate (16 / 33 ms), stroke 1 alone meets it")
    return wrong


def two(a, home):
    """Two strokes, the second over the first: the pen down again while the first is still being solved, against a pause between them. One mesh, or
    something of the first stroke (its unsolved surface, its preview) got into the second."""
    d = home / a.name
    d.mkdir(parents=True, exist_ok=True)
    out = [f"# {a.name}: a second stroke that starts before the first is solved, against a pause between, {a.file}", "", "| brush | px | setup | pen down at once | with a pause | |", "|---|---|---|---|---|---|"]
    bad = 0
    for brush in a.brush.split(","):
        for px, key, used in [(x, k, u) for x in a.two_px.split(",") for k in ("", "alt", "pen") for u in ("", " (as used)")]:  # as used: a queue that falls behind is thinned, as installed
            for setup, fast, preview in [x for x in SETUPS if not a.setups or x[0] in a.setups.split(",")]:
                got = {}
                for when in ["pause"] + [f"now{n}" for n in range(1, (a.runs or 3) + 1)]:
                    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_MEASURE_VERIFY="1", SF_MEASURE_CIRCLE="0.06", SF_MEASURE_BRUSH=brush.capitalize(), SF_MEASURE_TWO=when.rstrip("0123456789"),
                               SF_HW_SIMULATE="floor", SF_STROKE_BACKLOG="0", SF_MEASURE_STEP="0.05", SF_MEASURE_PACE="1", SF_STROKE_LOG="1", SF_ADAPTIVE_DABS=fast, SF_COARSE_PREVIEW=preview,
                               SDL_VIDEO_DRIVER=os.environ.get("SDL_VIDEO_DRIVER", "offscreen"))
                    env.pop("SF_THREADS", None)
                    if used:
                        env.pop("SF_STROKE_BACKLOG", None)
                    if key:
                        env["SF_MEASURE_TWO_KEY"] = key
                    log = d / f"two{key}{"-used" if used else ""}-{brush}-{px}-{setup.replace(' ', '')}-{when}.log"
                    with open(log, "w") as f:
                        try:
                            rc = subprocess.run([str(a.app), a.file, "--zoom", "4", "--measure-stroke", f"3,{px}"], env=env, stdout=f, stderr=subprocess.STDOUT, timeout=900).returncode
                        except subprocess.TimeoutExpired:
                            rc = "timeout"
                    lines = log.read_text(errors="replace").splitlines()
                    m = [re.fullmatch(r"two: mesh (\w+) of dabs (\w+), (\d+ \+ \d+) dabs; pen down again while the first stroke was (.+); undo twice (.+)", x.strip()) for x in lines]
                    m = next((x for x in m if x), None)
                    shown = [int(x.split()[2]) for x in lines if re.fullmatch(r"coarse preview: \d+ dabs", x.strip())]
                    did = next((x.strip()[23:] for x in lines if x.startswith("two: the second stroke ")), "")
                    times = {m[1]: dict(zip(("first", "median", "p99", "worst"), map(float, m.groups()[1:]))) for m in
                             (re.fullmatch(r"two: pen to picture of stroke (\d): first ([-\d.]+) ms, median ([-\d.]+), p99 ([-\d.]+), worst ([-\d.]+), \d+ dabs", x.strip()) for x in lines) if m}
                    st = next((re.findall(r"[0-9a-f]{16}", x) for x in lines if x.startswith("two: positions after one undo ")), None)
                    held = next((x.split()[1] for x in lines if x.endswith("of stroke 2 on screen before its replay")), "-")
                    got[when] = dict(held=held, times=times, st=st, last=([z for z in lines if z.strip()] or ["no output"])[-1][:120], did=did, rc=rc, mesh=m and m[1], dabs=m and m[2], n=m and m[3], first=m and m[4], undo=m and m[5], shown=shown)
                y, runs = got["pause"], [g for w, g in got.items() if w != "pause"]
                say = lambda g: f"{g['n']} dabs, mesh {g['mesh']}, the first stroke {g['first']}, the second {g['did']}, preview {'+'.join(map(str, g['shown'])) or '-'}" if g["mesh"] else f"nothing (exit {g['rc']}: {g['last']})"
                words = []
                for x in runs:
                    if not x["mesh"] or not y["mesh"] or x["rc"] != 0 or y["rc"] != 0:
                        word = "**NOT proven: no answer**"
                    elif "0" in y["n"].split(" + ") or x["n"].startswith("0 "):
                        word = "**NOT proven: a stroke placed no dab**"
                    elif x["n"].endswith("+ 0"):
                        word = "**THE SECOND STROKE IS LOST**"
                    elif x["first"] != "still being solved" or y["first"] != "done":
                        word = "**NOT proven: the second stroke did not start before the first was solved**"
                    elif key and (not y["did"].startswith("cuts" if key == "alt" else "adds") or "while the press still waited" not in x["did"]):
                        word = "**NOT proven: wrong with a pause too, or the first stroke was solved before the key or pen was let go**"
                    elif key == "pen" and x["did"].startswith("did nothing"):
                        word = "**THE SECOND STROKE IS LOST**"
                    elif key == "alt" and not x["did"].startswith("cuts"):
                        word = "**ADDS WHERE IT SHOULD CUT**"
                    elif preview == "1" and not all(len(g["shown"]) == 2 and min(g["shown"]) > 0 for g in (x, y)):
                        word = "**NOT proven: the preview did not run in both strokes**"
                    elif x["dabs"] != y["dabs"]:
                        p, q = (list(map(int, g["n"].split(" + "))) for g in (x, y))
                        word = f"**OTHER DABS: second stroke {p[1]} against {q[1]} ({(p[1] / max(q[1], 1) - 1) * 100:+.0f} %), first {p[0]} against {q[0]}**"
                    elif preview == "1" and any(m < n for g in (x, y) for m, n in zip(g["shown"], map(int, g["n"].split(" + ")))):
                        word = "**the preview shows only part of the dabs**"
                    elif x["mesh"] != y["mesh"]:
                        word = "**OTHER MESH**"
                    elif not x["st"] or not y["st"] or any(g["st"][1] != g["st"][2] for g in (x, y)):
                        word = "**undo wrong: two undos do not give the start back**"
                    elif not x["st"][0] == y["st"][0] == y["st"][3]:
                        word = "**undo wrong: one undo does not give the first stroke's state back**"
                    else:
                        word = "pass"
                    words.append(word)
                n, word = next(((n, w) for n, w in enumerate(words, 1) if w != "pass"), (0, "pass"))
                x = runs[max(n - 1, 0)] # (the first that fails; else the first)
                word += f" (run {n} of {len(runs)})" if n else ""
                table = " / ".join(f"{t[q]['first']:.0f}, {t[q]['median']:.0f}, {t[q]['p99']:.0f}, {t[q]['worst']:.0f}" if q in t else "-" for t in [g["times"] for g in runs] for q in ("1", "2"))
                slow = two_times([g["times"] for g in runs], y["times"].get("1"))
                if slow and word == "pass" and preview == "1":
                    word = "**TOO SLOW: " + "; ".join(slow) + "**"
                word += f"; stroke 2 on screen before its replay: {', '.join(g['held'] for g in runs)} dabs"
                word += f"; pen to picture, ms (first, median, p99, worst; stroke 1 / stroke 2 of each run): {table}"
                if fast == "1" and preview == "0" and not word.startswith("pass"):
                    word += " (shown, not judged: today's groups follow the time)"
                elif used and preview == "0" and not word.startswith("pass"):
                    word += " (shown, not judged: today's thinning follows the time)"
                else:
                    bad += not word.startswith("pass")
                out.append(f"| {brush} | {px}{' + ' + key if key else ''} | {setup}{used} | {say(x)} | {say(y)} | {word} |")
                print(out[-1], flush=True)
    (d / "two.md").write_text("\n".join(out) + "\n")
    return 1 if bad else 0


def pace(a, home):
    """One stroke at three paces: straight through, the pen resting after every step until its dabs are placed, and that with the view read back
    each time. Each twice, no dab dropped. One mesh, or it depends on the pace (wait differs) or on the picture (only picture differs)."""
    d = home / a.name
    d.mkdir(parents=True, exist_ok=True)
    out = [f"# {a.name}: one stroke at three paces, {a.file}", "", "| brush | px | setup | straight | wait | picture | |", "|---|---|---|---|---|---|---|"]
    bad, four = 0, {}
    for brush in a.brush.split(","):
        for px in a.two_px.split(","):
            for setup, fast, preview, threads in [(*x, t) for x in SETUPS if not a.setups or x[0] in a.setups.split(",") for t in ("4", str(os.cpu_count() or 8))]:
                got = {}
                for how in ("straight", "wait", "picture", "picture", "wait", "straight"):
                    env = dict(os.environ, SF_NO_UPDATE_CHECK="1", SF_MEASURE_VERIFY="1", SF_MEASURE_CIRCLE="0.06", SF_MEASURE_BRUSH=brush.capitalize(),
                               SF_HW_SIMULATE="floor", SF_STROKE_BACKLOG="0", SF_MEASURE_STEP="0.25", SF_ADAPTIVE_DABS=fast, SF_COARSE_PREVIEW=preview,
                               SDL_VIDEO_DRIVER=os.environ.get("SDL_VIDEO_DRIVER", "offscreen"))
                    env["SF_THREADS"] = threads
                    env.pop("SF_MEASURE_BETWEEN", None)
                    if how != "straight":
                        env["SF_MEASURE_BETWEEN"] = how
                    log = d / f"pace-{brush}-{px}-{setup.replace(' ', '')}-{threads}-{how}-{len(got.get(how, [])) + 1}.log"
                    with open(log, "w") as f:
                        try:
                            subprocess.run([str(a.app), a.file, "--measure-stroke", f"3,{px}"], env=env, stdout=f, stderr=subprocess.STDOUT, timeout=900)
                        except subprocess.TimeoutExpired:
                            pass
                    text = log.read_text(errors="replace")
                    m = re.search(r"verify: mesh (\w+) of dabs (\w+)", text)
                    n = re.search(r"; (\d+) dabs replayed", text)
                    pics = re.search(r"every step, (\d+) pictures", text)
                    ok = m and n and int(n[1]) > 1 and (how == "straight" or pics) and (how != "picture" or int(pics[1]) > 1)
                    got.setdefault(how, []).append((m[2], m[1], n[1]) if ok else None)
                every = [x for g in got.values() for x in g]
                if None in every:
                    word = "**NOT proven: no answer, no dab, or no rest and picture**"
                elif len({x[0] for x in every}) > 1:
                    word = "**NOT comparable: other dabs**"
                elif any(len(set(g)) > 1 for g in got.values()):
                    word = "**does not match ITSELF: " + ", ".join(k for k, g in got.items() if len(set(g)) > 1) + "**"
                elif got["wait"][0] != got["straight"][0]:
                    word = "**the PACE changes the mesh**" + ("" if got["picture"][0] == got["wait"][0] else "**, and the picture too**")
                elif got["picture"][0] != got["wait"][0]:
                    word = "**the PICTURE changes the mesh**"
                elif four.setdefault((brush, px, setup), got["straight"][0]) != got["straight"][0]:
                    word = "**other mesh than on 4 threads**"
                else:
                    word = "pass"
                bad += word != "pass"
                cell = lambda how: " / ".join(f"{x[1]} ({x[2]} dabs)" if x else "-" for x in got[how])
                out.append(f"| {brush} | {px} | {setup}, {threads} threads | {cell('straight')} | {cell('wait')} | {cell('picture')} | {word} |")
                print(out[-1], flush=True)
    (d / "pace.md").write_text("\n".join(out) + "\n")
    return 1 if bad else 0


def night(a, home):
    """noise (the base against itself, short: the big brushes, every thread), judge (BIN against the base), replay (the app's live stroke), null (the
    base against itself, every row): in one go, so nothing gets between them on a shared machine. Pairs run A B B A A B."""
    kept, name, new, px, tiers = home / "base" / "sf_heavy_bench", a.name, a.bin, a.px, a.tiers
    if not kept.exists():
        sys.exit("heavy bench: no base here yet (heavy_bench.py base BIN)")
    bad = 0
    for part in a.parts.split(","):
        t0 = time.time()
        print(f"\n== {part}", flush=True)
        a.bin, a.name = (kept, part) if part in ("noise", "null") else (new, name)
        a.px, a.tiers = ("240,400", "full") if part == "noise" else (px, tiers)
        code = replay(a, home) if part == "replay" else two(a, home) if part == "two" else judge(a, home, False)
        bad |= code
        print(f"== {part}: {'pass' if not code else 'NOT PASSED'}, {(time.time() - t0) / 60:.1f} min", flush=True)
    return bad


def main():
    if len(sys.argv) == 1 and os.environ.get("SF_HEAVY_BENCH"): # (as a nightly test: the arguments come in the environment)
        import shlex
        sys.argv += shlex.split(os.environ["SF_HEAVY_BENCH"])
    elif len(sys.argv) == 1:
        print("heavy bench: nothing asked (SF_HEAVY_BENCH)")
        return 77
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=["base", "judge", "app", "replay", "two", "pace", "night"])
    p.add_argument("bin")
    p.add_argument("--name", default="main")
    p.add_argument("--home", default=os.environ.get("SF_HEAVY_HOME", str(Path.home() / "sf-heavy-bench")))
    p.add_argument("--file", default="")
    p.add_argument("--tris", type=int, default=2000000)
    p.add_argument("--runs", type=int, default=0)
    p.add_argument("--dabs", type=int, default=60)
    p.add_argument("--brush", default="standard,clay,move,smooth")
    p.add_argument("--px", default="25,120,240,400")
    p.add_argument("--tiers", default="")
    p.add_argument("--app", default="./sculptforge", help="replay, night: the app of the same build")
    p.add_argument("--setups", default="", help="replay, two: only these (today,today + preview,...); main has only today and fast big brushes")
    p.add_argument("--two-px", default="240", help="two, night: brush sizes of the two strokes")
    p.add_argument("--replay-px", default="240,edge-on,edge-off,edge-shrink", help="replay, night: brush sizes of the live stroke; edge-* = a line over the model's side, its size chosen so the reach passes the fused dabs' limit: onto the body, off it, off it with a shrinking brush; edge-onbig = onto it with 1.8 times the size")
    p.add_argument("--parts", default="noise,judge,replay,two,null", help="night: which, in this order")
    a = p.parse_args()
    if a.name in ("", "base", "shapes") or "/" in a.name:
        p.error("--name: a plain name, not base or shapes")
    a.bin, a.app = Path(a.bin).resolve(), Path(a.app).resolve()
    if not set(a.parts.split(",")) <= {"noise", "null", "judge", "replay", "two"}:
        p.error("--parts: of noise, judge, replay, two, null")
    if a.what in ("replay", "two", "pace", "night") and not a.file:
        p.error("--file: the app needs a project file")
    # (base only stores the shapes and checks them on every thread and on one: true on a busy machine too. Its times come with
    # each judge, which runs it in turn with the new build; `judge` of the base itself is the null test.)
    a.runs = a.runs or (1 if a.what == "base" else 3)
    a.tiers = a.tiers or ("floor,8gb,soft" if a.what == "app" else "full,one" if a.what == "base" else "full,floor,one")
    known = {"full", "floor", "8gb", "soft"} if a.what == "app" else {"full", "floor", "one"}
    if not set(a.tiers.split(",")) <= known:
        p.error(f"--tiers: of {', '.join(sorted(known))}")
    home = Path(a.home)
    if a.what in ("app", "replay", "two", "pace", "night"):
        return {"app": app, "replay": replay, "two": two, "pace": pace, "night": night}[a.what](a, home)
    return judge(a, home, a.what == "base")


if __name__ == "__main__":
    sys.exit(main())
