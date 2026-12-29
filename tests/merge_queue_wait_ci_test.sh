#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/merge-queue.sh wait_ci (ctest merge_queue_wait_ci): only a FINISHED run's conclusion is judged. A `gh run watch` that
# errors while the run is still going is retried (0.14.1: read as red, the merger landed main by hand); a run whose state can't be
# read is "unknown", never "failure". Stand-in gh and sleep, no network.
set -euo pipefail
unset V BATCH_GO SF_BATCH_GO; unset -f before_staging_push # (a release stage that runs this suite: never its real go folder)
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
mkdir -p "$S/bin" "$S/home" "$S/state" "$S/repo"
printf '#!/bin/sh\nexit 0\n' > "$S/bin/sleep"
# gh state: $GH_STATE/view = lines, one per `run view` call (the last repeats; ERROR = the call fails); `run watch` always errors
cat > "$S/bin/gh" <<'STUB'
#!/bin/bash
n() { local c=0; [ -f "$GH_STATE/$1.n" ] && c=$(cat "$GH_STATE/$1.n"); echo $((c + 1)) > "$GH_STATE/$1.n"; echo $((c + 1)); }
case "$*" in
  "run list"*) if [ "$(n list)" = 1 ]; then :; else echo 777; fi ;;
  "workflow run"*) ;;
  "run view"*"--json jobs"*) [ -f "$GH_STATE/annot" ] && echo 4242 ;;
  "api repos/"*"check-runs/4242/annotations"*) cat "$GH_STATE/annot" ;;
  "run watch"*) echo "HTTP 502: Bad Gateway" >&2; exit 1 ;;
  "run view"*"--json status,conclusion"*)
     i=$(n view); l=$(sed -n "${i}p" "$GH_STATE/view"); [ -n "$l" ] || l=$(tail -1 "$GH_STATE/view")
     [ "$l" = ERROR ] && { echo "error connecting to api.github.com" >&2; exit 1; }
     echo "$l" ;;
esac
STUB
chmod +x "$S/bin/gh" "$S/bin/sleep"
export PATH=$S/bin:$PATH HOME=$S/home GH_STATE=$S/state REPO=x/y SF_CI_POLL_SLEEP=0 SF_CI_ERR_MAX=4
git init -q "$S/repo" && cd "$S/repo"
git -c user.name=t -c user.email=t@t commit -q --allow-empty -m x
git update-ref refs/remotes/origin/staging HEAD
# shellcheck disable=SC1090
eval "$(sed -n '/^wait_ci()/,/^run_serial()/p' "$ROOT/scripts/merge-queue.sh" | sed '$d')"
die() { echo "die: $*" >&2; exit 1; }
run() { rm -f "$GH_STATE"/*; printf '%s\n' "$@" > "$GH_STATE/view"; wait_ci staging 2>"$S/err"; }
views() { cat "$GH_STATE/view.n" 2>/dev/null || echo 0; }

# 1. the watch errors while the run is still going; it finishes green: success, not red
out=$(run "in_progress " "queued " "in_progress " "completed success")
[ "$out" = success ] || fail "a watch error while running was judged '$out': $(cat "$S/err")"
# 2. a read error between polls is retried too
out=$(run "in_progress " ERROR "completed success")
[ "$out" = success ] || fail "a view error was judged '$out'"
# 3. a run that finishes red is red; cancelled is not success either
[ "$(run "in_progress " "completed failure")" = failure ] || fail "a failed run was not reported as failure"
[ "$(run "completed cancelled")" = failure ] || fail "cancelled was not failure"
# 4. a state that can never be read is unknown (SF_CI_ERR_MAX polls), never failure
out=$(run ERROR)
[ "$out" = unknown ] || fail "an unreadable state gave '$out', not unknown"
grep -q "could not be read" "$S/err" || fail "no message for an unreadable run"
# 5. infra_retry reran the failed jobs: the finished rerun's conclusion decides
infra_retry() { printf '%s\n' "in_progress " "completed success" > "$GH_STATE/view"; rm -f "$GH_STATE/view.n"; return 0; }
[ "$(run "completed failure")" = success ] || fail "a green rerun was not success"
infra_retry() { printf '%s\n' "completed failure" > "$GH_STATE/view"; rm -f "$GH_STATE/view.n"; return 0; }
[ "$(run "completed failure")" = failure ] || fail "a red rerun was not failure"
# 6. the stage output says what the run did about T0 (ci.yml step t0): the notice of the Changes job, read from its annotations
rm -f "$GH_STATE"/*; printf '%s\n' "completed success" > "$GH_STATE/view"
printf '%s\n' 'reused T0 4711 for tree abc123: shards Linux x86_64 (1/4), Linux x86_64 (2/4), Linux x86_64 (3/4), Linux x86_64 (4/4) skipped (full green T0 of t0/release/0.17.0)' 'something else' > "$GH_STATE/annot"
out=$(wait_ci staging 2>"$S/err"); [ "$out" = success ] || fail "the T0 note changed the verdict: '$out'"
grep -q '^   T0: reused T0 4711 for tree abc123: shards Linux x86_64 (1/4), Linux x86_64 (2/4), Linux x86_64 (3/4), Linux x86_64 (4/4) skipped' "$S/err" || fail "no 'reused T0' line in the stage output: $(cat "$S/err")"
rm -f "$GH_STATE"/*.n; printf '%s\n' 'no T0 reused for tree abc123: every job runs (no finished T0 run on a t0/ ref has this tree)' > "$GH_STATE/annot"
out=$(wait_ci staging 2>"$S/err"); [ "$out" = success ] || fail "the T0 note changed the verdict: '$out'"
grep -q '^   T0: no T0 reused for tree abc123: every job runs' "$S/err" || fail "no 'no T0 reused' line in the stage output: $(cat "$S/err")"
rm -f "$GH_STATE"/annot "$GH_STATE"/*.n
out=$(wait_ci staging 2>"$S/err"); [ "$out" = success ] || fail "no annotations changed the verdict: '$out'"
grep -q 'T0:' "$S/err" && fail "a T0 line without an annotation"
echo "merge-queue wait_ci: ok"
