#!/usr/bin/env bash
# T0 on GitHub Actions (.github/workflows/t0.yml, docs/testing-flow.md): the same checks as ~/Work/.sf/t0.sh on the PC:
# check_marks, check_test_hook and check_py39, then a build and only the tests this branch's changes can break (tools/test/impacted.py, against its
# merge base with origin/main), CPU only (Mesa llvmpipe, SDL offscreen). t0.yml runs it as jobs: one build, N test jobs
# (the tests split by measured duration, tools/ci/shard.py), one verdict. Each phase is one mode of this script:
#   tools/ci/t0.sh --warm                 the build only (t0.yml on main: saves the compiler cache every T0 starts from)
#   tools/ci/t0.sh --build [DIR]          marks, gallery gate, slop check (report-only), configure, build, test selection, shard plan -> DIR/plan.json
#                                         (DIR/result.json too when the run ended here: red, or green with no tests)
#                                         A diff that touches only changes/, docs/ and website/ (tools/ci/t0_notes.py) ends after the marks,
#                                         guide and guard checks and the Python-only notes checks: tier "notes", no configure, build or tests.
#                                         The build prints `ccache -s` before and after into DIR/build.log, its hit rate goes into result.json.
#   tools/ci/t0.sh --iwyu PLAN_DIR [DIR]  iwyu_lite on the changed files -> DIR/iwyu.json
#   tools/ci/t0.sh --test K PLAN_DIR [DIR] shard K of the plan -> DIR/shard.json (+ ctest.log, times.tsv, failed.txt, output.txt)
#   tools/ci/t0.sh --store [DIR]          the store builds' screens (tools/ci/store_t0.sh), its own job -> DIR/store.json
#   tools/ci/t0.sh --verdict DIR PLAN_DIR RESULT_DIR...   merges them into DIR/result.json + summary.md (tools/ci/verdict.py)
#   tools/ci/t0.sh [DIR]                  all of it on this machine, one test shard (default DIR t0-result)
# The guide tier (cto 12-20, tools/ci/t0_notes.py "GUIDE-ONLY"): a t0/guide/<branch> ref (~/Work/.sf/t0-ci.sh SF_T0_TIER=guide, only for a delta of docs/guide
# and website/guide on a commit with a green T0) builds the app (embed_guide compiles docs/guide in), runs the notes checks and exactly the tests of
# .t0-filter (origin/main's guide_regex(), written by t0-ci.sh): tier `guide`, never `full`, never reused (t0_reuse.py). A t0/notes/<branch> ref is the
# notes tier forced for a delta that ready.sh classified (the same checks, no build). Both only count for READY through ready.sh's reuse rule.
# The fast tier (cto 12-19, docs/testing-flow.md "Fast tier"): with SF_T0_FINAL=1 (t0.yml's plan step) a small run is ONE job. The build job
# runs the tests itself when the picked set is estimated at <= SF_T0_INLINE_S (480) s on one runner (tools/ci/shard.py --inline-s) and
# build + tests fit SF_T0_INLINE_TOTAL_S (1200 s: the job's timeout less setup and iwyu), runs iwyu_lite itself when a C++ file changed, and writes t0-result: no test matrix,
# no verdict job (output final=true). A larger set is split over at most SF_T0_MAX_SHARDS (3) runners; every test (`[t0 full]` in the subject,
# or the diff picks them all) and t0/release/** refs get 8. result.json says `jobs` (runner jobs of the push) and `wall_min` (the run from the build job's start).
# Never fails: the verdict goes to <out>/result.json ({"result": "green"|"red", "stage", "failed", "regex", ...}),
# <out>/summary.md (the run summary) and <out>/output.txt (ctest --output-on-failure on the failed tests), so a red T0
# sends nobody a failure email. ~/Work/.sf/t0-ci.sh pushes a branch to t0/<branch> and reads result.json back.
mode=all; k=0
case "$1" in
  --warm) mode=warm; shift ;;
  --build) mode=build; shift ;;
  --iwyu) mode=iwyu; shift ;;
  --test) mode=test; k=$2; shift 2 ;;
  --store) shift; exec bash tools/ci/store_t0.sh "${1:-t0-store}" ;;
  --verdict) shift; mkdir -p "$1"; exec python3 -I tools/ci/verdict.py merge "$@" ;;
esac
SELF=$0
if [ $mode = all ]; then
  out=${1:-t0-result}; export SF_T0_MAX_SHARDS=1
  bash "$SELF" --build "$out/build"
  j() { python3 -c 'import json,sys; print(json.load(open(sys.argv[1] + "/plan.json")).get(sys.argv[2], ""))' "$out/build" "$1"; }
  dirs=()
  if [ "$(j early)" != True ]; then
    [ "$(j iwyu)" = True ] && { bash "$SELF" --iwyu "$out/build" "$out/iwyu"; dirs+=("$out/iwyu"); }
    [ "$(j n)" != 0 ] && { bash "$SELF" --test 0 "$out/build" "$out/shard0"; dirs+=("$out/shard0"); }
    [ "$(j store)" = True ] && { bash "$SELF" --store "$out/store"; dirs+=("$out/store"); }
  fi
  exec bash "$SELF" --verdict "$out" "$out/build" "${dirs[@]}"
