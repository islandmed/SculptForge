#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/merge-queue.sh staging holds main for its CI window (ctest merge_queue_hold; retro 40, 11-30: site pushes moved main while
# two landings ran their CI, and each refused "main moved"). Stand-in gh whose `run view` plays a site push that respects hold-main
# (as sitepush.sh does), a local bare origin, no network: a free hold is taken and lifted after the landing, so the fake site push
# waits and the landing goes through; a red CI lifts it too; a hold someone else set is left exactly as it was; a run already live on
# staging (or runs that cannot be read) refuses a landing or a hotfix before its push (retro 53).
set -euo pipefail
unset V BATCH_GO SF_BATCH_GO; unset -f before_staging_push # (a release stage that runs this suite: never its real go folder)
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@example.invalid GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@example.invalid
export TMPDIR="$S/tmp"; mkdir -p "$TMPDIR" "$S/bin" "$S/q" "$S/sf"

# Q = state: ci (the run's conclusion), held (what the fake site push saw), dispatched
cat > "$S/bin/gh" <<'SH'
#!/bin/sh
case "$1 $2" in
  "workflow run") touch "$Q/dispatched" ;;
  "run list") [ ! -e "$Q/dispatched" ] || echo 4242 ;;
  "run view")
     # a site push while the CI runs: refused while hold-main exists (sitepush.sh), else it moves main
     if [ -e "$SF_HOLD_MAIN" ]; then echo held >> "$Q/held"
     else echo free >> "$Q/held"; git -C "$SITE" commit -q --allow-empty -m site && git -C "$SITE" push -q origin HEAD:main; fi
     echo "completed $(cat "$Q/ci")" ;;
esac
exit 0
SH
chmod +x "$S/bin/gh"
export Q="$S/q" PATH="$S/bin:$PATH" SF_GH_WAIT=/nonexistent SF_PROMOTE_WAIT_MIN=0 SF_HOLD_MAIN="$S/sf/hold-main" SITE="$S/site"

git init -q --bare -b main "$S/origin.git"
git clone -q "$S/origin.git" "$S/seed" 2>/dev/null
cd "$S/seed"
mkdir -p scripts tools/ci
cp "$ROOT/scripts/merge-queue.sh" scripts/; cp "$ROOT/tools/ci/no_revert.py" tools/ci/
echo seed > seed.txt
git add -A; git commit -qm seed; git push -q origin HEAD:main; git branch one-base
git clone -q "$S/origin.git" "$S/site" 2>/dev/null

stage() { # stage <name> <ci conclusion>: a batch commit on top of main, landed with merge-queue.sh staging; sets rc
    git -C "$S/seed" fetch -q origin main; git -C "$S/seed" checkout -q -B "b$1" origin/main
    echo "$1" > "$S/seed/$1.txt"; git -C "$S/seed" add -A; git -C "$S/seed" commit -qm "batch $1"
    git -C "$S/site" pull -q --rebase origin main
    echo "$2" > "$Q/ci"; rm -f "$Q/dispatched" "$Q/held"
    rc=0; (cd "$S/seed" && bash scripts/merge-queue.sh staging) > "$S/out" 2>&1 || rc=$?
}
on_main() { git -C "$S/origin.git" cat-file -e "main:$1" 2>/dev/null; }

# 1. hold-main free: taken for the CI window, the fake site push is refused, the batch lands, the hold is lifted
stage one success
[ $rc = 0 ] && on_main one.txt || { cat "$S/out" >&2; fail "the batch did not land (a site push moved main under it?)"; }
held_always() { [ -s "$Q/held" ] && ! grep -qv '^held$' "$Q/held"; } # (every `run view` call sees the hold: the status polls and the T0 note's jobs read)
held_always || fail "the site push during the CI window found main free: $(cat "$Q/held")"
[ ! -e "$SF_HOLD_MAIN" ] || fail "hold-main is left after the landing: $(cat "$SF_HOLD_MAIN")"

# 2. red CI: nothing lands and the hold is lifted all the same
stage two failure
[ $rc != 0 ] || fail "a red CI landed"
on_main two.txt && fail "a red batch is on main"
held_always || fail "main was not held during the red run"
[ ! -e "$SF_HOLD_MAIN" ] || fail "hold-main is left after a red landing: $(cat "$SF_HOLD_MAIN")"

# 3. a hold someone else set (release.sh --stage, by hand): kept byte for byte, before and after a landing that goes through
printf 'who: release.sh --stage 9.9.9 (pid 1, t@host)\nwhy: test\n' > "$SF_HOLD_MAIN"
cp "$SF_HOLD_MAIN" "$S/before"
stage three success
[ $rc = 0 ] && on_main three.txt || { cat "$S/out" >&2; fail "the batch did not land under someone else's hold"; }
cmp -s "$SF_HOLD_MAIN" "$S/before" || fail "someone else's hold-main was changed or lifted"
grep -q 'hold-main: already set' "$S/out" || fail "the landing did not say the hold was someone else's"
rm -f "$SF_HOLD_MAIN"

# 4. a run already live on staging (retro 53: a Packages rerun cancelled a landing's CI): refused before the push, main and hold untouched
git -C "$S/seed" fetch -q origin main; git -C "$S/seed" checkout -q -B bfour origin/main
echo four > "$S/seed/four.txt"; git -C "$S/seed" add -A; git -C "$S/seed" commit -qm "batch four"
echo success > "$Q/ci"; touch "$Q/dispatched"; rm -f "$Q/held"
rc=0; (cd "$S/seed" && bash scripts/merge-queue.sh staging) > "$S/out" 2>&1 || rc=$?
[ $rc != 0 ] || fail "landed while staging had a live run"
on_main four.txt && fail "batch four is on main"
grep -q 'staging has live runs' "$S/out" || fail "wrong refusal: $(cat "$S/out")"
[ ! -e "$SF_HOLD_MAIN" ] || fail "hold-main taken by a refused landing"
# 5. a hotfix pushes staging too: the same refusal, and staging is not moved
before=$(git -C "$S/origin.git" rev-parse staging)
git -C "$S/seed" checkout -q -B bfive one-base
echo five > "$S/seed/five.txt"; git -C "$S/seed" add -A; git -C "$S/seed" commit -qm "hotfix five"
rc=0; (cd "$S/seed" && bash scripts/merge-queue.sh staging --hotfix) > "$S/out" 2>&1 || rc=$?
[ $rc != 0 ] && grep -q 'staging has live runs' "$S/out" || fail "a hotfix pushed over a live run: $(cat "$S/out")"
[ "$(git -C "$S/origin.git" rev-parse staging)" = "$before" ] || fail "a refused hotfix moved staging"

# 6. the runs cannot be read: refused out loud, nothing pushed
printf '#!/bin/sh\nexit 1\n' > "$S/bin/gh"
git -C "$S/seed" checkout -q -B bsix origin/main
echo six > "$S/seed/six.txt"; git -C "$S/seed" add -A; git -C "$S/seed" commit -qm "batch six"
rc=0; (cd "$S/seed" && bash scripts/merge-queue.sh staging) > "$S/out" 2>&1 || rc=$?
[ $rc != 0 ] && grep -q 'could not be read' "$S/out" || fail "wrong refusal with gh down: $(cat "$S/out")"
[ "$(git -C "$S/origin.git" rev-parse staging)" = "$before" ] || fail "pushed staging without knowing its runs"
[ ! -e "$SF_HOLD_MAIN" ] || fail "hold-main taken by a refused landing"
echo "merge-queue staging hold: ok"
