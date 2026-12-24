#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/release.sh --hotfix (docs/releasing.md "Hotfix"): the parts that need only git, run on a throwaway origin + clone.
#   step pick: refused for a minor/major bump, a wrong base tag, --rebuild, a beta, a sha not on main, an ineligible diff
#   (names the path, says "use the full train"), a conflicting pick (nothing left half-applied); an eligible pick makes
#   hotfix/X.Y.Z from the tag with the commit cherry-picked -x and prints the "PC suite skipped" record.
#   step merge: the tagged hotfix head goes into main with a --no-ff merge (parents: main, the hotfix head), the tag is main's
#   ancestor, main gets the bump, and main's own later commits stay.
# (The stage and promote steps that talk to GitHub, and merge-queue.sh --hotfix, are read in tests/release_overlap_test.sh's
# static checks and by a person; nothing here reaches the network.)
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
fail() { echo "FAIL: $*" >&2; exit 1; }
trap 'echo "FAIL: release_hotfix_test.sh line $LINENO: $BASH_COMMAND (exit $?; git $(git --version | cut -d" " -f3), bash $BASH_VERSION)" >&2' ERR # a command that stops the script under set -e without a fail line
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t HOME=$T/home
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 # (no hooks path, no signing, from the machine running this)
export SF_HOTFIX_STATE=$T/state SF_HOLD_MAIN=$T/hold-main SF_BATCH_GO=$T/go
mkdir -p "$T/go" && echo 'input: test' | tee "$T/go/0.1.2" > "$T/go/0.1.3"
mkdir -p "$HOME"

git init -q --bare "$T/origin.git"
git clone -q "$T/origin.git" "$T/seed" 2>/dev/null
cd "$T/seed"
git checkout -q -b main
mkdir -p scripts tools/release tools/ci src/app src/core changes docs
cp "$ROOT/scripts/release.sh" scripts/
cp "$ROOT/tools/release/hotfix_eligible.py" "$ROOT/tools/release/paperwork_only.py" tools/release/
cp "$ROOT/tools/ci/site_lane.txt" tools/ci/
printf 'project(SculptForge VERSION 0.1.1 LANGUAGES C CXX)\nset(SCULPTFORGE_PRERELEASE "")\n' > CMakeLists.txt
printf '## [Unreleased]\n\n## [0.1.1] - 2026-01-01\n' > CHANGELOG.md
printf 'a\nb\nc\n' > src/app/IosShell.mm
printf 'x\n' > src/app/UiScale.cpp
printf 'x\n' > src/core/Mesh.cpp
git add -A && git commit -qm "base" && git tag v0.1.1
# A: an iOS fix with its note (eligible). B: an engine change (not). D, E: two edits of one line (E alone conflicts on the tag).
printf 'a\nB2\nc\n' > src/app/IosShell.mm; printf 'fixed: ios\n' > changes/fix-ios.md
git add -A && git commit -qm "A: ios fix" && A=$(git rev-parse HEAD)
printf 'y\n' > src/core/Mesh.cpp; git add -A && git commit -qm "B: engine" && B=$(git rev-parse HEAD)
printf 'a\nB2\nc\nd\n' > src/app/UiScale.cpp; git add -A && git commit -qm "D: ui" && D=$(git rev-parse HEAD)
printf 'a\nB2\nc\nd\ne\n' > src/app/UiScale.cpp; git add -A && git commit -qm "E: ui again" && E=$(git rev-parse HEAD)
git push -q origin main v0.1.1
git checkout -q -b side main~0 && printf 'z\n' > src/app/UiScale.cpp && git add -A && git commit -qm "S: never on main" && S=$(git rev-parse HEAD)
git push -q origin side
git checkout -q main

# fresh clone per case; run_pick ARGS... prints the output, sets rc
rc=0 out=
fresh() { rm -rf "$T/w"; git clone -q "$T/origin.git" "$T/w" 2>/dev/null; cd "$T/w"; git checkout -q main; git fetch -q origin side; }
rel() { rc=0; out=$(scripts/release.sh "$@" 2>&1) || rc=$?; }

fresh
rel 0.2.0 --stage --hotfix v0.1.1 "$A" --only pick
[ $rc = 2 ] && grep -q "minor or major" <<<"$out" || fail "a minor bump must be refused: rc=$rc $out"
rel 0.1.3 --stage --hotfix v0.1.1 "$A" --only pick
[ $rc = 2 ] && grep -q "must follow the last tag v0.1.2" <<<"$out" || fail "a skipped patch must be refused: rc=$rc $out"
rel 0.1.2 --stage --hotfix v0.1.1 "$A" --rebuild --only pick
[ $rc = 2 ] || fail "--hotfix --rebuild must be refused: rc=$rc $out"
rel 0.1.2-beta.1 --stage --hotfix v0.1.1 "$A" --only pick
[ $rc = 2 ] || fail "a hotfix beta must be refused: rc=$rc $out"
rel 0.1.2 --stage --hotfix v0.1.1 --only pick
[ $rc = 2 ] && grep -q "usage" <<<"$out" || fail "no sha must print the usage: rc=$rc $out"

fresh
rel 0.1.2 --stage --hotfix v0.1.1 "$S" --only pick
[ $rc != 0 ] && grep -q "is not on origin/main" <<<"$out" || fail "a sha not on main must be refused: rc=$rc $out"
[ "$(git rev-parse --abbrev-ref HEAD)" = main ] || fail "a refused pick must leave the checkout on main"