fi
if [ $mode = iwyu ] || [ $mode = test ]; then plan=$1; out=${2:-t0-$mode}; else out=${1:-t0-build}; fi
mkdir -p "$out"
start=$(date +%s); build_s=0; test_s=0; stage=marks; regex=""; failed=""; result=red; base=""; tier=ready
case "${GITHUB_REF_NAME:-}" in t0/filter/*) tier=filter ;; t0/guide/*) tier=guide ;; esac # (a targeted test run: every verdict it writes, red ones too, says so)

# The build phase ended the run (red, or green with nothing to test): result.json + summary.md, and a plan.json saying so.
finish() {
  python3 -I tools/ci/verdict.py finish "$out" "$result" "$stage" "$regex" "$build_s" "$test_s" "$(($(date +%s) - start))" "$base" "$failed" "$tier"
  python3 -I -c 'import json,sys; json.dump({"early": True, "started": float(sys.argv[2]), "result": sys.argv[1]}, open(sys.argv[3] + "/plan.json", "w"))' \
    "$result" "$start" "$out"
  # (the build job's own verdict is final: the same files the verdict job would make, so no verdict job runs. jobs: 1, or build + verdict)
  python3 -I -c 'import json,sys; p=json.load(open(sys.argv[1])); p["jobs"]=int(sys.argv[2]); json.dump(p, open(sys.argv[1], "w"))' "$out/plan.json" "$([ -n "$SF_T0_FINAL" ] && echo 1 || echo 2)"
  final=false
  if [ -n "$SF_T0_FINAL" ] && [ $mode = build ]; then python3 -I tools/ci/verdict.py merge t0-result "$out" > /dev/null && final=true; fi
  [ -n "$GITHUB_OUTPUT" ] && printf 'shards=[]\niwyu=false\nstore=false\nearly=true\nfinal=%s\n' "$final" >> "$GITHUB_OUTPUT"
  echo "T0 $result${failed:+: $failed}$([ "$tier" = push ] && echo ' (push tier: not a READY verdict)')$([ "$tier" = filter ] && echo ' (filter tier: a targeted test run, not a READY verdict)')$([ "$tier" = guide ] && echo ' (guide tier: the guide build and its tests, a READY basis only for a guide-only delta)')$([ "$tier" = notes ] && echo ' (notes tier: only changes/, docs/, website/ changed; no build, no tests)')"
  exit 0
}

# ---- build job -------------------------------------------------------------------------------------------------
if [ $mode = build ] || [ $mode = warm ]; then
  # Marks first (as t0.sh): another app's name in a comment is red before anything is built.
  if [ $mode = build ] && ! python3 -I tools/check_marks.py > "$out/output.txt" 2>&1; then failed=check_marks; finish; fi
  # The guide as build_site.py makes it, checked too (retro 45, 11-30: table cells apart in docs/guide met in the generated search
  # index, and the push guard refused the landing after its T0): ~2 s, into a scratch folder, nothing in the tree changes.
  if [ $mode = build ]; then
    gsite=$(mktemp -d)
    if ! { python3 -I tools/guide/build_site.py --out "$gsite" && python3 -I tools/check_marks.py --dir "$gsite"; } > "$out/output.txt" 2>&1; then
      rm -rf "$gsite"; failed=check_marks_guide; finish
    fi
    rm -rf "$gsite"
  fi
  stage=guard # (retro 113: the red names the check that failed, e.g. test_timing_guard, not "marks")
  # Production code never reads what only the ImGui test hook fills (tools/ci/check_test_hook.py): seconds, no build.
  if [ $mode = build ] && ! python3 -I tools/ci/check_test_hook.py > "$out/output.txt" 2>&1; then failed=test_hook_guard; finish; fi
  # Every wall-clock assert in tests/test_*.cpp honours SF_IOS (tools/ci/check_test_timing.py): the iPad simulator runs them all.
  if [ $mode = build ] && ! python3 -I tools/ci/check_test_timing.py > "$out/output.txt" 2>&1; then failed=test_timing_guard; finish; fi
  # Every test that runs the app with --ui-test (or another window/GL flag) has the `ui` label (tools/ci/check_ui_labels.py): ctest -LE ui skips it.
  if [ $mode = build ] && ! python3 -I tools/ci/check_ui_labels.py > "$out/output.txt" 2>&1; then failed=ui_label_guard; finish; fi
  # Every workflow cache save is main-only or allow-listed (tools/ci/check_cache_saves.py): a tag's or one-off branch's cache is dead weight that evicts main's.
  if [ $mode = build ] && ! python3 -I tools/ci/check_cache_saves.py > "$out/output.txt" 2>&1; then failed=cache_save_guard; finish; fi
  # Every tracked .py of tools/, tests/ ... runs on Python 3.9 (the VFX package jobs' python3; 0.15.0 stage broke on `str | None`): under a second.
  if [ $mode = build ] && ! python3 -I tools/ci/check_py39.py > "$out/output.txt" 2>&1; then failed=py39; finish; fi
  : > "$out/output.txt"

  base=$(git merge-base origin/main HEAD 2>/dev/null || echo origin/main)
  # t0-ci.sh adds t0.yml to a branch based before it in one commit "t0-ci overlay: ...": tests come from the branch's own files.
  tip=HEAD; git log -1 --format=%s | grep -q '^t0-ci overlay' && tip=HEAD^
  # The public gallery repository must already carry a change to tools/brush-gallery/repo (tools/ci/gallery_gate.sh): seconds, before the build.
  stage=gallery
  if [ $mode = build ] && ! bash tools/ci/gallery_gate.sh "$base" "$tip" > "$out/output.txt" 2>&1; then failed=gallery_published; finish; fi
  cat "$out/output.txt"; : > "$out/output.txt"
  # Slop check (tools/ci/slop_check.py, docs/testing-flow.md): the branch's added lines only, no build, seconds. Report-only (exit 0,
  # the run summary lists the hits) until its ENFORCE names rules; exit 1 then fails T0 with the report.
  stage=slop
  if [ $mode = build ] && [ -f tools/ci/slop_check.py ]; then
    python3 -I tools/ci/slop_check.py > "$out/slop.txt" 2>&1; slop_rc=$?
    cat "$out/slop.txt"
    if [ $slop_rc -eq 1 ]; then failed=slop_check; cp "$out/slop.txt" "$out/output.txt"; finish; fi
  fi
  # Notes tier (tools/ci/t0_notes.py): a diff of only changes/, docs/ and website/ that nothing built reads has nothing to build or
  # test: the checks above plus the Python-only tests impacted.py would pick (marks ran above). A t0/push/ ref stays tier "push"
  # (never a READY verdict) and only says "notes_only" in result.json. t0.yml classifies the same way to skip its installs.
  if [ $mode = build ] && [ -f tools/ci/t0_notes.py ]; then
    python3 -I tools/ci/t0_notes.py classify > "$out/notes.json" 2> "$out/notes.err"
    if python3 -I -c 'import json,sys; sys.exit(0 if json.load(open(sys.argv[1])).get("notes") is True else 1)' "$out/notes.json" 2>/dev/null; then
      stage=notes
      case "${GITHUB_REF_NAME:-}" in t0/push/*) tier=push ;; *) tier=notes ;; esac; [ "${SF_T0_TIER:-}" = push ] && tier=push
      python3 -I tools/ci/t0_notes.py checks --skip marks --out "$out" > "$out/notes-checks.out" 2>&1; nrc=$?
      cat "$out/notes-checks.out"
      python3 -I tools/ci/t0_notes.py summary "$out" # extra.json: the honest summary line + notes_only in result.json
      if [ $nrc -ne 0 ]; then failed=$(tr '\n' ' ' < "$out/failed.txt" 2>/dev/null); [ -n "$failed" ] || failed=notes_checks; finish; fi
      result=green; finish
    fi
  fi
  # The guide tier's notes checks (c): Python only, ~20 s, before the build so a red one costs no build.
  if [ $mode = build ] && [ "$tier" = guide ] && [ -f tools/ci/t0_notes.py ]; then
    stage=notes
    python3 -I tools/ci/t0_notes.py checks --skip marks --out "$out" > "$out/notes-checks.out" 2>&1; nrc=$?
    cat "$out/notes-checks.out"
    if [ $nrc -ne 0 ]; then failed=$(tr '\n' ' ' < "$out/failed.txt" 2>/dev/null); [ -n "$failed" ] || failed=notes_checks; finish; fi
  fi
  stage=configure
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSCULPTFORGE_USE_SYSTEM_SDL=OFF \
    -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
    -DSCULPTFORGE_BUILD_PYTHON=ON ${pythonLocation:+-DPython_EXECUTABLE="$pythonLocation/bin/python3"} > "$out/configure.log" 2>&1 ||
    { tail -60 "$out/configure.log" > "$out/output.txt"; finish; }

  # The whole build (a fresh build folder has no .ninja_deps, so headers can't map to tests before it; ccache makes the
  # rest cheap), then the impacted tests.
  stage=build
  t=$(date +%s)
  # `ccache -s` before (the restored cache, with the counters it was saved with) and after (this build only) go into build.log:
  # a cache at its size limit shows cleanups and a size at the cap, a cold one few hits (cto 12-19: is the 500 MB cap evicting?).
  { echo "== ccache -s before the build (CCACHE_MAXSIZE ${CCACHE_MAXSIZE:-default})"; ccache -s 2>&1; } > "$out/build.log"
  ccache -z >/dev/null 2>&1
  cmake --build build --parallel 4 >> "$out/build.log" 2>&1; rc=$?
  build_s=$(($(date +%s) - t))
  { echo; echo "== ccache -s after the build (this build's counters)"; ccache -s 2>&1; } >> "$out/build.log"
  ccache -s 2>/dev/null | tail -12
  # Hits and misses of this build (the cache a release T0 saves only when it is worth saving: t0.yml, "ccache_save"), the cache's
  # size and the cleanups it ran (evictions) -> result.json (ccache_hit_pct ...) and the run summary (extra.json).
  read -r hits misses ckib cleanups < <(ccache --print-stats 2>/dev/null | awk -F'\t' '$1=="direct_cache_hit"||$1=="preprocessed_cache_hit"{h+=$2} $1=="cache_miss"{m+=$2} $1=="cache_size_kibibyte"{k=$2} $1=="cleanups_performed"{c=$2} END{print h+0, m+0, k+0, c+0}')
  echo "T0: compiler cache ${hits:-0} hits, ${misses:-0} misses"
  python3 -I tools/ci/verdict.py ccache "$out" "${hits:-0}" "${misses:-0}" "${ckib:-0}" "${cleanups:-0}" "${CCACHE_MAXSIZE:-}"
  [ -n "$GITHUB_OUTPUT" ] && echo "ccache_save=$([ "$(( ${misses:-0} * 10 ))" -gt "$(( ${hits:-0} + ${misses:-0} ))" ] && [ "${misses:-0}" -ge 20 ] && echo true || echo false)" >> "$GITHUB_OUTPUT"
  [ $mode = warm ] && { echo "warm build: exit $rc, $build_s s"; exit 0; }
  if [ $rc -ne 0 ]; then python3 -I tools/ci/verdict.py build-errors "$out/build.log" > "$out/output.txt"; finish; fi

  stage=test
  # Tier (docs/testing-flow.md "Tiers"): a t0/push/<branch> ref (t0-ci.sh with SF_T0_TIER=push) or SF_T0_TIER=push is the per-push
  # smoke: impacted.py's direct picks and PUSH_SMOKE. Any other ref is the READY T0 (smoke, areas, mode matrix, monkey).
  case "${GITHUB_REF_NAME:-}" in t0/push/*) tier=push ;; t0/filter/*) tier=filter ;; t0/guide/*) tier=guide ;; esac; [ "${SF_T0_TIER:-}" = push ] && tier=push
  # The filter tier (tools/ci/t0_filter.py, docs/testing-flow.md "Filter runs"): a t0/filter/<branch> ref carries a ctest -R (and -E) in
  # .t0-filter, added by one extra commit that is not in the branch. No test selection, no iwyu: exactly the tests it names, and never a READY verdict.
  fexclude=""
  if [ "$tier" = filter ] || [ "$tier" = guide ]; then
    mapfile -t files < /dev/null; iwyu=false; unit_areas=""
    mapfile -t fsel < <(python3 -I tools/ci/t0_filter.py pick --build build --file .t0-filter 2> "$out/filter.err")
    cat "$out/filter.err"
    regex=${fsel[0]:-}; fexclude=${fsel[1]:-}
    if [ -z "$regex" ]; then failed=filter; stage=filter; cp "$out/filter.err" "$out/output.txt"; finish; fi
    echo "T0 ($tier): -R '$regex'${fexclude:+ -E '$fexclude'}"
  else
  tierarg=(); grep -q -- '--tier' tools/test/impacted.py && tierarg=(--tier "$tier")
  mapfile -t files < <(git diff --name-only "$base" "$tip")
  # Without the precompiled standard headers, on the packages' standard library (tools/ci/iwyu_lite.py): the build has the
  # PCH, which hides a missing #include <cstring> that breaks only the Ubuntu 22.04 packages (0.13.11 stage). Only the changed
  # C++ files and the .cpp files that include a changed header; seconds. It runs as its own job (--iwyu) next to the tests.
  iwyu=false
  # A changed .cpp stays in (cto 12-19): the build uses the PCH, which hides a missing standard #include in a .cpp (the 0.13.11
  # std::memcmp break), and the oldest-Linux job that would catch it now runs only on the full matrix, after the merge. Seconds inline.
  if printf '%s\n' "${files[@]}" | grep -qE '^(src|tests)/.*\.(cpp|cc|h|hpp)$' && [ -f tools/ci/iwyu_lite.py ]; then iwyu=true; fi
  git diff -U0 "$base" "$tip" -- CMakeLists.txt > "$out/cmake.diff" # (test-only CMake edits run just those tests)
  regex=""; [ ${#files[@]} -gt 0 ] && regex=$(python3 tools/test/impacted.py --build build --base "$base" -v --cmake-diff "$out/cmake.diff" "${tierarg[@]}" \
    --files "${files[@]}" 2> "$out/impacted.log")
  # Areas (tests/areas.map, docs/testing-flow.md): smoke + the changed files' areas join impacted.py's picks, and the
  # sculptforge_tests shards run only those areas' cases (SF_TEST_AREA). A core header, CMake or an unknown path: everything.
  # A branch from before areas (no affected.py) keeps impacted.py's list alone.
  unit_areas=""
  if [ ${#files[@]} -gt 0 ] && [ -f tools/test/affected.py ] && [ -f tests/areas.map ]; then
    plan_json=$(python3 tools/test/affected.py --build build --cmake-diff "$out/cmake.diff" "${tierarg[@]}" --files "${files[@]}" --merge "$regex" --json -v 2>> "$out/impacted.log") &&
      { regex=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["regex"])' <<< "$plan_json")
        unit_areas=$(python3 -c 'import json,sys; print(json.load(sys.stdin)["unit_areas"])' <<< "$plan_json"); }
  fi
  echo "T0 ($tier): ${#files[@]} changed file(s) -> ${regex:-no tests}${unit_areas:+ (unit cases of: $unit_areas)}"
  fi # (not the filter tier)
  # The store builds have screens this build doesn't: their own job (--store), when store code, its flows or the option change.
  store=false
  if [ "$tier" != filter ] && [ "$tier" != guide ] && { printf '%s\n' "${files[@]}" | grep -qE '^(src/app/(Store|PanelStoreMembership|PanelMemberSignin|MemberSignin\.|QuickTour|IosStoreKit)|src/core/(StoreMembership|MemberToken\.)|tests/ui/store/|tests/store_build/|android/app/(build\.gradle|src/play/)|scripts/(android-build|ios-build|ios-install)\.sh|tools/ci/store_t0\.sh)' ||
       grep -qE '^[+-].*(STORE_|[Ss]tore_t0|ui_store)' "$out/cmake.diff"; } && [ "$tier" != push ] && [ -f tools/ci/store_t0.sh ]; then store=true; fi
  if [ -z "$regex" ] && [ "$iwyu" = false ] && [ $store = false ]; then result=green; finish; fi
  # "[t0 full]" in the branch tip's subject runs every test (proof that a full run completes here).
  # (t0-ci tests a branch that is behind its base merged with it: the subject to read is the branch commit's, the merge's first parent.)
  subj=$(git log -1 --format=%s "$tip"); case "$subj" in "t0-ci: "*" merged with "*) subj=$(git log -1 --format=%s "$tip^1") ;; esac
  forced_full=false
  [ "$tier" != filter ] && [ "$tier" != guide ] && grep -qF '[t0 full]' <<< "$subj" && { forced_full=true; regex=.; unit_areas=""; echo "T0: [t0 full] in the commit subject: every test (every unit case too: no SF_TEST_AREA)"; }
  # "full" (tools/ci/t0_reuse.py): every test ran, none left to the changed areas: the stage's Linux x86_64 shards may stand on this verdict.
  full=false; [ "$regex" = . ] && [ -z "$unit_areas" ] && [ "$tier" != push ] && [ "$tier" != filter ] && [ "$tier" != guide ] && full=true
  n=0
  # Runners for the tests: at most 3 (the fast tier), 8 for every test (`[t0 full]`, or the diff picked them all) and a release batch's T0 (t0/release/**). An explicit
  # SF_T0_MAX_SHARDS (1 on a laptop) wins. A small set (SF_T0_INLINE_S) runs in this job: only a final-verdict run (t0.yml), only
  # when the build was warm (it and the tests must fit the job's timeout), never for a full or release run.
  maxs=${SF_T0_MAX_SHARDS:-3}
  if [ -z "${SF_T0_MAX_SHARDS:-}" ]; then
    { [ "$forced_full" = true ] || [ "$full" = true ]; } && maxs=8 # (every test on 3 runners: 27 min of tests, on 8 about 10; 12-23)
    case "${GITHUB_REF_NAME:-}" in t0/release/*) maxs=8 ;; esac
    { [ "$tier" = filter ] || [ "$tier" = guide ]; } && maxs=4 # (a targeted set: as many runners as its estimate needs, at most 4)
  fi
  # The tests, the build and iwyu must fit the job's 45 minutes (setup ~2, iwyu ~2): the build and the tests together stay within
  # SF_T0_INLINE_TOTAL_S (1020), so a slow cold build leaves less room and a set that is only seconds long still runs inline.
  inline_s=0
  if [ -n "$SF_T0_FINAL" ] && [ "$maxs" -lt 8 ]; then
    inline_s=$(( ${SF_T0_INLINE_TOTAL_S:-1200} - build_s )); [ "$inline_s" -gt "${SF_T0_INLINE_S:-480}" ] && inline_s=${SF_T0_INLINE_S:-480}
    [ "$inline_s" -lt 0 ] && inline_s=0
    # A build over 15 min gives the tests a job of their own (12-27: 16-25 min builds, then a hang or the size runs cut the job).
    [ "$build_s" -gt "${SF_T0_INLINE_BUILD_S:-900}" ] && inline_s=0
  fi
  sized=(); [ "$tier" = filter ] && [ "$(sed -n 3p .t0-filter 2>/dev/null)" = shots ] && sized=(--sized) # (the size runs take time too)
  if [ -n "$regex" ]; then
    python3 -I tools/ci/shard.py plan "${sized[@]}" --build build --regex "$regex" --out "$out/shards.json" --max "$maxs" --inline-s "$inline_s" --areas "$unit_areas" ${fexclude:+--exclude "$fexclude"} || {
      python3 -I -c 'import json,sys; json.dump({"regex": sys.argv[1], "tests": 0, "n": 1, "shards": [[]]}, open(sys.argv[2], "w"))' "$regex" "$out/shards.json"; }
    n=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["n"])' "$out/shards.json")
  fi
  # (a run that also needs the store builds is never inline: they are their own job, and the verdict waits for it)
  # inline: this job runs the one shard and iwyu itself (a final-verdict run, a plan that shard.py says fits, or nothing to test but iwyu)
  inline=false; [ -n "$SF_T0_FINAL" ] && [ "$inline_s" != 0 ] && [ "$n" -le 1 ] && [ $store = false ] && inline=true
  if [ "$inline" = true ] && [ "$n" = 1 ] && [ "$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1])).get("inline", False))' "$out/shards.json")" != True ]; then inline=false; fi
  python3 -I - "$out" "$regex" "$unit_areas" "$tier" "$base" "$build_s" "$start" "$n" "$iwyu" "$full" "$inline" "$store" "$([ ${#files[@]} -gt 0 ] && printf '%s\n' "${files[@]}" | paste -sd' ')" <<'EOF'
import json, os, sys
out, regex, areas, tier, base, build_s, start, n, iwyu, full, inline, store, files = sys.argv[1:]
p = {"regex": regex, "unit_areas": areas, "tier": tier, "base": base, "build_s": int(build_s), "started": float(start),
     "n": int(n), "iwyu": iwyu == "true", "full": full == "true", "inline": inline == "true", "store": store == "true", "files": files.split()}
# runner jobs of this push: inline = the build job alone; else build + one per test shard + iwyu + the verdict job
p["jobs"] = 1 if p["inline"] else 2 + p["n"] + (1 if p["iwyu"] else 0) + (1 if p["store"] else 0)
if os.path.exists(f"{out}/extra.json"):  # (the compiler cache numbers: verdict.py puts them in result.json and the summary)
    ex = json.load(open(f"{out}/extra.json"))
    p["fields"], p["lines"] = ex.get("fields", {}), ex.get("lines", [])
if os.path.exists(f"{out}/shards.json"):
    p["shards"] = json.load(open(f"{out}/shards.json"))["shards"]
    p["tests"] = json.load(open(f"{out}/shards.json"))["tests"]
json.dump(p, open(f"{out}/plan.json", "w"))
if os.environ.get("GITHUB_OUTPUT"):
    # inline: the test and iwyu jobs stay out of the matrix (this job runs them below); final: no verdict job either
    sh, iw = ([], False) if p["inline"] else (list(range(p["n"])), p["iwyu"])
    open(os.environ["GITHUB_OUTPUT"], "a").write(f"shards={json.dumps(sh)}\niwyu={'true' if iw else 'false'}\nstore={'true' if p['store'] else 'false'}\nearly=false\nfinal={'true' if p['inline'] else 'false'}\n")
EOF
  if [ "$inline" = true ]; then
    # The fast tier: this job runs what the test and iwyu jobs would, from this build folder, then writes the verdict itself.
    echo "T0: ${n} test shard inline$([ "$iwyu" = true ] && echo ', iwyu_lite inline'): one job"
    dirs=()
    [ "$iwyu" = true ] && { bash "$SELF" --iwyu "$out" "$out-iwyu"; dirs+=("$out-iwyu"); }
    [ "$n" != 0 ] && { bash "$SELF" --test 0 "$out" "$out-shard0"; dirs+=("$out-shard0"); }
    bash "$SELF" --verdict t0-result "$out" "${dirs[@]}"
    exit 0
  fi
  echo "T0: ${n} test job(s)$([ "$iwyu" = true ] && echo ', iwyu_lite')$([ $store = true ] && echo ', store builds')"
  exit 0
fi

# ---- iwyu job --------------------------------------------------------------------------------------------------
if [ $mode = iwyu ]; then
  mapfile -t files < <(python3 -c 'import json,sys; print("\n".join(json.load(open(sys.argv[1] + "/plan.json")).get("files", [])))' "$plan")
  r=green; t=$(date +%s)
  if python3 -I tools/ci/iwyu_lite.py --build build ${SF_IWYU_CXX:+--cxx "$SF_IWYU_CXX"} -j 4 --max-fanout 40 --files "${files[@]}" > "$out/iwyu.log" 2>&1; then
    echo "T0: $(head -1 "$out/iwyu.log") ($(($(date +%s) - t)) s)"
  else
    cat "$out/iwyu.log"; cp "$out/iwyu.log" "$out/output.txt"; r=red
  fi
  echo "{\"result\": \"$r\", \"s\": $(($(date +%s) - t))}" > "$out/iwyu.json"
  exit 0
fi

# ---- test job (shard K) ----------------------------------------------------------------------------------------
tier=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1] + "/plan.json")).get("tier", "ready"))' "$plan")
export SF_TEST_AREA=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1] + "/plan.json")).get("unit_areas", ""))' "$plan")
[ -z "$SF_TEST_AREA" ] && unset SF_TEST_AREA
rx=$(python3 -I tools/ci/shard.py regex "$plan/shards.json" "$k")
python3 -I tools/ci/shard.py costdata "$plan/shards.json" "$k" build/Testing/Temporary/CTestCostData.txt # ctest starts the slowest first
ntests=$(python3 -c 'import json,sys; print(len(json.load(open(sys.argv[1]))["shards"][int(sys.argv[2])]))' "$plan/shards.json" "$k")
echo "T0 test job $k: $ntests test(s)"
args=(-j 4); [ "$rx" != . ] && args+=(-R "$rx")
# A test with no TIMEOUT of its own ends here, named TIMEOUT and red, long before the job's limit (ctest's default is 25 min).
args+=(--timeout 600)
args+=(-E '^marks$') # (passed above, on this tree: ~1 min of a runner's four slots, 11-11 qa-lean)
# The screen. A filter run plays on the full run's (ci.yml: xvfb, 1920x1080, UI scale 1.0): offscreen has 768 lines, the scale is .85 there, and a press by a
# share of the window lands elsewhere, so a green filter run said nothing about the full run (12-31, ui_picture_stroke_second_try_lift). The other tiers: offscreen.
# With pictures (.t0-filter line 3 "shots") too: they stay as they were, and their 2880x1800 runs don't fit a screen of 1080 lines.
screen=(env SDL_VIDEO_DRIVER=offscreen); said=""
if [ "$tier" = filter ] && [ "$(sed -n 3p .t0-filter 2>/dev/null)" = shots ]; then said=" (offscreen for the pictures: this run does NOT speak for the full run, whose screen and UI scale differ)"
elif [ "$tier" = filter ]; then screen=(xvfb-run -a -s "-screen 0 1920x1080x24" env -u SDL_VIDEO_DRIVER); fi
screen+=(LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe)
echo "T0 test job $k: screen: ${screen[*]}$said"
t=$(date +%s)
# The tests run in the background and the shell waits, so a SIGTERM reaches this trap at once. A full run once died here (exit
# 143, no artifact): the warm UI servers had grown past the runner's 16 GB and the kernel's OOM kill took the job with it
# (tools/test/warm_ui.py MAX_MB). The trap and the memory line below say why, should a runner ever do that again.
trap 'echo "[t0] SIGTERM $(date +%T)"; free -m; ps -eo pid,ppid,rss,etime,args --sort=-rss | cut -c1-150 | head -8; sudo dmesg 2>/dev/null | grep -i -E "out of memory|oom" | tail -3; tail -4 "$out/ctest.log"; exit 143' TERM
( while sleep 60; do echo "[t0 $(date +%T)] mem used $(free -m | awk 'NR==2{print $3 " avail " $7}') MB, $(grep -c ' Test  *#' "$out/ctest.log" 2>/dev/null) tests done"; done ) &
tick=$!
"${screen[@]}" \
  python3 tools/test/run.py --build build --junit build/ctest.xml --times "$out/times.tsv" -- "${args[@]}" > "$out/ctest.log" 2>&1 & wait $!; rc=$?
kill $tick 2>/dev/null
pkill -f 'build/sculptforge --ui-serve' 2>/dev/null # (a pool the fixture cleanup missed)
test_s=$(($(date +%s) - t))
tail -40 "$out/ctest.log"
ran=$(sed -n 's/^== \([0-9]*\) run.*/\1/p' "$out/ctest.log" | tail -1)
failed=""; result=red
if [ $rc -eq 0 ] && [ -n "$ran" ]; then result=green
else
  # Red: what failed (ctest's list from the first run, run.py's FAILED / over-budget lines), then their output.
  { echo "LastTestsFailed.log:"; cat build/Testing/Temporary/LastTestsFailed.log 2>/dev/null
    grep -E '^(FAILED|CRASHED|over budget|GPU lost): ' "$out/ctest.log"; } > "$out/failed.txt"
  failed=$( { sed -n 's/^FAILED: \([^ ]*\)$/\1/p; s/^over budget: \([^ ]*\).*/\1/p' "$out/ctest.log"; } | sort -u | tr '\n' ' ')
  [ -z "$failed" ] && failed=$(sed -n 's/^[0-9]*://p' build/Testing/Temporary/LastTestsFailed.log 2>/dev/null | sort -u | tr '\n' ' ')
  if [ -n "$failed" ]; then
    "${screen[@]}" timeout 900 \
      ctest --test-dir build --output-on-failure -R "^($(echo $failed | tr ' ' '|'))\$" 2>&1 | python3 -I tools/ci/verdict.py unpassed | tail -300 > "$out/output.txt"
  else
    tail -300 "$out/ctest.log" > "$out/output.txt"
  fi
  # A failing UI script's replay (monkey / mode matrix: replay-*.sfui) and FAIL-*.png go with the artifact: without them a
  # runner-only failure (11-24: ui_monkey seed 4 green on every laptop run) leaves nothing to replay. A few files, not the shots.
  mkdir -p "$out/ui-fails"
  find build/ui-shots -type f \( -name 'replay-*.sfui' -o -name 'FAIL-*.png' \) 2>/dev/null | head -40 | while read -r f; do
    cp "$f" "$out/ui-fails/$(basename "$(dirname "$f")")-$(basename "$f")"
  done
  for f in build/crashes/*/try-?.txt; do # (what a crashed test said, first try and retry: tools/test/run.py)
    [ -f "$f" ] && cp "$f" "$out/ui-fails/crash-$(basename "$(dirname "$f")")-$(basename "$f")"
  done
fi
# SF_T0_SHOTS=1 on a filter run (.t0-filter line 3): the tests' pictures go with the result, FAIL-*.png too, so a red run's never look
# like good ones. A UI test registered without --size first runs its script at 1440x900 and 2880x1800 too (t0_filter.py sized); one that
# fails there makes the job red. Over 300 MB a job none go, and shots.txt says why: a silent half of them would be worse.
if [ "$tier" = filter ] && [ "$(sed -n 3p .t0-filter 2>/dev/null)" = shots ]; then
  if ! "${screen[@]}" python3 -I tools/ci/t0_filter.py sized "$k" "$plan/shards.json" > "$out/sized.txt" 2>&1; then
    result=red; failed="$failed $(sed -n 's/^FAILED: size runs.*/size_runs/p;t;s/^FAILED: \([^ :]*\).*/\1/p' "$out/sized.txt" | paste -sd' ')"; [ -n "${failed// /}" ] || failed=size_runs
    cat "$out/sized.txt" >> "$out/output.txt"
  fi
  cat "$out/sized.txt"
  mapfile -d '' -t pngs < <(find build/ui-shots -type f -name '*.png' ! -path '*/thumbs/*' ! -path '*/library/*' ! -path '*/starter-meshes/*' -printf '%P\0' 2>/dev/null)
  mb=0; [ ${#pngs[@]} -gt 0 ] && mb=$(cd build/ui-shots && printf '%s\0' "${pngs[@]}" | du -cm --files0-from=- | tail -1 | cut -f1)
  if [ "$mb" -gt 300 ]; then echo "job $k: ${#pngs[@]} pictures are $mb MB (> 300): none sent, name fewer tests" > "$out/shots.txt"
  else
    mkdir -p "$out/ui-shots"
    [ ${#pngs[@]} -gt 0 ] && (cd build/ui-shots && printf '%s\0' "${pngs[@]}" | xargs -0 cp --parents -t "$OLDPWD/$out/ui-shots")
    echo "job $k: ${#pngs[@]} pictures, $mb MB" > "$out/shots.txt"
  fi
  cat "$out/shots.txt"
fi
# The first try of a test that passed only on its retry (tools/test/run.py keeps its log and pictures), green job or red.
for f in build/first-try/*/*; do
  [ -f "$f" ] && mkdir -p "$out/ui-fails" && cp "$f" "$out/ui-fails/first-try-$(basename "$(dirname "$f")")-$(basename "$f")"
done
# Every failed case of every red test, and what passed only on a retry, from the whole log (output.txt above is a tail).
python3 -I tools/ci/verdict.py report "$out/ctest.log" "$out" $failed || echo "T0: no report.json (verdict.py report failed)"
python3 -I -c 'import json,sys; k,res,failed,ran,tests,s=sys.argv[1:7]; json.dump({"shard": int(k), "result": res, "failed": failed.split(), "ran": int(ran or 0), "tests": int(tests), "test_s": int(s)}, open(sys.argv[7] + "/shard.json", "w"))' \
  "$k" "$result" "$failed" "${ran:-0}" "$ntests" "$test_s" "$out"
echo "T0 test job $k: $result${failed:+: $failed} ($ran run, $test_s s)"
exit 0
