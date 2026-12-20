#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/release.sh announce_check / announce_write (ctest release_announce): the #announcements post is the launch post.
# Stage: state/launch/X.Y.Z.json's "post" must be what the tree would announce (a stale file stops it). Promote (step prep):
# the JSON is re-read, the post is committed as .github/announcements/release-X.Y.Z.md and "pushed", a rerun changes nothing,
# and a beta does neither. Sandbox git repo; release.sh's functions are the real ones.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
mkdir -p "$S/home" "$S/launch" "$S/wt/tools/release" "$S/wt/docs/legal"
export PYTHONDONTWRITEBYTECODE=1 HOME=$S/home SF_LAUNCH_DIR=$S/launch V=9.9.9 PRE="" GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
cd "$S/wt"
cp "$ROOT/tools/check_marks.py" tools/
cp "$ROOT/tools/release/announce_text.py" tools/release/
cp "$ROOT/docs/legal/trademarks.md" docs/legal/
git init -q .
git config user.email t@example.org
git config user.name t
git add -A && git commit -q -m base
ok() { printf '   ok: %s\n' "$*"; }
die() { printf 'DIE: %s\n   fix: %s\n' "$1" "${2:-}"; exit 1; }
resume() { echo "resume $1"; }
pushed=0
push_main() { pushed=$((pushed + 1)); }
AUTHOR_NAME=t AUTHOR_EMAIL=t@example.org
for fn in lockretry commit announce_check announce_write; do
    # shellcheck disable=SC1090
    eval "$(awk -v f="$fn" '$0 ~ "^" f "\\(\\) \\{" { p = 1; print; if ($0 ~ /\}[[:space:]]*$/ && $0 !~ /\{[[:space:]]*$/) exit; next } p { print } p && /^}/ { exit }' "$ROOT/scripts/release.sh")"
done
declare -F announce_write >/dev/null && declare -F commit >/dev/null && declare -F lockretry >/dev/null || fail "the functions were not loaded"
F=$S/launch/$V.json
POST="SculptForge $V is out. You can start from a parametric head now. It is built on an open-source head model (Apache-2.0)."

# 1. no launch JSON: both pass, nothing written, nothing pushed
announce_check >/dev/null || fail "no launch JSON failed the stage check"
announce_write >/dev/null || fail "no launch JSON failed the promote"
{ [ ! -e ".github/announcements/release-$V.md" ] && [ $pushed = 0 ]; } || fail "wrote or pushed without a post"

# 2. a post: the stage passes, the promote writes the file, commits it and pushes main once
printf '{"line":"x","post":"%s"}' "$POST" > "$F"
announce_check >/dev/null || fail "a clean post failed the stage check"
announce_write >/dev/null || fail "a clean post failed the promote"
[ "$(cat ".github/announcements/release-$V.md")" = "$POST" ] || fail "the file is not the post: $(cat ".github/announcements/release-$V.md")"
{ [ $pushed = 1 ] && [ -z "$(git status --porcelain)" ]; } || fail "not committed and pushed once: $pushed $(git status --porcelain)"
git log -1 --format=%s | grep -q "launch post for $V" || fail "commit subject: $(git log -1 --format=%s)"
announce_write >/dev/null || fail "a rerun failed"
[ $pushed = 1 ] || fail "a rerun pushed again"

# 3. the post changed since the stage: the stage check names it; the promote re-reads the JSON and replaces the file
printf '{"post":"%s It now has a second sentence."}' "$POST" > "$F"
if out=$( (announce_check) 2>&1); then fail "a stale file passed the stage check"; fi
grep -q "not the launch post" <<<"$out" || fail "no reason: $out"
announce_write >/dev/null || fail "the promote did not re-read the JSON"
{ grep -q "second sentence" ".github/announcements/release-$V.md" && [ $pushed = 2 ]; } || fail "the file was not replaced and pushed ($pushed)"

# 4. a file but no launch post: both stop
printf '{"line":"x"}' > "$F"
if ( announce_check ) >/dev/null 2>&1; then fail "a file without a post passed the stage check"; fi
if ( announce_write ) >/dev/null 2>&1; then fail "a file without a post passed the promote"; fi

# 5. a beta carries no launch post
PRE=beta.1
announce_check >/dev/null && announce_write >/dev/null || fail "a beta was not skipped"
echo "release_announce ok"
