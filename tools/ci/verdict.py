#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The T0 verdict files (tools/ci/t0.sh, .github/workflows/t0.yml): result.json, summary.md, output.txt, failed.txt.

  tools/ci/verdict.py finish OUT RESULT STAGE REGEX BUILD_S TEST_S TOTAL_S BASE FAILED TIER [TESTS_RUN SHARDS]
      one run's result.json + summary.md in OUT (the build stage failing, or a single-runner run)
  tools/ci/verdict.py merge OUT PLAN_DIR SHARD_DIR...   (also the iwyu job's and the store job's folders)
      the verdict of a sharded run: PLAN_DIR is the build job's folder (plan.json, and result.json when the build stage
      already ended the run), each SHARD_DIR a test job's (shard.json, ctest.log, failed.txt, output.txt, times.tsv);
      writes OUT/{result.json,summary.md,output.txt,failed.txt,times.tsv,ui-fails/} (+ ui-shots/, shots.txt: SF_T0_SHOTS). A shard that left nothing writes
      no result at all (the caller reruns the failed jobs once, as for any runner that died).
  tools/ci/verdict.py report LOG OUT [RED_TEST...]
      from one test job's whole log: OUT/report.json {"fails": every failed case of every RED_TEST with its FAILED file:line,
      "flaky": the tests that passed only on their retry}. output.txt is a tail and can lose a whole bundle; this is not cut.
  tools/ci/verdict.py ccache OUT HITS MISSES CACHE_KIB CLEANUPS MAXSIZE
      writes OUT/extra.json: the compiler cache's hit rate, size and cleanups (evictions) of this build
  tools/ci/verdict.py build-errors LOG [LIMIT]
      what broke a build, LIMIT lines at most (150): the compiler's, linker's and ninja's own errors, never a warning whose source line has the word
  tools/ci/verdict.py --self-test

OUT/extra.json ({"fields": {...}, "lines": [...]}, written by `ccache` and by t0_notes.py summary) is merged into the next
result.json (fields: ccache_hit_pct, ccache_hits, ccache_misses, ccache_size_mb, ccache_max_mb, ccache_cleanups, notes_only) and
summary.md (lines). A sharded run carries them in plan.json ("fields", "lines"). tier "notes": the diff touched only changes/,
docs/ and website/ and nothing was configured, built or tested (tools/ci/t0_notes.py); a green one stands for notes, never for code.

