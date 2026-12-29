#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Input's go for a release (~/Work/.sf/state/batch-go/X.Y.Z) is good for one staged commit (docs/releasing.md; 12-22: a second cut of a version
# started from a go its stage had already used). scripts/release.sh's own go functions with the real scripts/merge-queue.sh on a throwaway
# origin, no network: what stops before the push uses nothing; the push uses the go up and records the commit; the same commit stages again;
# another one needs a new go; the tag takes the commit staged last and no older one; a folder that can't be written pushes nothing; a hotfix
# stage does the same. (release.sh's stage and tag steps around them: release_beta_test.sh and release_hotfix_test.sh.)
set -euo pipefail
unset V BATCH_GO SF_BATCH_GO; unset -f before_staging_push # (a release stage that runs this suite: never its real go folder)
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; [ ! -s "$S/out" ] || sed 's/^/  | /' "$S/out" >&2; exit 1; }
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@example.invalid GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@example.invalid
export TMPDIR="$S/tmp" SF_HOLD_MAIN="$S/hold-main" SF_BATCH_GO="$S/go" SF_PROMOTE_WAIT_MIN=0 V=1.0.1
mkdir -p "$TMPDIR" "$S/go" "$S/bin"
# the queue asks for live runs on staging before it pushes: a stand-in gh, never the real one. $S/live holds a run's id while one is live.
printf '#!/bin/sh\n[ "$1 $2" != "run list" ] || [ ! -e "%s/live" ] || cat "%s/live"\nexit 0\n' "$S" "$S" > "$S/bin/gh"
sed -i "1a . \"$ROOT/tests/fake_gh_second_tries.sh\"" "$S/bin/gh"; chmod +x "$S/bin/gh"; export PATH="$S/bin:$PATH"
export SECOND="$S/second" SF_SECOND_TRIES="$S/second-tries" SF_HERDR="$S/bin/herdr"; mkdir -p "$SECOND" "$SF_SECOND_TRIES"
printf '#!/bin/sh\necho "$*" >> "%s/told"\necho agent_prompted\n' "$SECOND" > "$S/bin/herdr"; chmod +x "$S/bin/herdr"
GO=$S/go/$V USED=$S/go/used/$V

