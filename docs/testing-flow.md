# Testing flow

Each assurance is paid for once, by the cheapest machine that can give it. Before this flow, one change was tested
four times: by the agent, by the merger's full local ctest, by CI on main, and by CI again on the release bump.

| tier | when | where | what | target |
|---|---|---|---|---|
| **T0 impact** | every agent commit | GitHub Actions (the PC only for `SF_PC_PRIO=1`) | build + the tests the change can break | < 1 min |
| **T1 batch** | once per merge batch | the PC, while T2 runs | the whole suite, -j10 on the GPU, test cache on | < 5 min |
| **T2 platforms** | once per merge batch | CI on the branch `staging` | every platform, VFX Reference Platform, Blender | the gate for main |
| **T3 nightly** | once a day | CI (scheduled) + the PC | label `nightly`: benchmarks, stress, heavy meshes, floor-tier perf | |

## Tiers: pay for accuracy where it decides something

| tier | when | what | replay of 98 Actions T0s (11-11) |
|---|---|---|---|
| **push** | every push while working: `SF_T0_TIER=push` on the T0 runner (ref `t0/push/<branch>`) | impacted.py's direct picks (build graph, own files, hand map, name words) + `PUSH_SMOKE` (start, open a model and sculpt on the real frame loop, undo, save and open a project) + `marks` + `stale_tree` | tests 331 -> 161 s median; 0 failures left for READY |
| **notes** | automatic: a diff of only `changes/`, `docs/` and `website/` that no test or the app reads (`tools/ci/t0_notes.py`) | marks, the guide site, T0's guards and the Python-only tests impacted.py picks for such files (note fragments, tour, guide menu paths, public email, brush packs, betas, stale tree). No configure, build or tests; about 2 minutes. `result.json` says `"tier": "notes"` | the same checks the train and ready.sh use for notes |
| **ready** | before READY (the default) | the T0 below: smoke incl. the mode matrix shards and the monkey, the changed areas, co-changed UI tests | the verdict a reviewer reads |
| **batch** / **nightly** / **release** | T1 + T2, T3, release stage | the whole suite; nightly labels, floor benches; packages | unchanged |

**Notes tier.** `docs/guide/`, `docs/help-search/`, `docs/legal/`, `docs/supporters.txt`, `website/founding.json`, a page a test reads, or any
path named in `tests/`, `src/`, `cmake/` or `CMakeLists.txt` is not notes-only: the whole T0 runs. ready.sh does not trust the run's
`notes` flag: it classifies the diff again with `origin/main`'s copy of `t0_notes.py` and refuses a notes-tier green on a diff that is not notes-only.

**Reuse by code tree** (`~/Work/.sf/t0-ci.sh`, `t0-trees.py`, `state/t0-trees.tsv`). The code tree is `git ls-tree -r` without `changes/`, `docs/` and
`website/`, hashed. A commit whose code tree and base code tree equal those of a commit with a real green READY-tier T0 reuses that verdict: no run
starts, the notes checks run on the commit itself (about 20 s), and the READY line says `reused from <sha> run <id>`. Never reused: `SF_T0_FULL=1`,
`[t0 full]` in the subject, the push tier, release branches, uncommitted work, rows older than 72 h, or a difference in a file the app or a test reads.
Rows are written only from a result downloaded from a finished run. `SF_T0_NO_REUSE=1` runs it anyway. The Windows/macOS CI run starts at READY.

**Compiler cache.** `build.log` of every run carries `ccache -s` before and after the build; `result.json` and the run summary carry
`ccache_hit_pct`, size, cap and cleanups. Measured 12-19 on 8 runs: the cache restored from main is about 303 MB of the 500 MB cap and no run showed a
cleanup, so the cap is not what makes a build slow; a branch that touches a core header misses about half the objects (14-20 min), others hit 88-99%.