result.json keeps the fields ~/Work/.sf/t0-ci.sh and ready.sh read ({result, stage, sha, base, regex, failed, build_s,
test_s, total_s, tier}); tests_run and shards are new. `full` is true for a green run of every test (no areas, not the push tier):
tools/ci/t0_reuse.py lets the stage skip its Linux x86_64 shards on the same tree for it. test_s is the slowest shard's, total_s the run from the build job's
start to this verdict.
The fast tier's cost is in result.json too: `jobs` (runner jobs this push used: 1 when the build job ran the tests itself and wrote
the verdict, tools/ci/t0.sh SF_T0_FINAL; else build + test jobs + iwyu + verdict) and `wall_min` (total_s in minutes, from the
build job's start: the queue before it is not in it).
"""
import json
import os
import re
import shutil
import sys
import time


HEADER = re.compile(r"^\s*\d+/\d+ Test\s+#\d+: (\S+) \.*\s*(.*)$")
RUNNER_ROOT = re.compile(r"(?:/home/runner/work|/__w)/[^/]+/[^/]+/")


def failed_cases_of(log, red):
    """{red test: {case or message: [where, ...]}} from a job's whole log (the first run and the retry, each test's output
    under its own result line). A unit bundle's "FAILED file:line" lines belong to the [FAIL] case that ends them; a case
    that started and never ended (a crash, a time limit) is named too; a UI script says "FAIL file:line: why"."""
    found = {n: {} for n in red}
    ended = {}  # the first bad status of each red test, seconds included: a time limit prints no case at all
    name, how, where, running = None, "", [], ""

    def add(key, lines):
        have = found[name].setdefault(key, [])
        have += [x for x in dict.fromkeys(lines) if x not in have]

    def close():
        nonlocal running, where
        if name in found and running:
            add(f"[CRASH] {running} (started, no result: {how})", where)
        elif name in found:  # (a test that prints FAILED lines and no case: a plain program)
            for w in where:
                add(w, [])
        running, where = "", []

    for line in log.splitlines():
        h = HEADER.match(line)
        if h or re.match(r"^\s+Start\s+\d+: ", line) or re.match(r"== \d+ run, |rerunning \d+ ", line):
            close()
            name, how = (h[1], re.sub(r"\s*[\d.]+ sec$", "", " ".join(h[2].split()))) if h else (None, "")
            if name in found and not how.startswith("Passed"):
                ended.setdefault(name, " ".join(h[2].split()))
            continue
        if name not in found:
            continue
        t = RUNNER_ROOT.sub("", line.strip())
        if t.startswith("[ RUN] "):
            close()
            running = t[7:]
        elif t.startswith("[ OK ] "):
            running, where = "", []
        elif t.startswith("[FAIL] "):
            add(re.sub(r" \(\d+ ms\)$", "", t), where)
            running, where = "", []
        elif t.startswith(("FAILED ", "EXCEPTION: ")):
            where.append(t)
        elif t.startswith("FAIL "):
            add(t[:300], [])
    close()
    for n, cases in found.items():
        if not cases:  # say what ctest said, and what the runner's run alone said after a hang
            alone = re.search(rf"over budget under load only: {re.escape(n)} (.+?) \(not counted\)", log)
            cases[f"{ended.get(n, 'no result line')}, no failed case in its output (see the job's log)"
                  + (f"; alone: {alone[1]}" if alone else "")] = []
    return found


def report(log, out, red):
    lines = []
    for name, cases in failed_cases_of(log, red).items():
        for case, where in cases.items():
            lines.append(f"{name}: {case}")
            lines += [f"    {w[:300]}" for w in where[:5]]
            if len(where) > 5:
                lines.append(f"    (+{len(where) - 5} more FAILED lines)")
    r = {"fails": lines, "flaky": re.findall(r"^flaky: (.+)$", log, re.M)}
    os.makedirs(out, exist_ok=True)
    json.dump(r, open(f"{out}/report.json", "w"))
    return r


def finish(out, result, stage, regex, build_s, test_s, total_s, base, failed, tier, tests_run=0, shards=1, extra=(), full=False, fields=None, fails=(), flaky=()):
    os.makedirs(out, exist_ok=True)
    r = {"result": result, "stage": stage, "sha": os.environ.get("GITHUB_SHA", ""), "base": base, "regex": regex,
         "failed": failed.split(), "build_s": int(build_s), "test_s": int(test_s), "total_s": int(total_s), "tier": tier,
         "tests_run": int(tests_run), "shards": int(shards), "full": full is True, "wall_min": round(int(total_s) / 60, 1)}
    ex = read_json(f"{out}/extra.json") or {}  # (the compiler cache and notes-tier lines t0.sh left in this folder)
    r.update(ex.get("fields") or {})
    r.update(fields or {})
    r["full"] = full is True  # (never from a file)
    r["flaky"], r["fails"] = list(flaky), list(fails)
    json.dump(r, open(f"{out}/result.json", "w"), indent=1)
    # (a push-tier green is the per-push smoke, never the READY verdict: its title says so; a notes-tier green says what it did not run)
    lines = [f"## T0 {result.upper()} `{r['sha'][:8]}`" + ("" if result == "green" else f" ({stage})") + (" (push tier: not a READY verdict)" if tier == "push" else " (filter tier: a targeted test run, not a READY verdict)" if tier == "filter" else " (guide tier: the guide build and its tests: a READY basis only for a guide-only delta)" if tier == "guide" else "")
             + (" (notes tier: no build, no tests)" if tier == "notes" else ""), "",
             f"- commit `{r['sha'][:8]}`, base `{base[:8]}`; build {build_s} s, tests {test_s} s, {total_s} s in all",
             f"- tests: `{regex or 'none'}`" + (f", {tests_run} run in {shards} runner(s)" if tests_run else "")]
    if r["failed"]:
        lines += ["- failed: " + " ".join(f"`{n}`" for n in r["failed"])]
    lines += [f"- passed only on retry: {x}" for x in r["flaky"]]
    lines += list(ex.get("lines") or []) + list(extra)
    if r["fails"]:
        lines += ["", "### every failed case", "", "```", *r["fails"], "```"]
    for name, title in (("failed.txt", "LastTestsFailed + FAILED lines"), ("output.txt", "output on failure (last 300 lines)")):
        p = f"{out}/{name}"
        if os.path.exists(p) and os.path.getsize(p):
            lines += ["", f"### {title}", "", "```", open(p, errors="replace").read()[-60000:].rstrip(), "```"]
    open(f"{out}/summary.md", "w").write("\n".join(lines) + "\n")
    if os.environ.get("GITHUB_ACTIONS"):  # (every job ends "success": the verdict stands on the run's page as an annotation)
        kind = "notice" if result == "green" else "error"
        print(f"::{kind} title=T0 {result.upper()} {r['sha'][:8]}::" + (" ".join(r["failed"]) or "no failed test")[:1000])
    return r


def ccache_extra(out, hits, misses, kib, cleanups, cap):
    """OUT/extra.json for the compiler cache numbers of one build (CCACHE_MAXSIZE as ccache reads it: 500M, 2G, ...)."""
    import re
    m = re.fullmatch(r"([0-9.]+)\s*([KMGT]?)i?B?", (cap or "").strip(), re.I)
    cap_mb = round(float(m.group(1)) * {"": 1 / 1048576, "K": 1 / 1024, "M": 1, "G": 1024, "T": 1048576}[m.group(2).upper()]) if m else 0
    total = hits + misses
    pct = round(100.0 * hits / total, 1) if total else None
    fields = {"ccache_hit_pct": pct, "ccache_hits": hits, "ccache_misses": misses, "ccache_size_mb": round(kib / 1024),
              "ccache_max_mb": cap_mb, "ccache_cleanups": cleanups}
    line = (f"- compiler cache: {pct if pct is not None else 'n/a'}% hits ({hits} of {total}), {round(kib / 1024)} MB of "
            f"{cap_mb or '?'} MB, {cleanups} cleanup(s) (evictions)")
    os.makedirs(out, exist_ok=True)
    json.dump({"fields": fields, "lines": [line]}, open(f"{out}/extra.json", "w"))
    return fields


def without_passed(text):
    """Test output without its passed cases' two lines. Dropping only "[ OK ]" left their "[ RUN]" behind, so every passed case
    read as started and never ended, and one got blamed (run 52124808131)."""
    lines, drop, started = text.splitlines(), set(), {}
    for i, line in enumerate(lines):
        if line.startswith("[ RUN] "):
            started[line[7:]] = i
        elif "[ OK ]" in line:
            drop.add(i)
            name = re.sub(r" \(\d+ ms\)$", "", line.split("[ OK ]", 1)[1].strip())
            if name in started:
                drop.add(started.pop(name))
    return "".join(line + "\n" for i, line in enumerate(lines) if i not in drop)


BUILD_ERROR = re.compile(r": (fatal |internal compiler )?error\b|^FAILED: |undefined reference|undefined symbol|multiple definition|^ninja: (error|build stopped)"
                         r"|\bld: error|^collect2: |^CMake Error|No space left on device|^Killed|: Killed")
SOURCE_LINE = re.compile(r"^\s*\d* \| ")  # the line of code a compiler prints under its message


def build_errors(text, limit=150):
    """The lines that say what broke a build, each with the three after it (12-29: a filter on the word "error" gave 150 lines of warnings and cut
    off the compile error behind them). None found: the log's last 60 lines."""
    lines = text.splitlines()
    keep = set()
    for i, line in enumerate(lines):
        if BUILD_ERROR.search(line) and not SOURCE_LINE.match(line) and " warning: " not in line:
            keep.update(range(i, min(i + 4, len(lines))))
    picked = sorted(keep) or range(max(0, len(lines) - 60), len(lines))
    return [lines[i][:400] for i in picked][:limit]


