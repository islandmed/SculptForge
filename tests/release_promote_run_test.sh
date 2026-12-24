#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
# release.yml, job locate, step find: a dry run (and the mac sign test) takes a Packages run by id only when that run built every platform.
# The step's own text runs here with a fake gh that answers from files through the real jq. No network.
set -u
root=$(cd "$(dirname "$0")/.." && pwd); wf=${1:-$root/.github/workflows/release.yml}; fail=0
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT; mkdir -p "$t/bin" "$t/repo"
awk '/^      - id: find$/ {s = 1} s && /^        run: \|$/ {r = 1; next} r && /^ {0,9}[^ ]/ {exit} r {sub(/^ {10}/, ""); print}' "$wf" > "$t/step.sh"
grep -q 'PROMOTE_RUN' "$t/step.sh" || { echo "FAIL: step find of $wf not found"; exit 1; }
printf '#!/bin/bash\nf=%s/$(tr / _ <<<"${2%%%%\\?*}").json; [ -f "$f" ] || exit 1\nexec jq -r "$4" "$f"\n' "$t" > "$t/bin/gh"; chmod +x "$t/bin/gh"
cd "$t/repo" && git init -q . && printf 'project(SculptForge VERSION 1.2.3)\nset(SCULPTFORGE_PRERELEASE "")\n' > CMakeLists.txt && git add -A &&
  git -c user.name=t -c user.email=t@t.invalid commit -qm x || exit 1
sha=$(git rev-parse HEAD)
for b in main staging; do echo '{"status":"behind"}' > "$t/repos_o_r_compare_$b...$sha.json"; done
run_() { # id path event branch: a finished green run
  printf '{"id":%s,"path":".github/workflows/%s","conclusion":"success","event":"%s","head_branch":"%s","head_repository":{"full_name":"o/r"}}\n' "$@" > "$t/repos_o_r_actions_runs_$1.json"; }
jobs_() { # id, then name=conclusion...
  local id=$1 j; shift
  for j; do printf '{"id":9,"name":"%s","conclusion":"%s"}\n' "${j%=*}" "${j##*=}"; done | jq -s '{jobs: .}' > "$t/repos_o_r_actions_runs_${id}_jobs.json"; }
W='Windows x64 (installer, .zip)=success'
run_ 1 packages.yml workflow_dispatch ci/x; jobs_ 1 "$W" 'macOS (universal .dmg)=success' 'Record checksums=success'
run_ 2 packages.yml workflow_dispatch ci/x; jobs_ 2 "$W" 'macOS (universal .dmg)=skipped' 'Record checksums=skipped'   # only=windows
run_ 3 packages.yml workflow_dispatch ci/x                                                                             # its jobs: no answer
run_ 4 release.yml push main
run_ 5 packages.yml workflow_dispatch ci/x; jobs_ 5 "$W" 'Not Record checksums=success'
case_() { # name run mac-test(true|false) want(run id, or refused)
  local got rc
  : > "$t/out"
  got=$(PATH=$t/bin:$PATH GITHUB_OUTPUT=$t/out GITHUB_REF=refs/tags/v0.0.0-signtest.1 REF_NAME=v0.0.0-signtest.1 TAG=$sha REPO=o/r DRY_RUN=true PROMOTE_RUN=$2 MAC_SIGN_TEST=$3 \
    bash -e "$t/step.sh" 2>&1); rc=$?
  if [ "$4" = refused ]; then [ $rc = 1 ] && grep -q 'did not build every platform' <<<"$got" && ! grep -q '^run-id=' "$t/out"
  else [ $rc = 0 ] && grep -qx "run-id=$4" "$t/out"; fi && echo "ok   $1" || { echo "FAIL $1 (exit $rc)"; sed 's/^/       /' <<<"$got"; fail=1; }
}
for m in false true; do
  case_ "every platform, mac sign test $m: taken" 1 $m 1
  case_ "Windows only, mac sign test $m: refused" 2 $m refused
  case_ "GitHub does not list its jobs, mac sign test $m: refused" 3 $m refused
  case_ "a job with a name like it, mac sign test $m: refused" 5 $m refused
done
case_ "a Release run: taken as before" 4 false 4
[ $fail = 0 ] && echo "release_promote_run: all ok"
exit $fail