A push-tier result says "push tier: not a READY verdict" and is never cached as a verdict. A green READY verdict is
kept by tree hash and base tree hash in the T0 runner's verdict log: a squash, a reworded commit or a re-push
of the same tree on the same base reuses it (`SF_T0_FRESH=1` runs it again). Known flakes go in
`tests/quarantine.txt` with an owner, a date and a follow-up task (optionally one case, `[monkey 1064]`: another case of
the test still blocks, and every quarantined failure names its FAIL lines): they don't block until then, and block again after it.
The rerun of failed tests has a time limit of its own (`rerun_limit` in `tools/test/run.py`): one that runs out is reported as `timed out on
the rerun`, and the first failure stands.
`tools/test/replay_selection.py RESULTS.tsv` (the T0 runner's log of past runs) replays past runs through a selection change before it lands.

## T0: what can this change break?

`tools/test/impacted.py` turns the changed files (branch vs `origin/main`, plus uncommitted ones) into a
`ctest -R` regex:

1. **build graph**: `build.ninja` plus `ninja -t deps`, so headers count. A file maps to the objects that include it,
   then to the libraries and programs that link them, then to the tests that run those programs. A core header
   reaches every `sculptforge_tests` shard, `sculptforge-cli` and the Python API.
2. **a test's own files**: the script it runs, any file its command names, and that file's folder.
3. **UI data**: scripts that name a changed `tests/ui/data` file.
4. **hand map** (top of impacted.py): docs, site, release scripts, note fragments, packaging.
   **site readers**: a changed `website/` file also picks every test whose source (`tests/`, or a `tools/` script a test
   runs) names it by path or file name, and a path built at run time (`"website/" + url`) through the URL in the
   headers the test includes (retro 79: a reworded `support.html` turned `test_support` red on main).
5. **app changes** (every UI test runs the app, so the graph alone would pick all of them): UI tests whose name
   shares a word with the changed file (`PanelMicro.cpp` picks `ui_micro_levels`), UI tests changed in the same
   commits as it in the last 600 commits, and a smoke set.

`marks` (the IP check) always runs. CMake files mean everything runs (`.`). `-v` explains each pick.
Run it with `~/Work/.sf/t0.sh`: it runs on GitHub Actions (below); the PC only builds and runs T0 for `SF_PC_PRIO=1`
(there `pc.sh` runs impacted.py against the PC's build graph, then the tests through `tools/test/run.py`).

### T0 on GitHub Actions

`~/Work/.sf/t0.sh` (the default; never with `SF_PC_PRIO=1`; `SF_T0_CI=0` skips it) runs T0 on GitHub's free runners,
so branches test in parallel instead of queueing for the PC. `~/Work/.sf/t0-ci.sh <worktree>` pushes the worktree's state to `t0/<branch>` (uncommitted work
as a temporary commit; the worktree is not touched), waits for `.github/workflows/t0.yml`, prints the same lines as
`t0.sh` and exits 0 green, 1 red, 3 unavailable (t0.sh then uses the PC only if nobody waits for it, else the laptop); it deletes the `t0/` ref after. Results
stay in `~/Work/.sf/t0-ci/<worktree>/`.

### PC flow guards (11-10: 13 branch T0s and a daytime bench jammed both PC slots for hours)

- `pc.sh` refuses a branch T0 (`SF_T0=1`, exit 7, "use t0-ci.sh") unless `SF_PC_PRIO=1` (release stage, security), `--shots` or `--bench`.
- A whole-PC job (`bench.sh` PC rows, `win.sh run`) holds the slots only 00:30-06:30 local, or when no `pc.sh` job waits; otherwise it queues behind them (`SF_WIN_NOW=1`: by hand).
- A `SF_PC_PRIO=1` job always goes first, past a draining or between-run bench; whole-PC runs step behind it.
- Queue watchdog (`pcq.sh alerts`, every minute while the queue is active): a job waiting > 45 min (PRIO > 10 min) wakes the coordinator once, with the queue table.
- `spawn.sh` starts agents on Sonnet (`--opus` for hard design or perf work); the model is a column of `agents.tsv`.
- `tidy.sh --apply` closes the herdr pane of an idle agent whose branch is merged and whose REPORT.md says done.

- The run (`tools/ci/t0.sh`): `check_marks`, the gallery gate (a diff touching `tools/brush-gallery/repo/` must already match the
  public gallery repo: `tools/ci/gallery_gate.sh`), a Ninja build, impacted.py against the merge base with `origin/main`,
  the picked tests through `run.py` on the CPU (Mesa llvmpipe, `SDL_VIDEO_DRIVER=offscreen`, `SF_TEST_BUDGET=150`;
  `GITHUB_ACTIONS` gives the in-test time limits their CI slack).
- **A full run fits**: all ~390 tests finish in about 10 minutes on a runner, as long as the warm UI servers
  (`tools/test/warm_ui.py`) stay small. They keep memory from each script they run, so a server is replaced after 60
  scripts or 2 GB (`SF_UI_SERVER_RUNS` / `SF_UI_SERVER_MB`; test `test_warm_ui`). Before that, a full T0 ran two servers
  to 15 GB on the 16 GB runner and the kernel's OOM kill ended the job (exit 143, no artifact). The log prints memory and
  tests done every minute, and on a SIGTERM what held the memory. `[t0 full]` in the tip commit's subject forces every
  test, the proof that a full run completes.
- **The stage reuses a full T0** (ci-trim, 12-12): `result.json` has `full: true` when the run was green on every test (`[t0 full]`, or a
  change that picks everything; never the push tier). On a full `workflow_dispatch` of ci.yml (the merge queue's staging batch) the
  `Changes` job's step `t0` (`tools/ci/t0_reuse.py`) looks for a finished t0.yml run on a `t0/<branch>` ref (not `t0/push/`, at most 72 h
  old, this repository) whose head commit has the SAME TREE as the staged commit, and whose `t0-result` is green, full, ready tier and
  that run's own sha. Found: the four `Linux x86_64` test shards drop out of the build matrix and the stage output prints
  `T0: reused T0 <run id> for tree <hash>: shards Linux x86_64 (1/4) to (4/4), each by name, skipped`. Not found, or one byte different:
  `T0: no T0 reused ... every job runs (why)`. Never dropped: ARM64, macOS, Windows, the VFX legs, Blender, Oldest Linux, Trademarks,
  packaging (T0 is Linux x86_64 only). To get a reusable run, run the batch's T0 on its final tree before staging:
  `SF_T0_FULL=1 ~/Work/.sf/t0-ci.sh <batch worktree>` (the same tree under a `[t0 full]` commit). The rule is checked by
  `tools/release/check_workflows.py` (the step runs only on a full dispatch, can't be continue-on-error, the matrix stays whole) and
  `tools/ci/t0_reuse.py --self-test` (same tree reuses; a different tree, a red, partial, push-tier, old, expired, foreign or
  other-sha run reuses nothing). Difference to know: T0 runs the UI tests on SDL's offscreen driver (768 lines, UI scale .85), ci.yml's shards under Xvfb (1080 lines, scale 1.0); a filter run plays on ci.yml's screen, one with pictures (`SF_T0_SHOTS=1`) offscreen.
- **Branch Windows + macOS CI starts at READY** (12-22; it started after every green T0 before, and 36 of 87 runs were for a commit that never
  got a READY): `ready.sh` starts one `ci.yml` run for the sha when that green run is the only thing it still refuses on, prints the run id and
  the command to wait on, and gives READY on the next call after it is green. One run per sha: a run on the sha or on a commit containing it
  counts, two calls at once start one, a start that fails can be tried again. A platform diff gets the full matrix on the sha itself and is
  refused until that is green; any other diff is tested merged with `main`, as T0 does, on `t0/full/<branch>` (no T0 runs for that ref).
  `ready.sh --static` and `--verify` start nothing. While a release runs the start waits (`stage-queued.sh`).
- **Always green**: the job is `continue-on-error` and the script never fails, so a red T0 emails nobody. The verdict
  is the run summary and the artifact `t0-result` (`result.json`: green/red, stage, failed tests; `failed.txt`:
  LastTestsFailed + FAILED lines; `output.txt`: `ctest --output-on-failure` on the failed tests).
- **Jobs** (11-27, T0 under 30 minutes): `build` (marks, gallery gate, the build, test selection, and the split of the tests over
  runners by measured duration: `tools/ci/shard.py` with `tools/ci/test_costs.json`), then `test` (a matrix of N runners, sized by
  the plan, each downloads the build as the artifact `t0-tree` and runs its share) and `iwyu` (iwyu_lite on the changed C++ files)
  side by side, then `verdict` (`tools/ci/verdict.py` merges them into the artifact `t0-result`, the same `result.json` and
  `summary.md` as before, plus `tests_run`, `shards` and `times.tsv`). A run with few tests plans one test job. A test job that
  dies leaves no verdict (t0-ci.sh reruns the failed jobs once). Each job has its own `timeout-minutes`.
  The unit groups run only the changed areas' cases, so they are costed by those areas (the file's `area:` entries).
  Refresh the costs, only from runs of every test: `python3 tools/ci/shard.py costs ~/Work/.sf/t0-ci/<wt>/times.tsv > /tmp/c && mv /tmp/c tools/ci/test_costs.json`
  (t0-ci.sh keeps `times.tsv` in the results folder).
- **Cache**: every push to main builds once and saves `ccache-t0-linux.<commit>` (main's own CI mostly reuses
  staging's run and builds nothing, and a `t0/` ref can only read its own and main's caches). A `t0/release/**` run (a release
  batch's T0, repeated all day) also saves `ccache-t0rel-linux.<commit>` when its build missed more than 10% of the compiles, and
  restores its own first, then main's. Other `t0/` runs only restore.
  **The line's cache**: a long-lived line of work that changes widely used headers misses main's cache (12-29: 45 % hits, 20-minute builds).
  `t0-line-cache.yml`, started by hand on main with the line's agreed commit, builds it once and saves `ccache-t0line-linux.<commit>`. Set the
  repository variable `SF_T0_LINE_SHA` to that commit after the run is green: T0 runs whose branch contains it start from that cache.
  Nothing else may read it (`tools/ci/check_line_cache.py`, ctest `ci_line_cache`). When the line moves: a new run, the variable, then
  `tools/ci/prune_caches.py ccache-t0line-` for the older one.
- **Locked down** (`tools/release/check_workflows.py`): pushes to main and `t0/**` only, `contents: read`, no
  secrets, pinned actions; other branch-push workflows ignore `t0/**`.
- A branch older than t0.yml gets it (and `tools/ci/t0.sh`, `shard.py`, `verdict.py`, `test_costs.json`) from origin/main in one extra commit, "t0-ci overlay";
  the tests are still picked from the branch's own files.
- The PC stays for GPU-specific checks (it runs the D3D12 GPU path), T1 and release staging.

## Fast tier and full matrix (cto 12-19: push-to-green from ~3 h to 10-15 min)

Why it was slow: each push cost ~245 job-minutes (T0 ~95 over 11 jobs, ci.yml ~150 over 20) against a pool of 40, so a burst of pushes queued
for hours. The cure is fewer jobs per push, not faster ones: **~31 jobs became 1**.

**Fast tier = T0 (t0.yml), one job.** `tools/ci/t0.sh` plans the tests as before, then:
- the picked set is estimated (`tools/ci/shard.py`, `test_costs.json`, 4 tests at a time) at **<= 8 min** on one runner and the build plus
  those tests fit 20 min (the job's 26 less setup and iwyu): the build job runs the tests itself, and `iwyu_lite` too when a C++ file changed
  (`SF_T0_INLINE_S`, `SF_T0_INLINE_TOTAL_S`).
  No test matrix, no artifact upload, no verdict job: the build job writes `t0-result` (output `final`). **One job per push.**
- a larger set: **at most 3** test runners (`SF_T0_MAX_SHARDS`), then the verdict job. Every test (`[t0 full]` in the subject, or a diff that picks them all) and `t0/release/**` get 8 and never run inline.
- a notes-only diff, or a run that ends red in the build job (marks, guards, configure, build): the build job's own verdict, also final.
- `iwyu_lite` runs when a `src/` or `tests/` C++ file (`.cpp`, `.cc`, `.h`, `.hpp`) changed: the build uses the precompiled standard headers,
  which hide a missing standard `#include` in a `.cpp` (the 0.13.11 `std::memcmp` break), and the oldest-Linux job runs only on the full
  matrix, after the merge. Inline it costs seconds.
- `result.json` has `jobs` (runner jobs this push used: 1, or build + test jobs + iwyu + verdict) and `wall_min` (the run from the build
  job's start, queue not included; `total_s` is the same in seconds).
- A crashed build job leaves no `final`, so the verdict job still runs and says "no verdict" (t0-ci.sh reruns). Budgets, timeouts and
  thresholds are unchanged (the build job's 45 minutes cover the build plus the inline run; a cold build with a long set goes to runners).

**ci.yml: two tiers.**

| run | tier | jobs |
|---|---|---|
| pull request push | **fast**: Linux x86_64 (4 shards) + Trademarks | ~4 |
| pull request that touches platform paths, or `full-ci` label | **full** | ~20 |
| push to `main` (the rolling run) | **full** | ~20, once per newest sha |
| nightly (07:41 UTC, `schedule`, main's tip) | **full** | ~20 |
| `workflow_dispatch` (merge queue's staging batch) | **full** matrix, as before | ~20 |

- **Platform paths** are `tools/ci/platform_paths.txt` (read from the PR's base, so a PR can't narrow it): `CMakeLists.txt`, `cmake/`, `packaging/`,
  `third_party/`, `.github/`, `android/`, the GL/SDL/window/per-OS files of `src/app` and `src/render/GL.*`, `.mm` files. A diff line adding or
  removing `_WIN32`, `__APPLE__` or `__ANDROID__`, or a change list the compare API can't give (300+ files, an error), is full too.
  Not platform (`tools/ci/platform_filter.py`, `-`/`+` lines of the list; self-test `python3 -I tools/ci/platform_filter.py --self-test`): a `third_party/` licence, notice, readme, `.md`, `.txt` or `.json`
  file that CMake doesn't name (`install(FILES ...)`, `file(READ ...)`, a folder glob), and a `CMakeLists.txt` diff whose every changed line is `sculptforge_ui_test(`, `add_test(`, `set_tests_properties(` or a `#` comment; a further line of an `add_test(` / `set_tests_properties(` call counts too when the hunk shows the whole call, nothing in it or above it names a platform, and no `if()` open at that place in the base's `CMakeLists.txt` does. The run says why (`::notice::full matrix: ...`).
- **Full** = Windows, macOS, ARM64, Linux x86_64, oldest Linux headers, VFX Reference Platform, Blender add-on. `vfxpy` (a PR that changes Python
  under `tests/`, `tools/`, `scripts/`) still runs the VFX legs on its own, as before.
- **Concurrency**: a newer push cancels a branch's run, never main's: a main run that started finishes (the daily cut and `release.sh wait_run` read it, and a
  release bump reuses its parent's). GitHub keeps one waiting main run and replaces it by the newer sha, so in a burst of merges the first and the newest sha run.
  The nightly has its own group. A push to main is compared with the last main commit whose run **passed** (`full_reuse.py --last-green`), not with the push
  before it: that one's run may have been replaced or red, and a docs or site push on top would then be green without a test. A push that only changes
  the hourly numbers (`website/stats/*.json`) starts no run.
- **Tree reuse** (`tools/ci/full_reuse.py`, same rule as T0's reuse by code tree): a push to main or the nightly whose commit TREE equals the tree of an
  earlier successful `ci.yml` run whose jobs prove a whole full matrix passed (Windows 8/8, macOS, ARM64 4/4, Linux x86_64 4/4, oldest Linux, both VFX
  builds, Blender) runs nothing: the `Changes` job says `full matrix not run again: tree <hash> passed in full in run <id>`. `python3 tools/ci/full_reuse.py --sha <sha>`
  prints that run for any sha (exit 1: none): the daily cut asks it, because a reused main run has skipped jobs. A fast-tier run or a run that itself reused is never proof.
- Fork pull requests are unchanged: `pull_request` with a read-only token and no secrets, held for our approval; the full matrix needs the same approval.

**The gate** (cto and merge-0106, 12-19):
- **Merging to main** needs a fast-tier green (T0 on the branch, the READY row), plus the review rows `riskclass.py` requires for the branch's class
  (`riskclass.py check` exits 0), plus, only when the diff touches platform paths, a green full matrix on the branch (the run above starts by itself).
- **A release** needs a full-matrix green on the exact release tree. The daily cut script (merge-0106's) takes the newest main sha for which `full_reuse.py --sha` finds one,
  tags it and promotes. Main's rolling run is where a Windows-only break on a non-platform path shows up; a red there is reverted, never shipped.
- The nightly full run on main's tip bounds how long a break can sit unseen even when pushes pause or cancel each other.

### Filter runs: a targeted `ctest -R` on a GitHub runner

When the question is "does this test (or these few) pass on Linux", not "is my branch ready", skip the PC queue:
`SF_T0_FILTER='<ctest -R regex>' [SF_T0_EXCLUDE='<-E regex>'] ~/Work/.sf/t0-ci.sh <worktree>`. It pushes the worktree's HEAD to
`t0/filter/<branch>` with one extra commit that adds `.t0-filter` (the regexes; never in the branch's own tree), t0.yml builds as usual
(compiler cache) and runs only those tests on Linux (under Xvfb at 1920x1080, as ci.yml), then prints pass/fail per test and exits 0/1.
- **Guards** (`tools/ci/t0_filter.py`): the regex must match at least 1 test (a typo is red, not a green run of nothing), more than 400
  means "use the plain T0" (refused), and the regexes reach ctest as program arguments, never through a shell.
- **Never a READY verdict:** tier `filter` in `results.tsv` and `result.json`; `ready.sh`, `mergeq`, the land check, the train tick and
  `t0_reuse.py` ignore it. Use the plain T0 for READY.
- **Pictures:** `SF_T0_SHOTS=1` with the filter brings the tests' pictures back (committed work only, at most 300 MB a test job). A UI test
  registered without `--size` also runs at 1440x900 and 2880x1800 there, so its pictures need no CMake entry. The runner draws in software: right for panels and layout, not for judging GPU shading.
- Use the PC (`pc.sh`) for what a GitHub runner cannot do: Windows-native, bench, GPU, the floor.

### READY by reuse: a docs or guide commit on top of a green T0 (cto 12-20)

A commit X whose first-parent chain reaches P, a commit with a **real green full or ready T0** in `results.tsv` (never a filter, push, notes or
guide row, and never typed by hand), and whose delta `diff(P..X)` is only notes or only guide, needs no new T0, just one cheap run on X:
- **notes delta** (changes/, docs/, website/ that nothing built reads, `t0_notes.py classify`): `SF_T0_TIER=notes ~/Work/.sf/t0-ci.sh <worktree>`
  pushes `t0/notes/<branch>`: the notes tier (marks, guide site, the Python-only checks), no build.
- **guide delta** (docs/guide and the generated website/guide, plus changes/ and plain notes files; `docs/guide` is compiled into the app by
  embed_guide, so it is never notes-only): `SF_T0_TIER=guide ~/Work/.sf/t0-ci.sh <worktree>` pushes `t0/guide/<branch>`: tier `guide` = a real app
  build, the notes checks, and exactly `guide_regex()` of **origin/main's** `tools/ci/t0_notes.py` (the guide tests and every UI test whose script opens
  the guide window; the list is frozen in `GUIDE_UI_TESTS` and the self-test fails when it goes stale). Not `full`, never fed to `t0_reuse.py`.
- Anything else in the delta (a code file, docs/legal, supporters.txt, founding.json, tests, a merge that brings main's code) is a normal T0.
- Both runs are throttle-exempt (t0-throttle.sh). `ready.sh` finds P itself, judges the delta with origin/main's classifier, and prints
  `reused <P8> + notes|guide <run>` in the READY line; without such a pair it asks for the normal T0.

## Brush and tool promises (geometric invariants)

Every brush and tool states a promise in its description or the guide ("only cuts", "keeps the volume", "a clean
sharp edge"). `tests/test_geom_invariants.cpp` checks each one on dense curved meshes (a 1.3M-triangle sphere and a
saddle, never a flat plane alone: a plane cut on a plane hides the defect), with the checks in `tests/GeomInvariants.h`:

- **Direction**: cut-only = no vertex rises along its normal (`maxRise`), build-only = none sinks (`maxSink`).
- **Clean edges** (`edgeOutliers`): in the falloff ring (0.6 to 1.1 radii from the nearest dab) the umbrella of the
  displacement (a vertex's move minus its ring's mean move) stays under 0.25 mean edges; the base surface cancels,
  so a spike, a speck or a stair-step scores its height in edges. A round tip's one-dab profile never climbs going
  outward (`radialProfile`: a ring or a terrace). The artist close-ups (tools/qa/closeup.py) use an absolute
  umbrella rule (> 0.6 mean edges and > 3x the ring median) on app meshes, where there is no before.
- **Everything**: no NaN, no triangle turned against all its neighbours (`invertedFaces`), nothing moves outside the
  brush, the X mirror holds (`symmetryError`), all under two crossing pen strokes (pressure 0.2 to 1 and back).
- **Tools**: remesh, decimate, booleans and Cut stay closed, face outwards, on the form and within 1% of the volume;
  Smooth removes relief and keeps the volume; a mask holds what it covers.

A library brush gets its `<name>_invariant` test by itself: its promise is read from the recipe (Scrape and Crisp
Flatten cut, Clay and Fill build, a texture or alpha skips the edge check). For a new brush type, a new tool or a
new promise: add the case to `promiseOf` or a `*_invariant` TEST, run it on main first and see it fail on the
defect it is meant to catch. A red found on main is filed as an issue and listed in `kKnown` with it: the test
prints KNOWN and stays green, and turns red once it passes. A fix must flip its known-red to a normal test: the
fixing branch deletes its `kKnown` line in the same commit, so the test guards the fix from then on.
ready.sh refuses a brush or tool branch (~/Work/.sf/brush-paths.txt) without added test lines naming an invariant.

## Areas: test the part you touched, the whole once per batch

`tests/areas.map` is the one map. Eight areas: **sculpt** (brush engine, strokes, masking, paint, input, performance),
**mesh** (remesh, cut, crease, levels, tube, parts, UV), **cloth**, **ui** (shell, panels, menus, gizmos), **render**,
**io** (formats, projects, bridges, packs), **ai** (generation, links, updates), **site** (i18n, docs, release and CI
tooling, repo checks). Its sections map ctest names (`[tests]`), `tests/test_*.cpp` files (`[units]`) and source paths
(`[paths]`); `[smoke]` is the cross-area set (start, open, stroke, save/load, a UI shot, mode matrix and monkey);
`[core]` lists the paths that mean everything.

- **Labels**: cmake/TestAreas.cmake gives every ctest entry exactly one label `area_<name>` (plus `smoke`).
  `ctest -L area_cloth` is the cloth tests, `ctest -L smoke` the quick set; `tools/test/affected.py --area cloth` prints the
  names. The `sculptforge_tests` shards are area `unit`: their TEST cases belong to the area of their file (`[units]`) and
  `SF_TEST_AREA=cloth,ui` (or `--area`) makes every shard run only those cases. `test_areas` fails for a test, a unit
  file or a smoke name the map doesn't cover (add a line; the globs cover most new tests), so every test has one area.
- **T0 = smoke + the changed files' areas + impacted.py's direct picks** (tools/test/affected.py `--merge`; t0.sh, pc.sh and
  tools/ci/t0.sh call it). A branch that touches one area runs that area's tests (a broad area, over 40 tests, only its unit
  cases and the smoke set: its UI tests are impacted.py's picks; `affected.py --area sculpt` or `ctest -L area_sculpt`
  runs them all), and not the other areas' tests. A CMakeLists.txt edit that only registers tests counts as those tests' area.
- **Everything runs** (`.`) for a [core] path (CMake beyond test registrations, the harness, the map), a src/core or tests header included by
  30+ files (Document.h, Mesh.h, Json.h ...; app and render headers are the build graph's), or a path no `[paths]` line covers. Nothing is skipped
  or weakened by areas: a flaky test stays in its area and is listed in tests/flaky.md; T1 and the batch stage run every test.
- **The full suite runs once per release batch**: `merge-batch.sh` stages the batch (CI on `staging` and `t1.sh` on the PC,
  both the whole suite). `t1.sh` logs a green run on a clean tree in `~/Work/.sf/t1/green.tsv`, and `release.sh X.Y.Z --stage`
  skips its own T1 when the bump commit only adds release paperwork to a commit logged there
  (`tools/release/paperwork_only.py`, the rule CI's reuse uses; `SF_T1_FORCE=1` runs it anyway). It does the same for the
  full CI on `staging` (`ci_reused`: the batch commit's CI passed, so `SF_STAGE_CI_REUSED` makes merge-queue.sh skip the
  second dispatch). The push to `staging` still happens, for its Packages run. The bump costs paperwork checks, not a second
  suite; the bump's own tests (What's New, guide, notes) run in step `check`. The bump pins `tests/ui/whats_new.sfui`, which
  paperwork_only.py now allows line by line (version, comment, expected texts); before, every real bump failed that check.
  Floor benches stay with `bench.sh`.

## T1 and T2: one batch, two machines at once

The merger (`~/Work/.sf/merge-batch.sh`) merges the green branches, then calls
`scripts/merge-queue.sh staging --with ~/Work/.sf/t1.sh HEAD`:

- the batch commit is pushed to `staging` and the full CI runs there (`workflow_dispatch`, `full=true`);
- at the same time, `t1.sh` runs the whole suite on the PC;
- when both are green, main fast-forwards to exactly that commit. When either is red, main doesn't move.

The PC runs one job at a time, build and tests together. A build overlapping another job's tests drove the
load to 65 on 12 threads and the compiler crashed. Each worktree fetches and builds its own dependencies
(`/root/wt/<name>/fc`); ccache (`CCACHE_BASEDIR=/root/wt`) is shared, so another worktree's objects are cache hits.

CI on main then doesn't build it all again. The `Changes` job sees that this exact commit passed a full run on
staging, with both VFX jobs green, and passes as reused. The merger no longer runs a local full ctest. The release
packages (packages.yml) are built on staging beside CI; main's tip gets a nightly Packages run, a push to main none. A release
batch carries the bump commit (`RELEASE=X.Y.Z ~/Work/.sf/merge-batch.sh ...`, docs/releasing.md), so its packages
are the ones the release publishes.

## Release: the bump reuses CI (or rides in the batch)

`scripts/release.sh` step `ci` used to wait about 20 minutes for CI on the bump commit. That commit only adds
paperwork to a commit CI had already passed. `tools/release/paperwork_only.py BASE HEAD` checks this file by file
and line by line: the version lines, CHANGELOG, Markdown docs, the generated site, deleted fragments. Anything else
fails safe. When the check passes, step `ci` and release.yml (job `locate`) take the earlier commit's CI result.
On main, a newer push never cancels a run that is still going (ci.yml `concurrency`), so that earlier result exists. The
bump's own Packages run still has to pass, because the version is built into the app. Step `check` runs the bump's
own tests (What's New, the guide, notes) on the bumped tree.

## tools/test/run.py: cache, flakes, budget

Every tier runs ctest through `tools/test/run.py --build build [-- ctest args]`:

- **Nightly** tests (label `nightly`) run only when the ctest arguments select them (`-L nightly`).
- **Test cache** (`--cache DIR`, `$SF_TEST_CACHE`; the PC keeps `/root/.cache/sf-test`): every test gets a
  fingerprint, a hash of everything it can read. That covers its program, every file or folder its command names, the app's assets and
  test data for app tests, `tests/data` for the unit tests, its ENVIRONMENT, and the `SF_`, `SCULPTFORGE_`,
  `SDL_` and GL driver variables. Script tests that nobody listed in `READS` hash every tracked file. A fingerprint
  that passed on the first try is skipped next time, so a rerun of the full suite runs only what changed. The cache
  is never used on CI, and the nightly run on the PC runs everything without it once.
- **Flakes**: failed tests run once more (of a `sculptforge_tests --nightly` entry only the cases that failed; all of it after a crash;
  a timeout never). A test that passes on the rerun is logged as `flaky: name passed after retry (<its first failure line>)`
  (the stage summary and `~/Work/.sf/logs/flaky.md` carry that reason), added to
  `tests/flaky.md` (by pc.sh, t0.sh and t1.sh), and doesn't fail the run. A test listed there twice gets the label
  `flaky`, and a failure then never blocks a release. Its owner fixes it or deletes it.
- **Crashes** are no flakes: a first try that ended by a signal (ctest's SEGFAULT, "Subprocess aborted" ..., a shell's or a warm UI
  server's crash line, a sanitizer report), or a UI test that broke off without a FAIL line or its own exit line, is red even when the
  retry passes. The retry still runs, to compare: `CRASHED: name (how): crashed, passed on retry: RED`, both outputs in
  `build/crashes/NAME/try-1.txt` and `try-2.txt` (in a T0 result: `ui-fails/`). No quarantine line and no `flaky` label excuses
  one. Timeouts and a lost graphics device are judged as before. A warm UI server that crashes in a script makes that test red too;
  until 12-28 its script was rerun cold and could pass without a word.
- **Second tries stop a landing**: every test job of `ci.yml` uploads what passed only on the rerun (`--second-tries FILE`, also an
  empty list). `scripts/merge-queue.sh` reads them before it moves main (`tools/ci/second_tries.py`): a name that isn't on the
  confirmed list, or a job without its list, leaves main alone and keeps the green commit. After the word for that commit the
  same command goes on without a new CI. (`run --serial` lands by the PR's own checks and has no such stop.)
- **Budget**: a test slower than `--budget` seconds fails the run. For the `sculptforge_tests` shards, each TEST
  case counts on its own.
  A test over budget in the parallel run (full `-j10` load) is run once more **alone** on the same build, a ctest entry
  or one shard case alike. It fails only if it is also over budget alone (a known-slow test: over 1.5× its listed
  seconds). Over only under load prints `::warning::over budget under load only: test, loaded s, alone s` and adds a row
  (date, test, loaded s, alone s) to `~/Work/.sf/state/budget-warnings.tsv` (`--budget-warnings`,
  `$SF_BUDGET_WARNINGS`; written only where that folder exists) for whoever fixes that flake next. One re-run per test,
  the furthest over its limit first; once 3 tests are over alone too it is a real slowdown: the rest fail without a
  rerun. The limit alone is the
  budget itself, so the gate is no looser (0.16.8: one unit case ran 20.9 s against 20 s under load and the 60 min stage reran).
  **On ci.yml the remeasure is its own step.** Each test step gives its verdict first (`--remeasure-later FILE`: pass/fail,
  flake reruns, a `tests: N run, ...` line in the job summary) and lists its over-budget tests; the step "Test budget
  remeasure" (`--remeasure FILE... --time-limit 840`, 15 min of its own on top of the job's 60) runs them alone and ends
  with `remeasure: N over budget` or `remeasure ran out of time: not measured`. Not measured is red (so is a missing
  list): the budget is never skipped silently, and a long remeasure never takes the test verdict with it.
  `tools/release/check_workflows.py` holds the two together.
  **Stage still red on budget only?** `t1.sh` (`--result` of run.py) logs that commit in `~/Work/.sf/t1/red.tsv` and prints
  the rerun: `~/Work/.sf/t1.sh --only-tests a,case:NAME [worktree]` runs just those tests, alone, on the PC (seconds:
  `run.py --only` / `$SF_RUN_ONLY`, no other test) and, green, logs the commit in `t1/green.tsv`, which
  `release.sh --stage` resumes from like any green full run. It is refused unless the tree is clean and the last full
  run of this exact commit was red on exactly those tests and nothing failed. The default is 20 s on the PC's GPU; CI sets `SF_TEST_BUDGET=150` for software OpenGL on
  4-core runners. `tests/slow_tests.txt` lists the tests over budget today, with their PC seconds and a plan for
  each. A listed test may grow to 1.5× its seconds (scaled by budget ÷ 20 on CI), so the list can only shrink. A
  slow test should wait on events rather than fixed frames, use a smaller mesh or texture, be split, or be labelled
  nightly.
- **Shards by time**: `tests/shard_times.inc` lists the TEST cases of 0.5 s or more with their PC seconds; the
  shards take them longest first, each to the shard with the least work so far (tests/test_main.cpp). When a test
  gets much faster or slower, re-run `tools/test/shard_times.py /tmp/sf-pc-*-times.tsv` (`--override` your branch's
  times file with `--match` for the tests you changed).
- **Where the time goes**: `SF_UI_PROFILE=1` makes a UI test print its slowest script lines with real seconds
  (`SF_PC_ENV=SF_UI_PROFILE=1 ~/Work/.sf/pc.sh . -R ui_bake`).
- **Parallel runs** (`ctest -jN`, N > 1): timing checks get CI's slack (`SF_TIME_LIMIT_SCALE=4`, `timeLimit()` in
  tests/TestHarness.h). With `--threads-per-test auto` (pc.sh), each test process gets its share of the cores
  (`SF_THREADS`, core/ThreadPool.cpp), instead of ten pools each the size of the machine.
- **GPU lost**: a failure whose output says the graphics device went away is reported apart (exit 4) and never logged
  as a flake. It is not always the machine: micro strokes made the PC's WSL GPU path (Mesa's OpenGL on D3D12, also
  Windows on ARM) remove the device on every run until 11-17 (BufferSubData into busy texture buffers;
  copies there: render/BufferUpload.h). A test that loses the device there is a bug to isolate, not a test to label away: the render
  matrix's cells fail by name when the context is gone after their frame.
  The same layer still loses the device in `render_check_gpu`'s 1M-triangle orbit and segfaults inside the driver's draw
  call (Mesa 25.2.8, WSL, 11-29: not in `glGetGraphicsResetStatus`, which a context made with reset notification never got to
  answer): the test runs with `GALLIUM_THREAD=0` (CMakeLists.txt), which passed 3 of 3 runs; cause in our uploads not found
  (the staged-copy path for the mesh's index and vertex uploads did not help). `red-streak.py` reports it if it goes red again.

## The item hook is off for users

UI tests run with the item hook on (`ImGuiContext::TestEngineHookItems`, src/app/App.cpp: only recordings and tests; the hook
functions in src/app/Demo.cpp collect each item's rectangle, label and status flags). The hook only RECORDS, for tests: it calls
nothing of src/ that users run, and changes nothing in ImGui or the app. A feature users have is never fed by it. What users need of
the items drawn (hover and focus rings, My Panel's left neighbour) comes from two always-on callbacks that cmake/Dependencies.cmake
patches into ImGui (`ItemAdd` and the label of every widget's item info, one pointer test each; src/app/ItemNotes.h keeps the notes).
A behaviour that depends on item info must be proven with the hook off (the `hooks_off_*` tests, tests/test_hooks_off.cpp with the
harness tests/HooksOff.h: no window, an ImGui context with the hook off; add a case per guard), and the T0 check `test_hook_guard`
(tools/ci/check_test_hook.py; it names file:line, and `--self-test` runs its fixtures) refuses: production code reading the Demo
accessors, the variables the hook functions fill, `TestEngineHookItems`, or status flags ImGui gives only to the hook; and a hook
function calling a src/ function users run (unless listed test-only with a reason) or reaching anything that changes ImGui or app
state (an `ImGui::` call that is not a read, a write through the context). A guard needing a flag ImGui hands only to the hook gets
it by a checked patch in cmake/Dependencies.cmake that keeps the flag on `LastItemData` (as `Inputable`).

Packages, ci.yml and nightly.yml run `ctest -LE ui` on machines with no GL display, so every test that runs the app with `--ui-test`
(or `--ui-serve`, `--bench-view`, `--measure-*`, `--calibrate-quick`) needs `ui` in its LABELS. The T0 check `ui_label_guard`
(tools/ci/check_ui_labels.py; `--ref <branch>` checks another ref, `--self-test` runs its fixtures) reads the CMake files and names the file:line of each one without it.
(fix/touch-pin-slider-drag 11-27: its UI tests passed on state only the hook fills, and it did nothing for users; the Alt+click text box
guard, the hover rings and My Panel's neighbour test had the same fault.)

The CY2026 / CY2027 VFX package jobs run the ctest Python tools on Python 3.9, which branch T0 does not. The T0 check `py39`
(tools/ci/check_py39.py, under a second, stdlib only; also ctest `py39_syntax`) reads every tracked `.py` for what 3.9 refuses:
newer syntax, `X | None` in an annotation Python evaluates without `from __future__ import annotations` (a TypeError, not a syntax
error: 0.15.0 stage), and a short denylist of newer library names (known traps, not a compatibility proof). A file not run by a 3.9 job goes in its EXCLUDED with the reason.

**Slop check** (tools/ci/slop_check.py, T0 `--build`, no build, seconds; `ctest -R slop_check` runs its fixtures). Looks at the branch's
ADDED lines only and names file:line, the rule and why: a function that grew past 150 lines, a block of 10+ lines already in src/ or
tools/ (whitespace and comments ignored), a new function with another one's body, a TODO/FIXME/XXX with no `#issue` or queue id, a new
src/ file no test or areas.map line names, a new `constexpr bool` / CMake option / environment variable nothing else mentions.
REPORT-ONLY: exit 0, the run summary lists the hits (locally they go to ~/Work/.sf/stats/slop.tsv) until `ENFORCE` in the script names
rules; a rule that catches nothing real in 30 days is deleted. There is no escape comment: a false positive is fixed in the rule.
`~/Work/.sf/stats/code_health.py` (weekly timer) counts the same things per area into stats/code-health.md.

## Modes and the monkey

A mode that won't let go (Draw Tube or Append > Insert taking every drag after another brush was picked) breaks the
app for the person using it, and a hand-written test only covers the modes someone thought of. Two generated UI tests
cover the class (src/app/UiTestModes.cpp); both run in T0 whenever the app changes (tools/test/impacted.py SMOKE).

- **`ui_mode_matrix_0of8` .. `_7of8`** (tests/ui/mode_matrix.sfui in eight shards side by side, `SF_MODE_MATRIX_SHARD=K/N`; each under 15 s): every action in the registry is run on a small sphere.
  One that then latches something (`App::latchedForTest()`: a mode a drag goes to, input still captured, an overlay or
  modal) or stops a plain stroke from sculpting is a **mode**, and each way out is tried from it: Esc, a brush on the
  shelf, Draw, Move, Scale, Rotate, a palette action, undo. Afterwards the tool is the one picked, a plain stroke
  sculpts, nothing is latched and the status bar doesn't still name the mode. A palette action or undo needn't leave
  the mode, but a brush after it must. A new mode is covered without a line anywhere; a way in that isn't an action
  (Append > Insert's menu) is a `mode_entry NAME | LINE | ...` line in the script. A window an earlier case left open
  over the model fails the run (close it in `App::unlatchForTest()`), so a leak can't hide later modes.
  Not modes: an action that asks for a file (no dialog ever opens in a test: src/app/NativeDialog.h), a floating
  window over the model (the model sculpts beside it), an undoable edit (Mask All), a brush that moves no vertices
  (Paint). A modal dialog is only expected to close on Esc. Menus and overlays may take a first click to close.
  Actions that leave the app or reach the network are never run (`kNeverRun`).
- **`ui_monkey`** (tests/ui/monkey.sfui, a few seconds): 10 seeded sequences of 40 user actions (brushes, strokes,
  undo / redo, panels, mode toggles, view changes), then Esc and a brush, and the same invariants plus: the mesh is
  valid (finite, indices in range, watertight if it was), and undo back to the start restores it bit for bit.
  `ui_monkey_many` (tests/ui/nightly/, T3) runs 200 more seeds.
  Every seed starts from the same input style and sliders (`input_style sculptforge`, `reset_sliders`): preferences are
  not latches, and the Blender style's F (Size pop-up) once left a 0.5 px brush that made a plain stroke touch no vertex in
  every later seed. The generator frames by `action view.frame`, never by the key F (Size in the Blender style).
- **A failure** names the case (`[mode tube.draw (Draw Tube), exit Esc]`, `[monkey 53]`) and writes its script beside
  the shots (`ui-shots/<test>/replay-*.sfui`), which replays on its own. `tools/test/shrink_sfui.py APP REPLAY` cuts a
  monkey replay down to the fewest actions that still fail the same way (50 actions to 2 in 15 s). Failures inside a
  generated case don't stop the script: every failing mode is listed in one run.
- **Known failures** (tests/ui/mode_matrix_known.txt, `ID | EXIT | fix task`) are logged as KNOWN, not failed. When a
  fix lands, its cases pass and the matrix fails until their lines are deleted, so the list only shrinks.
- **Values for any script:** `latched`, `latched_modes`, `input_captured`, `overlay_open`; steps `expect_latched none`,
  `expect_sculpts`, `expect_status_not TEXT`, `snapshot_start` / `undo_all` / `expect_restored`, `expect_mesh_valid`,
  `action ID`. A new mode's state belongs in `App::latchedForTest()` (one line) so failures can name it.

## Human-like strokes and seed sweeps

Evenly spaced, frame-timed strokes miss what hands do: speed up and slow down, shake, overshoot, stop dead. The
Tendril mouse100 folds came from an abrupt stop that hand testing found and the tests didn't. `stroke_synth`
(src/app/UiTestSynth.cpp, generator in src/core/StrokeSynth.h) makes strokes that move like a hand, and `sweep` runs
a scenario for many seeds as a property test.

- **`stroke_synth U0 V0 U1 V1 [U V ...] seed=N profile=mouse|pen stop=smooth|abrupt [seconds= pressure= tremor= overshoot=]`**:
  a minimum-jerk path through the waypoints (points on the model) with a slight bow and a skewed speed profile,
  8-12 Hz tremor, samples 4-16 ms apart that carry their own timestamps, then an overshoot and its correction
  (smooth) or a release at speed (abrupt). Mouse samples are whole pixels; pen samples are motion then pressure, the
  pressure ramping in and out with noise. **The same seed gives the same samples on every platform**:
  `tests/test_stroke_synth.cpp` checks golden hashes on every CI runner. Don't update a hash that differs on one
  runner: find the float difference (a fused multiply-add, a libm call) in StrokeSynth.cpp.
- **`sweep FROM TO | LINE | LINE ...`**: the lines once per seed, `{seed}` replaced. Each seed is a generated case: a
  failure names it (`[seed 17]`), the next seed runs, and the failing seed's lines go to `ui-out/replay-*.sfui`, which
  replays it exactly. `SF_SWEEP_SEEDS=N` runs N seeds instead.
- **Values:** `folded_edges` (edges whose two triangles face more than 120 degrees apart), `spike_verts` (vertices
  further than 2.5 mean edges from their neighbours' centre), `last_stroke_ms` (the last stroke's sculpting time),
  `synth_samples`, `synth_end_speed`, `synth_hash`.
- **`ui_stroke_synth_sweep`** (tests/ui/stroke_synth_sweep.sfui, T0, seconds): Smooth, Crease, Tendril and Clay, a mouse
  stroke with an abrupt stop and a crossing pen stroke per seed: no folds, no spikes, cost under budget.
  **`ui_stroke_synth_sweep_night`** (labels ui;nightly) runs the same script for 200 seeds.
- **A brush bug found by hand:** write it as a sweep line with the profile and stop that showed it, then fix it.

## End-to-end scenarios (label `e2e`)

`tests/e2e/*.sfui` are real modelling workflows, run headless in the real app with numeric asserts (mesh stats, colour,
undo, frame-time caps for the floor tier). They are ctest entries `ui_e2e_<name>` with labels `ui;e2e`, so **no new release
step**: the UI tests every tier already runs include them (T0 by the area of the workflow, `ui_e2e_*` lines in
tests/areas.map; T1 and the Actions full suite whole). `ctest -L e2e` runs only them; the whole set is a few minutes on the
PC, and each is parallel-safe (UI tests use an isolated settings folder; `e2e_quit_clean` tags its processes).

| scenario | workflow |
|---|---|
| sculpt_basics | sphere, Clay raises a bump, Smooth with every stroke type (Dots too), Front Faces Only on / off, undo and redo |
| voxel_remesh | remesh to about 2M triangles, strokes on it with a frame cap, undo, Quick Remesh |
| extract_panel, extract_thin_sheet | mask, Extract, Accept, sculpt on the thin sheet (Clay / Flatten are the hidden-spikes bug) |
| shelf_brush_restart, shelf_value_field | a Brush Lab brush on the shelf survives Save Layout and restart; a value field dropped on a shelf |
| paint_rgb | Rgb on: Add and Sub both lay the colour |
| curves_tube | draw a tube, its modifiers, Bake |
| cloth_drape | a plane draped on a ball comes to rest, one undo step |
| parts_project | Parts with a hidden one, save project, reopen |
| export_roundtrip | OBJ, STL, glTF, USD, USDZ, FBX out and back: same counts |
| prefs_threads | a threads override is kept for the next start |
| e2e_quit_clean | quit by SIGTERM and SIGINT with a trainer running, and a trainer child's every end: nothing outside the app is signalled (#183) |

**The rule: every bug fix adds or extends a scenario** that reproduces the reporter's steps, with the issue or Discord link
in the script's first comment. A bug whose fix isn't merged yet is written first with `# xfail: BUG-ID what` in the
script's first 40 lines: it logs `XFAIL` and passes while the bug stands, and logs `XPASS` when the fix lands (delete the
line then). A script that names a hook its fix adds (it doesn't parse yet) is XFAIL too. `# xfail` never blocks a batch,
and it hides any failure in that script, so keep such a script to the one bug.

A script that must start from saved settings puts `# prefs: {"key": value, ...}` (JSON, one line) in its first lines: it
becomes the isolated profile's project.json before the app reads it (tests/ui/discord_options_note.sfui).
Run one: `build/sculptforge --ui-test tests/e2e/NAME.sfui --ui-out DIR` (a failure prints `FAIL file:line: why` and
saves `FAIL-line-N.png` in DIR: read the shot first), or `ctest -R ui_e2e_NAME` / `ctest -L e2e` in a build.

Add one:

1. `tests/e2e/NAME.sfui`, started from a neighbour. The steps and `expect_value` names are listed in the header comment of
   `src/app/UiTest.cpp`; `run COMMAND` takes any `sculptforge-cli -l` command. Useful: `snapshot` and `moved*`,
   `remember X name` and `$name`, `expect_mesh_valid`, `open_edges`, `solid_volume`, and `longest_frame_ms` (reset on read;
   scale its cap by `$scale` after `remember time_limit_scale scale`: 4 on CI), or better `frame_spike` (reset on read:
   the longest frame over the median frame, so a loaded machine needs no absolute number; `wait` after the step before).
2. Write a number that fails when the bug is back, and run the script against the unfixed build to see it fail.
3. CMake picks the file up. `tests/areas.map` gives it an area by name (the `ui_e2e_*` lines); add a line for a new family.
4. A new test hook is one line in `UiTest.cpp` (the value, plus its header comment). No other app code for a test.
5. A scenario that needs its own process (the thread pool, quit paths) is a script plus a small driver, like
   `tests/e2e/quit_clean.py`. The language has no loops: generate repeated blocks and commit the result.

## Render matrix (label `t0`)

Tests that check "no crash" miss a model that is simply not drawn (0.12.15: a micro level was invisible in PBR). The matrix
`tests/render_matrix/matrix.sfui` (`ui_render_matrix`, in T0's smoke set) draws the scene offscreen at 256 px in each shading
mode (Lit Sphere, PBR, flat, wire) on each mesh path (a plain mesh, a dense Micro level, Focus Detail, and Micro and Focus
Detail with the GPU buffer limit lowered by `gl_limits texels=N`, as a small GPU's is). `render_cell "MODE x PATH" mode=...`
fails, naming the cell, when under 25% of the pixels inside the model's projected box differ from the background or they are
all one colour; the picture goes to `--ui-out` as `FAIL-cell-*.png`. A failing cell does not stop the script: every empty cell is listed.
**Rule: a new render path, shading mode or GPU limit adds its cells in the same branch** (`ready.sh` warns on `src/render/` without them).
`SF_BENCH_RENDER_CHECK=1 sculptforge --bench ...` runs the same check on the benchmark scenes on the real GPU (`render_check_gpu`, nightly).

## T3 nightly

- `TEST(nightly_*)` cases (tests/test_main.cpp) are left out of every shard. They run in
  `sculptforge_tests_nightly`. The `tests/perf/*.sfui` scripts are `perf_*` (labels ui and nightly).
- `.github/workflows/nightly.yml` runs, once a day on main, on free standard runners (each job capped at 45 minutes):
  the nightly tests that don't need a GPU (`-L nightly -LE ui`); the UI checks labelled nightly that don't measure the
  GPU (`ui_serve_leak`; `ui_monkey_many` once it is green again) under Xvfb + Mesa; and `sf_fuzz_parsers` (tests/fuzz/fuzz_parsers.cpp) built
  with ASan + UBSan + `_GLIBCXX_ASSERTIONS`: every file reader (project, PNG, EXR, glTF/GLB, OBJ, PLY, STL, FBX, USD,
  stored ZIP) under damaged copies of a good file for up to 15 minutes, a new seed each day. A failure uploads the input
  that stopped it (artifact `fuzz-failure`); `sf_fuzz_parsers --replay FILE --only NAME` runs it again.
- Every unit test under the same flags is a job of that workflow too, started by hand for now: `gh workflow run nightly.yml -f only=unit-sanitizers`.
  `tools/ci/sanitize_units.py` goes on behind a test that ended in a report, so one run names them all, each with its stack; the whole outputs are
  the artifacts `unit-sanitizers-N`. Time limits aren't judged in a sanitizer build (`timeLimit`, tests/TestHarness.h).
  Each of its eight jobs prints a finding at once and stops by itself after 50 minutes (its own cap is 60), red, naming the test it was in: those behind it did not run.
  The `TEST(nightly_*)` cases aren't in it yet: only what the shards of `sculptforge_tests` run.
- `~/Work/.sf/nightly.sh` is run by hand at the end of the day, not from cron. It runs `ctest -L nightly` on the PC's GPU, the whole suite with no
  cache, floor-tier stroke benchmarks on the laptop (`SF_HW_SIMULATE=floor`, only at load < 2), and, only on request
  (`SF_NIGHTLY_WIN=1`: it opens a window on that desktop), an idle and calibration check on the Windows desktop
  (`win.sh`). Every other app run is offscreen (`SDL_VIDEO_DRIVER=offscreen`). The summary goes to `~/Work/.sf/nightly/<date>.md`.

## Timing gate

`timing_gate` (tools/test/timing_gate.py, label `timing`) runs the strict speed checks where a time means something: the
maintainers' PC and a Mac of our own, with nothing beside them. Today: the Smooth fold step on/off, Smooth along the mirror plane, and Quad Remesh of a
small mesh, each at the limit in its test. `scripts/release.sh --stage` runs it for the exact commit it stages, before anything is
pushed, also when the full suite of the batch is reused. A hotfix skips it only when `hotfix_eligible.py` answers that its diff may skip the PC
suite (no engine code); the stage prints that. By hand: `SF_PC_HOST=sfwin SF_NO_CACHE=1 ~/Work/.sf/pc.sh . -L '^timing$'`, on the Mac with
`SF_NEED=os=macos` in place of `SF_PC_HOST=sfwin`.

- **Red** = over the limit on a quiet machine: final. Fix the slowdown, never the limit. No rerun, no cache.
- **NOT RUN** = other programs used more than 2 cores (Windows' own counter, so programs outside WSL count too), or the load could
  not be read. That is no pass: on the PC the stage stops until it has run once. It waits 3 minutes for a quiet machine first, and
  when the machine gets busy during a pass it waits for quiet and measures again, three passes at most.
- **The Mac** (tools/release/mac_timing.sh) is there for a slowdown that shows on macOS alone. It runs beside the PC's part of the stage, in
  a checkout of its own. Red stops the stage. Asleep, busy or not through when the PC is does not, but the stage says NOT RUN for it,
  once more at its end, never green. Two stages in a row without a run wake the release owner.
- It is registered only on those machines, so a hosted runner never runs or judges it. The same tests also run in the hosted package and
  nightly builds, where `SF_TIMING_STRICT=0` (set by their test steps, nowhere else: `check_workflows.py`) makes them print only: the
  numbers go to the job's summary, with "OVER ITS LIMIT" when they are. A slowdown that shows on Windows alone is seen there and judged by nobody: read it.
- A new strict speed check: `CHECK(timingOk(ms < limit, numbers))` (tests/TestHarness.h), and add its test's name to `TESTS` there.

## Speculative CI

`~/Work/.sf/sfwatch.sh` runs in the background and tests every new commit as it lands. A worktree's HEAD gets T0
and a new `origin/main` gets T1. Results go to `~/Work/.sf/watch/<worktree>.md`. A red result is sent to the
worktree's herdr agent. `t0.sh` prints that result instead of running again when the commit matches and the tree is
clean. By the time an agent asks, the answer is usually there.