def read_json(path):
    try:
        return json.load(open(path))
    except (OSError, ValueError):
        return None


def read_text(path):
    try:
        return open(path, errors="replace").read()
    except OSError:
        return ""


def no_verdict(out, why):
    """No tested result: RED on the run's page (summary + annotation) and a failed job. No result.json on purpose: t0-ci.sh
    reads that as "no result" and reruns a runner's own failure once, instead of recording a red against the commit."""
    sha = os.environ.get("GITHUB_SHA", "")[:8]
    print(f"verdict.py: {why}: no verdict")
    os.makedirs(out, exist_ok=True)
    open(f"{out}/summary.md", "w").write(f"## T0 RED `{sha}` (no verdict)\n\n- {why}: nothing here is a tested result\n")
    if os.environ.get("GITHUB_ACTIONS"):
        print(f"::error title=T0 RED {sha}::{why}: no verdict")
    return 1


def merge(out, plan_dir, shard_dirs):
    plan = read_json(f"{plan_dir}/plan.json")
    if plan is None and read_json(f"{os.path.dirname(plan_dir.rstrip('/'))}/plan.json") is not None:
        # retro 113 (12-09): download-artifact with a `pattern` that matches ONE artifact (a build that ended the run early)
        # unpacked it into parts/ itself, not parts/t0-plan/: no plan.json, no t0-result, t0-ci said "unknown" for a real red.
        plan_dir = os.path.dirname(plan_dir.rstrip("/"))
        plan = read_json(f"{plan_dir}/plan.json")
    if plan is None:
        return no_verdict(out, "the build job left no plan.json")
    os.makedirs(out, exist_ok=True)
    elapsed = max(0, int(time.time() - plan.get("started", time.time())))
    if plan.get("early"):  # marks, gallery, configure, build or iwyu ended the run: the build job's own verdict
        r = read_json(f"{plan_dir}/result.json")
        if r is None:
            return no_verdict(out, "the plan says the run ended early but has no result.json")
        for name in os.listdir(plan_dir):
            if name not in ("plan.json",) and os.path.isfile(f"{plan_dir}/{name}"):  # (result.json, summary.md, output.txt, failed.txt)
                shutil.copy(f"{plan_dir}/{name}", f"{out}/{name}")
        r["total_s"] = elapsed
        r["wall_min"] = round(elapsed / 60, 1)
        if plan.get("jobs"):
            r["jobs"] = plan["jobs"]
        json.dump(r, open(f"{out}/result.json", "w"), indent=1)
        return 0
    shards, iw, iw_dir, st, st_dir = {}, None, "", None, ""
    for d in shard_dirs:
        s = read_json(f"{d}/shard.json")
        if read_json(f"{d}/store.json") is not None:
            st, st_dir = read_json(f"{d}/store.json"), d
        elif s is not None:
            shards[s["shard"]] = (d, s)
        elif read_json(f"{d}/iwyu.json") is not None:
            iw, iw_dir = read_json(f"{d}/iwyu.json"), d
    n = plan.get("n", 0)
    missing = [k for k in range(n) if k not in shards]
    if missing or (plan.get("iwyu") and iw is None) or (plan.get("store") and st is None):
        return no_verdict(out, f"no result from test job(s) {missing}{' or the iwyu job' if plan.get('iwyu') and iw is None else ''}"
                               f"{' or the store job' if plan.get('store') and st is None else ''}")
    failed, notes, out_txt, failed_txt, times, rows, ran = [], [], [], [], [], [], 0
    shots, fails, flaky = [], [], []
    ui = f"{out}/ui-fails"
    for k in range(n):
        d, s = shards[k]
        failed += s.get("failed", [])
        ran += s.get("ran", 0)
        rows.append((k, s.get("tests", 0), s.get("test_s", 0), s.get("result", "red")))
        rep = read_json(f"{d}/report.json") or {}
        fails += rep.get("fails", [])
        flaky += rep.get("flaky", [])
        if s.get("result") != "green":
            for name, acc in (("output.txt", out_txt), ("failed.txt", failed_txt)):
                t = read_text(f"{d}/{name}").strip()
                if t:
                    acc.append(f"== shard {k}\n{t}")
            if not s.get("failed"):
                failed.append(f"shard{k}_no_result")
        elif not s.get("ran"):  # (a planned test job that ran nothing tested nothing, whatever it says)
            failed.append(f"shard{k}_ran_no_tests")
        times.append(read_text(f"{d}/times.tsv"))
        if os.path.isdir(f"{d}/ui-fails"):
            os.makedirs(ui, exist_ok=True)
            for f in os.listdir(f"{d}/ui-fails"):
                shutil.copy(f"{d}/ui-fails/{f}", f"{ui}/s{k}-{f}")
        if os.path.isfile(f"{d}/shots.txt"):  # (SF_T0_SHOTS=1, a filter run: the tests' pictures, tools/ci/t0.sh)
            shots.append(read_text(f"{d}/shots.txt").strip())
            if os.path.isdir(f"{d}/ui-shots"):
                shutil.copytree(f"{d}/ui-shots", f"{out}/ui-shots", dirs_exist_ok=True)
    if shots:
        open(f"{out}/shots.txt", "w").write("\n".join(shots) + "\n")
    stage = "test"
    if iw is not None and iw.get("result") != "green":
        failed.insert(0, "iwyu_lite")
        stage = "iwyu"
        out_txt.insert(0, read_text(f"{iw_dir}/output.txt").strip())
    if st is not None and st.get("result") != "green":  # (the store builds' screens, required when they run)
        failed += st.get("failed") or ["store_no_result"]
        stage = "store"
        out_txt.insert(0, read_text(f"{st_dir}/output.txt").strip())
    failed = list(dict.fromkeys(failed))
    open(f"{out}/output.txt", "w").write("\n".join(x for x in out_txt if x) + ("\n" if out_txt else ""))
    open(f"{out}/failed.txt", "w").write("\n".join(failed_txt) + ("\n" if failed_txt else ""))
    allt = [l for t in times for l in t.splitlines() if l.strip()]
    open(f"{out}/times.tsv", "w").write("\n".join(allt) + ("\n" if allt else ""))
    slow = sorted(((float(l.split("\t")[1]), l.split("\t")[0]) for l in allt if l.count("\t") >= 2), reverse=True)[:10]
    extra = ["", "| test job | tests | s | result |", "|---|---|---|---|"] + [f"| {k} | {t} | {s} | {r} |" for k, t, s, r in rows]
    if slow:
        extra += ["", "| slowest tests | s |", "|---|---|"] + [f"| {name} | {sec:.0f} |" for sec, name in slow]
    if st is not None:
        extra += ["", f"store builds (their own job): {st.get('result', 'red')}, {st.get('s', 0)} s"]
    green = not failed and all(r == "green" for *_, r in rows)
    finish(out, "green" if green else "red", "test" if green else stage, plan.get("regex", ""), plan.get("build_s", 0),
           max([s.get("test_s", 0) for _, s in shards.values()] or [0]), elapsed, plan.get("base", ""), " ".join(failed),
           plan.get("tier", "ready"), ran, n, extra, full=plan.get("full") is True and green, fails=fails, flaky=flaky,
           fields={**(plan.get("fields") or {}), **({"jobs": plan["jobs"]} if plan.get("jobs") else {})})
    if plan.get("lines"):  # (the compiler cache line: after the run's own lines, before the tables)
        t = read_text(f"{out}/summary.md")
        head, sep, tail = t.partition("\n\n| test job")
        open(f"{out}/summary.md", "w").write(head.rstrip("\n") + "\n" + "\n".join(plan["lines"]) + "\n" + (("\n| test job" + tail) if sep else ""))
    return 1 if n and not ran else 0  # (no test ran at all: the job itself fails too)