fresh
rel 0.1.2 --stage --hotfix v0.1.1 "$A" "$B" --only pick
[ $rc != 0 ] && grep -q "src/core/Mesh.cpp" <<<"$out" && grep -q "use the full train" <<<"$out" || fail "an engine file must be refused by name: rc=$rc $out"

fresh
rel 0.1.2 --stage --hotfix v0.1.1 "$E" --only pick
[ $rc != 0 ] && grep -q "does not apply clean" <<<"$out" || fail "a conflicting pick must be refused: rc=$rc $out"
[ -z "$(git status --porcelain --untracked-files=no)" ] || fail "a conflict must leave nothing half-applied"
[ ! -e .git/CHERRY_PICK_HEAD ] || fail "the cherry-pick must be aborted"

fresh
rel 0.1.2 --stage --hotfix v0.1.1 "$D" "$E" "$A" --only pick # the order given is the order picked; D, E, A all apply
[ $rc = 0 ] || fail "an eligible hotfix must pass: rc=$rc $out"
grep -q "hotfix: PC suite skipped (eligible: [0-9]* files, all allowlisted)" <<<"$out" || fail "the record is missing: $out"
# the strict speed checks: skipped on that very answer of hotfix_eligible.py, run on any other (a hotfix with the full PC suite), and a
# normal stage never skips them, whatever its environment says
line=$(grep -o "hotfix: PC suite skipped (eligible: [0-9]* files, all allowlisted)" <<<"$out" | head -1)
fn=$(grep '^timing_skipped() ' "$ROOT/scripts/release.sh") || fail "release.sh has no timing_skipped"
HOTFIX=1 HOTFIX_LINE=$line bash -uc "$fn; timing_skipped" || fail "an eligible hotfix must skip the speed checks: $line"
HOTFIX=1 HOTFIX_LINE="hotfix: full PC suite (engine files: 2)" bash -uc "$fn; timing_skipped" && fail "a hotfix with the full PC suite skipped the speed checks"
HOTFIX=1 HOTFIX_LINE= bash -uc "$fn; timing_skipped" && fail "a hotfix without an answer skipped the speed checks"
HOTFIX= HOTFIX_LINE=$line bash -uc "$fn; timing_skipped" && fail "a normal stage skipped the speed checks"
[ "$(git rev-parse --abbrev-ref HEAD)" = hotfix/0.1.2 ] || fail "the checkout must be on hotfix/0.1.2"
[ "$(git log --format=%s v0.1.1..HEAD | tr '\n' '|')" = "A: ios fix|E: ui again|D: ui|" ] || fail "picks out of order: $(git log --format=%s v0.1.1..HEAD)"
# (a variable, not `git log | grep -q`: grep -q quits at the first match, git then dies of SIGPIPE, and under pipefail that reads as "no match")
picked=$(git log --format=%B v0.1.1..HEAD)
grep -qF "(cherry picked from commit $A)" <<<"$picked" || fail "cherry-pick -x line missing: $picked"
# run again: the picks already made are skipped
rel 0.1.2 --stage --hotfix v0.1.1 "$D" "$E" "$A" --only pick
[ $rc = 0 ] && [ "$(git rev-list --count v0.1.1..HEAD)" = 3 ] && grep -q "already picked" <<<"$out" || fail "a second run must skip the finished picks: rc=$rc $out"

# --- step merge: the bump, the tag, then the merge into main ---
fresh
rel 0.1.2 --stage --hotfix v0.1.1 "$A" --only pick
[ $rc = 0 ] || fail "pick before merge: $out"
printf 'project(SculptForge VERSION 0.1.2 LANGUAGES C CXX)\nset(SCULPTFORGE_PRERELEASE "")\n' > CMakeLists.txt
printf '## [Unreleased]\n\n## [0.1.2] - 2026-01-02\n\n## [0.1.1] - 2026-01-01\n' > CHANGELOG.md
git rm -q --cached changes/fix-ios.md && rm changes/fix-ios.md
git add -A && git commit -qm "Release 0.1.2: version files, CHANGELOG section, guide"
git tag v0.1.2
# main moved on meanwhile (another train's work): it stays
( cd "$T/seed" && printf 'later\n' > src/app/UiScale.cpp && git add -A && git commit -qm "later on main" && git push -q origin main )
before=$(git ls-remote origin refs/heads/main | cut -f1)
rel 0.1.2 --yes --hotfix --only merge
[ $rc = 0 ] || fail "step merge: rc=$rc $out"
git fetch -q origin main
main=$(git rev-parse origin/main)
git merge-base --is-ancestor v0.1.2 "$main" || fail "the tag must be an ancestor of main"
[ "$(git rev-parse "$main^1")" = "$before" ] || fail "main's first parent must be its old tip (--no-ff merge)"
[ "$(git rev-parse "$main^2")" = "$(git rev-parse v0.1.2)" ] || fail "main's second parent must be the hotfix head"
bumped=$(git show "$main:CMakeLists.txt")
grep -q "VERSION 0.1.2" <<<"$bumped" || fail "main must have the bump: $bumped"
[ "$(git show "$main:src/app/UiScale.cpp")" = "later" ] || fail "main's own later commit must stay"
[ "$(git rev-parse HEAD)" = "$main" ] || fail "this checkout must end at main's tip"
rel 0.1.2 --yes --hotfix --only merge
[ $rc = 0 ] && grep -q "on main already" <<<"$out" || fail "merge again must be a no-op: rc=$rc $out"
echo "release_hotfix: ok"
