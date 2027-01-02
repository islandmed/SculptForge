#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/release.sh build_guide (ctest release_beta_site): a beta's bump leaves website/ exactly as plain build_site.py writes it
# (0.16.16-beta.1 wrote the unreleased What's New into 8 pages and main's sitegate went red); a stable bump still builds the
# worktree's docs (its commit becomes the tag). Sandbox: a git repo with the real build_site.py, a stable tag, and a newer
# docs/guide edit that only a worktree build would publish.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
W=$S/wt
mkdir -p "$W/tools" "$W/docs" "$W/website"
cp -r "$ROOT/tools/guide" "$W/tools/guide"
cp -r "$ROOT/docs/guide" "$W/docs/guide"
cp "$ROOT/CMakeLists.txt" "$W/"
cp "$ROOT/docs/supporters.txt" "$W/docs/"
cp "$ROOT/README.md" "$W/" 2>/dev/null || true
for f in index.html supporters.html support.html founding.json members-live.json; do cp "$ROOT/website/$f" "$W/website/" 2>/dev/null || true; done
cd "$W"
# shellcheck disable=SC1090
eval "$(sed -n '/^build_guide()/,/^}/p' "$ROOT/scripts/release.sh")" # not source <(...): macOS bash 3.2 cannot
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@e GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@e
git init -q . && git add -A && git commit -q -m base
PRE=
build_guide # the published state at the last stable tag
git add -A && git commit -q -m site && git tag v0.0.1
page=$(ls docs/guide/*.md | grep -v -e whats-new -e README | head -1)
printf '\nA line written after the last stable release.\n' >> "$page"
git commit -q -am "docs after the tag"
base=$(git rev-parse HEAD)

# 1. a beta: website/ stays what plain build_site.py writes (the tag's docs), whatever the worktree docs say
PRE=beta.1 build_guide
[ -z "$(git status --porcelain -- website)" ] || fail "a beta bump changed website/: $(git status --porcelain -- website | head)"

# 2. a stable release: the worktree's docs are the guide (its commit becomes the tag)
PRE= build_guide
git status --porcelain -- website/guide | grep -q . || fail "a stable bump did not publish the worktree's docs"
git checkout -q -- website
[ "$(git rev-parse HEAD)" = "$base" ] || fail "the sandbox moved"

# 3. the bump empties ERRATA.txt for a stable release only
grep -qF "[ -n \"\$PRE\" ] || [ ! -f docs/guide/ERRATA.txt ] || sed -i" "$ROOT/scripts/release.sh" ||
    fail "release.sh's ERRATA handling is not stable-only"

# 4. a beta's bump stops when it would change a file the list names (that file is on the public site with its whole text), before it writes anything
mkdir -p tools/release changes
cp "$ROOT/tools/release/assemble_notes.py" tools/release/
cp "$ROOT/CHANGELOG.md" .
# shellcheck disable=SC1090
eval "$(sed -n '/^errata_beta_ok()/,/^}/p' "$ROOT/scripts/release.sh")"
die() { echo "DIE: $*"; exit 1; } # as release.sh: the step stops there (inside the $( ) below)
BASE=99.0.0 ONBRANCH= list='# Guide files whose text goes live.' other=$(basename "$page")
put() { git add -A && git commit -q --allow-empty -m "$1"; }
live() { put main && git update-ref refs/remotes/origin/main HEAD; } # this state is main
want() { # WHAT PRE REFUSAL-or-nothing
    local o rc=0
    o=$(PRE=$2; errata_beta_ok 2>&1) || rc=$?
    if [ -n "$3" ]; then { [ $rc != 0 ] && grep -qF -- "$3" <<<"$o"; } || fail "$1: not refused (rc $rc): $o"
    else [ $rc = 0 ] || fail "$1: refused: $o"; fi
    [ -z "$(git status --porcelain)" ] || fail "$1: it wrote something: $(git status --porcelain | head -3)"
}
echo "$list" > docs/guide/ERRATA.txt
printf -- '---\nwhats_new: **Beta thing**: new.\nadded: **Beta thing**: new.\ntour: none (a test)\n---\n' > changes/beta-thing.md
live
want "an empty list" beta.1 ""
printf '%s\nwhats-new.md  # a correction\n' "$list" > docs/guide/ERRATA.txt; live
want "What's New is listed and a note goes into it" beta.1 "docs/guide/whats-new.md (the notes in changes/ go into it)"
want "the same for a stable release, which empties the list" "" ""
ONBRANCH=1
want "the same with --on-branch, which never pushes main" beta.1 ""
ONBRANCH=
git rm -q changes/beta-thing.md; live
want "What's New is listed, no notes" beta.1 ""
echo 'A beta line.' >> docs/guide/whats-new.md; put "the branch changes it"
want "the branch itself changes a listed file" beta.1 "docs/guide/whats-new.md (its text here isn't main's)"
echo "$list" > docs/guide/ERRATA.txt; put "the list only on main"
want "only main's list names it" beta.1 "docs/guide/whats-new.md (its text here isn't main's)"
printf '%s\n%s  # a correction\n' "$list" "$other" > docs/guide/ERRATA.txt; live
echo 'A beta line.' >> docs/guide/whats-new.md; put "another file changes"
want "a file nobody lists changes" beta.1 ""
# ... and the bump asks before its first write
bump=$(sed -n '/^step_bump()/,/^}/p' "$ROOT/scripts/release.sh")
ask=$(grep -n '^    errata_beta_ok$' <<<"$bump" | cut -d: -f1) first=$(grep -n -m1 'assemble_notes.py' <<<"$bump" | cut -d: -f1)
[ -n "$ask" ] && [ -n "$first" ] && [ "$ask" -lt "$first" ] || fail "step_bump doesn't call errata_beta_ok before it writes the notes"
echo "release_beta_site: ok"