def self_test():
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        os.environ["GITHUB_SHA"] = "a" * 40
        os.environ.pop("GITHUB_ACTIONS", None)  # (the made-up verdicts below must not annotate the real run)
        pl, o = f"{d}/plan", f"{d}/out"
        os.makedirs(pl)
        json.dump({"n": 2, "regex": "x", "build_s": 5, "base": "b" * 40, "tier": "ready", "started": time.time() - 90}, open(f"{pl}/plan.json", "w"))
        for k, res, failed in ((0, "green", []), (1, "red", ["t9"])):
            os.makedirs(f"{d}/s{k}")
            json.dump({"shard": k, "result": res, "failed": failed, "ran": 3, "tests": 3, "test_s": 10 + k}, open(f"{d}/s{k}/shard.json", "w"))
            open(f"{d}/s{k}/times.tsv", "w").write(f"t{k}\t{20 + k}.5\tpass\n")
        open(f"{d}/s1/output.txt", "w").write("boom\n")
        merge(o, pl, [f"{d}/s0", f"{d}/s1"])
        r = json.load(open(f"{o}/result.json"))
        assert r["result"] == "red" and r["failed"] == ["t9"] and r["tests_run"] == 6 and r["test_s"] == 11 and r["shards"] == 2, r
        assert "== shard 1" in open(f"{o}/output.txt").read() and "t1" in open(f"{o}/summary.md").read()
        json.dump({"shard": 1, "result": "green", "failed": [], "ran": 3, "tests": 3, "test_s": 9}, open(f"{d}/s1/shard.json", "w"))
        assert not os.path.exists(f"{o}/shots.txt")
        for k in (0, 1):  # (SF_T0_SHOTS: both jobs' pictures, a folder they share too)
            os.makedirs(f"{d}/s{k}/ui-shots/both")
            open(f"{d}/s{k}/ui-shots/both/{k}.png", "w").close()
            open(f"{d}/s{k}/shots.txt", "w").write(f"job {k}: 1 pictures\n")
        merge(o, pl, [f"{d}/s0", f"{d}/s1"])
        assert sorted(os.listdir(f"{o}/ui-shots/both")) == ["0.png", "1.png"] and read_text(f"{o}/shots.txt").count("job") == 2
        r = json.load(open(f"{o}/result.json"))
        assert r["result"] == "green" and r["total_s"] >= 90 and r["full"] is False, r  # (the plan did not say full)
        assert r["wall_min"] >= 1.5 and "jobs" not in r, r  # (a plan without a jobs count says none)
        json.dump({"n": 2, "regex": "x", "build_s": 5, "base": "b" * 40, "tier": "ready", "started": time.time() - 600, "jobs": 4}, open(f"{pl}/plan.json", "w"))
        merge(o, pl, [f"{d}/s0", f"{d}/s1"])
        r = json.load(open(f"{o}/result.json"))
        assert r["jobs"] == 4 and 10 <= r["wall_min"] < 11, r
        json.dump({"n": 2, "regex": "x", "build_s": 5, "base": "b" * 40, "tier": "ready", "started": time.time() - 90}, open(f"{pl}/plan.json", "w"))
        json.dump({"n": 2, "regex": ".", "full": True, "build_s": 5, "base": "b" * 40, "tier": "ready", "started": time.time()}, open(f"{pl}/plan.json", "w"))
        merge(o, pl, [f"{d}/s0", f"{d}/s1"])
        assert json.load(open(f"{o}/result.json"))["full"] is True, "a green run of the full plan is full"
        json.dump({"shard": 1, "result": "red", "failed": ["t9"], "ran": 3, "tests": 3, "test_s": 9}, open(f"{d}/s1/shard.json", "w"))
        merge(o, pl, [f"{d}/s0", f"{d}/s1"])
        assert json.load(open(f"{o}/result.json"))["full"] is False, "a red run is never full"
        json.dump({"shard": 1, "result": "green", "failed": [], "ran": 3, "tests": 3, "test_s": 9}, open(f"{d}/s1/shard.json", "w"))
        os.makedirs(f"{d}/iw")
        json.dump({"result": "red"}, open(f"{d}/iw/iwyu.json", "w"))
        open(f"{d}/iw/output.txt", "w").write("missing <cstring>\n")
        json.dump({"n": 2, "iwyu": True, "regex": "x", "started": time.time()}, open(f"{pl}/plan.json", "w"))
        merge(o, pl, [f"{d}/s0", f"{d}/s1", f"{d}/iw"])
        r = json.load(open(f"{o}/result.json"))
        assert r["result"] == "red" and r["stage"] == "iwyu" and r["failed"] == ["iwyu_lite"], r
        shutil.rmtree(o)
        assert merge(o, pl, [f"{d}/s0", f"{d}/s1"]) == 1  # the iwyu job left nothing: no verdict
        assert not os.path.exists(f"{o}/result.json") and read_text(f"{o}/summary.md").startswith("## T0 RED `aaaaaaaa`")
        assert merge(o, f"{d}/gone/t0-plan", []) == 1 and "no plan.json" in read_text(f"{o}/summary.md")  # no plan: RED
        assert not os.path.exists(f"{o}/result.json")
        json.dump({"n": 2, "regex": "x", "started": time.time()}, open(f"{pl}/plan.json", "w"))
        for k in (0, 1):  # every job says green and none ran a test
            os.makedirs(f"{d}/z{k}")
            json.dump({"shard": k, "result": "green", "failed": [], "ran": 0, "tests": 3, "test_s": 1}, open(f"{d}/z{k}/shard.json", "w"))
        assert merge(o, pl, [f"{d}/z0", f"{d}/z1"]) == 1
        r = json.load(open(f"{o}/result.json"))
        assert r["result"] == "red" and r["failed"] == ["shard0_ran_no_tests", "shard1_ran_no_tests"], r
        shutil.rmtree(o)
        # a rerun of failed jobs uploads the same names again: every upload replaces (run 52097779800 read attempt 1's plan)
        yml = read_text(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../.github/workflows/t0.yml"))
        assert yml.count("actions/upload-artifact@") == yml.count("overwrite: true") > 0, "t0.yml: an upload without overwrite: true"
        json.dump({"n": 2, "regex": "x", "started": time.time()}, open(f"{pl}/plan.json", "w"))
        merge(o, pl, [f"{d}/s0"])  # a test job left nothing: no verdict
        assert not os.path.exists(f"{o}/result.json")
        os.makedirs(f"{d}/st")
        json.dump({"shard": 1, "result": "green", "failed": [], "ran": 3, "tests": 3, "test_s": 9}, open(f"{d}/s1/shard.json", "w"))
        json.dump({"n": 2, "store": True, "regex": "x", "started": time.time()}, open(f"{pl}/plan.json", "w"))
        shutil.rmtree(o, ignore_errors=True)
        merge(o, pl, [f"{d}/s0", f"{d}/s1"])  # the store job left nothing: no verdict
        assert not os.path.exists(f"{o}/result.json")
        json.dump({"result": "red", "failed": ["store_flows_own_ON"], "s": 7}, open(f"{d}/st/store.json", "w"))
        merge(o, pl, [f"{d}/s0", f"{d}/s1", f"{d}/st"])
        r = json.load(open(f"{o}/result.json"))
        assert r["result"] == "red" and r["stage"] == "store" and r["failed"] == ["store_flows_own_ON"], r
        json.dump({"result": "green", "failed": [], "s": 7}, open(f"{d}/st/store.json", "w"))
        merge(o, pl, [f"{d}/s0", f"{d}/s1", f"{d}/st"])
        assert json.load(open(f"{o}/result.json"))["result"] == "green"
        json.dump({"early": True, "started": time.time()}, open(f"{pl}/plan.json", "w"))
        finish(pl, "red", "build", "x", 5, 0, 5, "b" * 40, "", "ready")
        merge(o, pl, [])
        assert json.load(open(f"{o}/result.json"))["stage"] == "build"
        json.dump({"early": True, "started": time.time() - 120, "jobs": 1}, open(f"{pl}/plan.json", "w"))
        merge(o, pl, [])  # the build job's own final verdict: one job
        r = json.load(open(f"{o}/result.json"))
        assert r["jobs"] == 1 and 2 <= r["wall_min"] < 3, r
        # retro 113: a forced build-step failure (test_timing_guard) whose t0-plan artifact was unpacked flat into parts/
        flat, o2 = f"{d}/parts", f"{d}/out2"
        os.makedirs(f"{flat}/t0-plan-missing")
        json.dump({"early": True, "started": time.time()}, open(f"{flat}/plan.json", "w"))
        finish(flat, "red", "guard", "", 0, 0, 3, "b" * 40, "test_timing_guard", "ready")
        open(f"{flat}/output.txt", "w").write("tests/test_x.cpp:12: raw ms assert without SF_IOS\n")
        json.dump({"early": True, "started": time.time()}, open(f"{flat}/plan.json", "w"))
        merge(o2, f"{flat}/t0-plan", [f"{flat}/t0-shard-0"])
        r = json.load(open(f"{o2}/result.json"))
        assert r["result"] == "red" and r["failed"] == ["test_timing_guard"] and r["stage"] == "guard", r
        assert "raw ms assert" in open(f"{o2}/output.txt").read() and "test_timing_guard" in open(f"{o2}/summary.md").read()
        # compiler cache numbers and the notes tier ride in extra.json / plan.json fields
        ccd = f"{d}/cc"
        f = ccache_extra(ccd, 1218, 163, 310 * 1024, 0, "500M")
        assert f["ccache_hit_pct"] == 88.2 and f["ccache_max_mb"] == 500 and f["ccache_size_mb"] == 310, f
        assert ccache_extra(ccd, 0, 0, 0, 0, "")["ccache_hit_pct"] is None and ccache_extra(ccd, 1, 1, 0, 0, "2G")["ccache_max_mb"] == 2048
        ccache_extra(ccd, 1218, 163, 310 * 1024, 2, "500M")
        finish(ccd, "red", "build", "x", 5, 0, 5, "b" * 40, "", "ready", full=True)
        r = json.load(open(f"{ccd}/result.json"))
        assert r["ccache_hit_pct"] == 88.2 and r["ccache_cleanups"] == 2 and r["full"] is True, r
        assert "88.2% hits" in open(f"{ccd}/summary.md").read()
        json.dump({"n": 1, "regex": "x", "build_s": 5, "base": "b" * 40, "tier": "ready", "started": time.time(),
                   "fields": {"ccache_hit_pct": 50.0}, "lines": ["- compiler cache: 50.0% hits"]}, open(f"{pl}/plan.json", "w"))
        json.dump({"shard": 0, "result": "green", "failed": [], "ran": 1, "tests": 1, "test_s": 1}, open(f"{d}/s0/shard.json", "w"))
        merge(o, pl, [f"{d}/s0"])
        r = json.load(open(f"{o}/result.json"))
        assert r["ccache_hit_pct"] == 50.0 and r["result"] == "green", r
        assert "50.0% hits" in open(f"{o}/summary.md").read() and "| test job" in open(f"{o}/summary.md").read()
        nd = f"{d}/notes"
        os.makedirs(nd)
        json.dump({"fields": {"notes_only": True, "notes_files": 2}, "lines": ["- notes tier: ..."]}, open(f"{nd}/extra.json", "w"))
        finish(nd, "green", "notes", "", 0, 0, 12, "b" * 40, "", "notes")
        r = json.load(open(f"{nd}/result.json"))
        assert r["tier"] == "notes" and r["notes_only"] is True and r["full"] is False, r
        assert "(notes tier: no build, no tests)" in open(f"{nd}/summary.md").read() and "- notes tier:" in open(f"{nd}/summary.md").read()
        # the early path (marks .. build ended the run) keeps the fields
        json.dump({"early": True, "started": time.time()}, open(f"{nd}/plan.json", "w"))
        merge(f"{d}/o3", nd, [])
        assert json.load(open(f"{d}/o3/result.json"))["notes_only"] is True
        self_test_report(f"{d}/rep")
        got = without_passed("[ RUN] a\nsaid by a\n[ OK ] a (1 ms)\n[ RUN] b\n[FAIL] b (2 ms)\n[ RUN] c\n[ OK ] c (0 ms)\n[ RUN] d\n")
        assert got == "said by a\n[ RUN] b\n[FAIL] b (2 ms)\n[ RUN] d\n", got  # (red and unfinished cases keep their names)
    noise = ('src/a.cpp:275:9: warning: missing initializer [-Wmissing-field-initializers]\n  275 |   return {false, error.empty() ? "x: error: y" : error};\n'
             '      |   ^\n[7/9] Building C object error.c.o\n')
    log = noise * 100 + ("FAILED: [code=1] t.cpp.o \n/usr/bin/c++ " + "-D" * 900 + "\nIn file included from t.cpp:5:\n"
                         "TestHarness.h:126:5: error: expected primary-expression before 'do'\n  126 |     do {\n") + noise + "ninja: build stopped: subcommand failed.\n"
    got = build_errors(log)
    assert got[0].startswith("FAILED: ") and "TestHarness.h:126:5: error: expected primary-expression before 'do'" in got, got
    assert got[-1].startswith("ninja: build stopped") and len(got) < 12 and max(map(len, got)) <= 400, got
    for line in ("ld.lld: error: undefined symbol: sf::x()", "a.o: undefined reference to `x'", "b.cpp(12): fatal error C1083: no such file",
                 "c++: internal compiler error: Killed (program cc1plus)", "x.cpp:1:2: fatal error: y.h: No such file or directory"):
        assert build_errors(noise * 60 + line) == [line], line
    assert len(build_errors("a.cpp:1:1: error: x\n" * 500)) == 150
    assert build_errors(noise * 60) == [x[:400] for x in (noise * 60).splitlines()[-60:]]  # nothing known in it: the end of the log
    print("verdict.py self-test ok")
    return 0


def self_test_report(d):
    """Two red unit bundles and one flaky test in ONE job (run 52082164721 showed one bundle's output of two)."""
    root = "/home/runner/work/SculptForge/SculptForge/"
    log = "\n".join([
        "        Start  10: bundle_a", " 1/3 Test  #10: bundle_a .......***Failed  206.57 sec",
        "[ RUN] quiet", f"  FAILED {root}tests/x.cpp:1: not of a red case", "[ OK ] quiet (1 ms)",
        "[ RUN] pen", "== groove", f"  FAILED {root}tests/a.cpp:397: most < 0.1f", f"  FAILED {root}tests/a.cpp:397: most < 0.1f", "[FAIL] pen (4659 ms)",
        *["noise"] * 500,
        "        Start  18: bundle_b", " 2/3 Test  #18: bundle_b .......***Exception: SegFault  2.00 sec",
        "[ RUN] clay", "  EXCEPTION: bad_alloc", "[FAIL] clay (5 ms)", "[ RUN] crasher",
        " 3/3 Test  #20: ui_shaky .......***Failed    3.00 sec", "FAIL m.sfui:6: x", "",
        "rerunning 3 failed test(s) once", " 1/2 Test  #10: bundle_a .......***Failed  111.15 sec",
        "[ RUN] pen", f"  FAILED {root}tests/a.cpp:397: most < 0.1f", "[FAIL] pen (3786 ms)",
        "flaky: ui_shaky passed after retry (m.sfui:6: x)",
        "== 3 run, 0 cached, 2 failed, 1 flaky", "FAILED: bundle_a", "FAILED: bundle_b"])
    r = report(log, f"{d}/s0", ["bundle_a", "bundle_b"])
    assert r["fails"] == ["bundle_a: [FAIL] pen", "    FAILED tests/a.cpp:397: most < 0.1f", "bundle_b: [FAIL] clay",
                          "    EXCEPTION: bad_alloc", "bundle_b: [CRASH] crasher (started, no result: ***Exception: SegFault)"], r
    assert r["flaky"] == ["ui_shaky passed after retry (m.sfui:6: x)"], r
    assert report(log, f"{d}/s1", ["gone"])["fails"] == ["gone: no result line, no failed case in its output (see the job's log)"]
    hung = ("13/232 Test #1316: ui_matrix ....***Timeout 180.02 sec\n\n== 232 run, 0 cached, 1 failed\n"
            "2/3 Test #1316: ui_matrix ....   Passed   46.63 sec\n"
            "::warning::over budget under load only: ui_matrix 180.0 s in the run, 46.6 s alone (not counted)\n")
    assert report(hung, f"{d}/s1", ["ui_matrix"])["fails"] == [
        "ui_matrix: ***Timeout 180.02 sec, no failed case in its output (see the job's log); alone: 180.0 s in the run, 46.6 s alone"]
    plain = " 1/1 Test  #26: shade ....***Failed    5.60 sec\nturned: 213\n  FAILED tone map 0\n"
    assert report(plain, f"{d}/s1", ["shade"])["fails"] == ["shade: FAILED tone map 0"]
    os.makedirs(f"{d}/plan")
    json.dump({"n": 1, "regex": "x", "started": time.time()}, open(f"{d}/plan/plan.json", "w"))
    report(log, f"{d}/s0", ["bundle_a", "bundle_b"])
    for result, failed in (("red", ["bundle_a", "bundle_b"]), ("green", [])):
        json.dump({"shard": 0, "result": result, "failed": failed, "ran": 3, "tests": 3, "test_s": 9}, open(f"{d}/s0/shard.json", "w"))
        merge(f"{d}/out", f"{d}/plan", [f"{d}/s0"])
        text = read_text(f"{d}/out/summary.md")
        assert text.startswith(f"## T0 {result.upper()} `aaaaaaaa`"), text
        assert "- passed only on retry: ui_shaky" in text and "bundle_b: [FAIL] clay" in text and "tests/a.cpp:397" in text, text
        assert read_json(f"{d}/out/result.json")["flaky"] == r["flaky"]


def main(argv):
    if argv == ["unpassed"]:  # (a filter: stdin -> stdout, tools/ci/t0.sh)
        sys.stdout.write(without_passed(sys.stdin.buffer.read().decode("utf-8", "replace")))
        return 0
    if argv[:1] == ["--self-test"]:
        return self_test()
    if argv[:1] == ["finish"] and len(argv) >= 11:
        finish(*argv[1:])
        return 0
    if argv[:1] == ["report"] and len(argv) >= 3:
        report(read_text(argv[1]), argv[2], argv[3:])
        return 0
    if argv[:1] == ["ccache"] and len(argv) >= 6:
        ccache_extra(argv[1], int(argv[2]), int(argv[3]), int(argv[4]), int(argv[5]), argv[6] if len(argv) > 6 else "")
        return 0
    if argv[:1] == ["build-errors"] and len(argv) >= 2:
        print("\n".join(build_errors(read_text(argv[1]), int(argv[2]) if len(argv) > 2 else 150)))
        return 0
    if argv[:1] == ["merge"] and len(argv) >= 3:
        return merge(argv[1], argv[2], argv[3:])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