sed -n '/^BATCH_GO=/,/^\[ \$MODE != stage \] || stage_go$/p' "$ROOT/scripts/release.sh" | sed '$d' > "$S/go.sh"
grep -q '^tag_go()' "$S/go.sh" || fail "release.sh's go functions are not between BATCH_GO= and the stage_go call"
exports=$(sed -n 's/^ *export BATCH_GO; \(export -f before_staging_push .*\)$/\1/p' "$ROOT/scripts/release.sh")
[ -n "$exports" ] || fail "release.sh does not export before_staging_push to the merge queue"
call() { # call HOTFIX FUNCTION ARGS...: one of release.sh's go functions, as release.sh runs it
    local hot=$1; shift
    HOTFIX=$hot bash -c 'set -euo pipefail; . "$1"; shift; "$@"' _ "$S/go.sh" "$@"
}
stage() { # stage HOTFIX [REF]: release.sh's first check, then the real queue with the functions release.sh exports; sets rc
    local hot=$1 ref=${2:-HEAD}
    rc=0
    { call "$hot" stage_go && HOTFIX=$hot SF_STAGE_CI_REUSED="reused 1" bash -c 'set -euo pipefail; . "$1"; export V BATCH_GO; eval "$2"
        scripts/merge-queue.sh staging ${HOTFIX:+--hotfix} "$3"' _ "$S/go.sh" "$exports" "$ref"; } > "$S/out" 2>&1 || rc=$?
}
tag() { rc=0; call "" tag_go "$1" > "$S/out" 2>&1 || rc=$?; }
at() { git -C "$S/origin.git" rev-parse -q --verify "refs/heads/$1" || echo none; }
commit() { echo "$1" > "$1.txt"; git add -A; git commit -qm "$1"; git rev-parse HEAD; }

git init -q --bare -b main "$S/origin.git"
git clone -q "$S/origin.git" "$S/w" 2>/dev/null
cd "$S/w"; git checkout -q -B main
mkdir -p scripts tools/ci tools/release; cp "$ROOT/scripts/merge-queue.sh" scripts/; cp "$ROOT/tools/ci/no_revert.py" "$ROOT/tools/ci/second_tries.py" "$ROOT/tools/ci/site_lane.txt" tools/ci/
cp "$ROOT/tools/release/paperwork_only.py" tools/release/
base=$(commit base); git push -q origin main; git tag v1.0.0

# 1. no go, a file without input's line, a used go nothing was staged from: refused
git checkout -q -b batch; one=$(commit one)
stage ""; [ $rc = 2 ] && grep -q "no go for $V" "$S/out" && [ "$(at staging)" = none ] || fail "a stage ran without a go"
: > "$GO"; stage ""; [ $rc = 2 ] || fail "an empty file counted as a go"; rm "$GO"
mkdir -p "$S/go/used"; echo 'input: an old one' > "$USED"; stage ""; [ $rc = 2 ] || fail "a used go without a staged commit passed"
tag "$one"; [ $rc = 2 ] || fail "the tag took a used go without a staged commit"; rm "$USED"

# 2. what stops before the push uses nothing (here: main moved, the queue refuses)
printf 'input: the batch' > "$GO" # (no newline at the end: the record still starts on its own line)
git push -q origin "$(git commit-tree "main^{tree}" -p main -m site):refs/heads/main"
stage ""; [ $rc != 0 ] && [ "$(at staging)" = none ] || fail "the queue took a batch without main"
[ -s "$GO" ] && [ ! -e "$USED" ] || fail "a stage that pushed nothing used the go up"

# 2b. a run already live on staging: refused before the push, and input's go is still there for the next try
git fetch -q origin; git checkout -q -b live origin/main; commit live >/dev/null; echo 4242 > "$S/live"
stage ""; [ $rc != 0 ] && grep -q 'staging has live runs' "$S/out" && [ "$(at staging)" = none ] || fail "pushed over a live run"
[ -s "$GO" ] && [ ! -e "$USED" ] || fail "a refusal over a live run used the go up"
rm "$S/live"; git checkout -q batch

# 3. used/ can't be written: nothing is pushed, the go stays
git fetch -q origin; git merge -q -m "merge main" origin/main; one=$(git rev-parse HEAD)
rmdir "$S/go/used"; : > "$S/go/used"
stage ""; [ $rc != 0 ] && [ "$(at staging)" = none ] && [ -s "$GO" ] || fail "pushed with a go that could not be recorded"
grep -q "nothing was pushed" "$S/out" || fail "the reason is not named"
rm "$S/go/used"

# 4. the push uses the go up, with input's line and the commit; the tag takes it; the same commit stages again
stage ""; [ $rc = 0 ] && [ "$(at staging)" = "$one" ] || fail "a stage with a go"
[ ! -e "$GO" ] && [ "$(sed -n 1p "$USED")" = "input: the batch" ] && grep -q "^staged: $one 20" "$USED" || fail "the record: $(cat "$USED" 2>&1)"
tag "$one"; [ $rc = 0 ] || fail "the tag refused the staged commit"
tag "$base"; [ $rc = 2 ] && grep -q "was used for ${one:0:8}" "$S/out" || fail "the tag took a commit that was never staged"
git push -q --force origin "$base:refs/heads/main" "$base:refs/heads/staging"
stage ""; [ $rc = 0 ] && [ "$(at staging)" = "$one" ] && [ "$(grep -c "^staged: $one " "$USED")" = 2 ] || fail "the same commit did not stage again"

# 4b. the suite that runs beside the CI (--with) gets none of it: it tests this script, with made-up commits
git push -q --force origin "$base:refs/heads/main"
HOTFIX='' SF_STAGE_CI_REUSED="reused 1" S=$S bash -c '. "$1"; export V BATCH_GO; eval "$2"
    scripts/merge-queue.sh staging --with "{ declare -F; env | grep ^BATCH_GO; } > \"$S/with\"; true" HEAD' _ "$S/go.sh" "$exports" > "$S/out" 2>&1 || fail "a stage with a suite"
[ -e "$S/with" ] && ! grep -qE "before_staging_push|go_|BATCH_GO" "$S/with" || fail "the suite beside the CI got the go functions: $(cat "$S/with")"

# 5. another commit: refused before anything runs, and by the queue itself; a new go lets it through and the history stays
two=$(commit two)
stage ""; [ $rc = 2 ] && grep -q "needs a new one" "$S/out" && [ "$(at staging)" = "$one" ] || fail "another commit staged on a used go"
rc=0; bash -c '. "$1"; go_use "$2" staged' _ "$S/go.sh" "$two" > "$S/out" 2>&1 || rc=$?
[ $rc = 1 ] && ! grep -q "$two" "$USED" || fail "go_use took another commit on a used go"
echo 'input: with the fix' > "$GO"
tag "$one"; [ $rc = 0 ] || fail "the commit staged last must stay taggable while a new go waits"
stage ""; [ $rc = 0 ] && [ "$(at staging)" = "$two" ] && [ ! -e "$GO" ] || fail "a new go did not let another commit stage"
[ "$(cut -d' ' -f1 "$USED" | tr '\n' ' ')" = "input: staged: staged: staged: input: staged: " ] || fail "the history was not kept: $(cat "$USED")"

# 6. the tag: the commit staged last, no older one (not on a new go either); none once input deleted the record
tag "$two"; [ $rc = 0 ] || fail "the tag refused the commit staged last"
tag "$one"; [ $rc = 2 ] || fail "the tag took an older staged commit"
echo 'input: again' > "$GO"; tag "$one"; [ $rc = 2 ] || fail "a new go let an older staged commit be tagged"
rm "$GO"; mv "$USED" "$S/kept"; tag "$two"; [ $rc = 2 ] && grep -q "withdraws a go by deleting it" "$S/out" || fail "tagged on a withdrawn go"

# 6b. main got an earlier version's paperwork during the stage: the queue landed the staged commit merged with it, and that merge is what
# gets tagged. A site push on top is not, and a branch landed on top (a merge too, but with code) is refused and not recorded.
mv "$S/kept" "$USED"
on_main() { # on_main FILE [PARENT2]: main = the staged commit + FILE
    git checkout -q --detach "$two"; mkdir -p "$(dirname "$1")"; echo x > "$1"; git add -A
    land=$(git commit-tree "$(git write-tree)" -p "$two" ${2:+-p "$2"} -m land); git reset -q --hard; git push -q --force origin "$land:refs/heads/main"
}
landed() { rc=0; call "" go_landed "$two" > "$S/out" 2>&1 || rc=$?; }
on_main website/index.html; landed
[ $rc = 0 ] && [ "$(call "" go_last)" = "$two" ] || fail "a push on top of the staged commit went on record as staged"
on_main src/core/Mesh.cpp "$base"; landed
[ $rc = 1 ] && grep -q "more than release paperwork" "$S/out" && [ "$(call "" go_last)" = "$two" ] || fail "a branch landed on the staged commit went on record as staged"
tag "$land"; [ $rc = 2 ] || fail "a branch landed on the staged commit can be tagged"
on_main website/index.html "$base"; landed; [ $rc = 0 ] || fail "the paperwork merge was not recorded"
tag "$land"; [ $rc = 0 ] || fail "the landed paperwork merge can't be tagged: $(cat "$USED")"
rm "$USED"; git checkout -q batch

# 7. no stage (--only bump --staged, a beta): an unused go, used up by the tag; the tag step can run again after a failed push
echo 'input: a beta' > "$GO"; tag "$two"; [ $rc = 0 ] && [ -e "$GO" ] || fail "an unused go at the tag"
call "" go_use "$two" tagged && [ ! -e "$GO" ] && grep -q "^tagged: $two " "$USED" || fail "the tag did not use the go up"
tag "$two"; [ $rc = 0 ] || fail "the tag step can't run again"
tag "$one"; [ $rc = 2 ] || fail "a go used by one tag let another commit be tagged"; rm "$USED"

# 8. a hotfix stage does the same: main stays, the go is used at the push, another head needs a new one
git push -q --force origin "$base:refs/heads/main" ":refs/heads/staging"; main=$(at main)
git checkout -q -b "hotfix/$V" v1.0.0; hot=$(commit hot)
stage 1; [ $rc = 2 ] && [ "$(at staging)" = none ] || fail "a hotfix staged without a go"
echo 'input: a crash' > "$GO"
stage 1; [ $rc = 0 ] && [ "$(at staging)" = "$hot" ] && [ "$(at main)" = "$main" ] && grep -q "^staged: $hot " "$USED" && [ ! -e "$GO" ] || fail "the hotfix stage"
stage 1; [ $rc = 0 ] || fail "the same hotfix head did not stage again"
commit hot2 >/dev/null; stage 1; [ $rc = 2 ] && [ "$(at staging)" = "$hot" ] || fail "another hotfix head staged on a used go"

# 9. a landing that is no release never asks for a go
rm -rf "$S/go"; git checkout -q -B land origin/main; land=$(commit land)
SF_STAGE_CI_REUSED="reused 1" scripts/merge-queue.sh staging > "$S/out" 2>&1 && [ "$(at main)" = "$land" ] && [ ! -e "$S/go" ] || fail "a plain landing"

# 10. a hotfix checkout with its tag's older merge-queue.sh (no before_staging_push): release.sh uses the go up itself, once, before that queue
# runs (release_beta_test.sh runs it); the queue on main does ask
grep -q before_staging_push "$ROOT/scripts/merge-queue.sh" || fail "merge-queue.sh never asks for the go"
echo "release_go: ok"
