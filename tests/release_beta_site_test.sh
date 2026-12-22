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
echo "release_beta_site: ok"
