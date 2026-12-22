#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/release.sh step order (ctest release_overlap): the promote runs what needs no release assets beside the Release build
# (step prep, between tag and release) and nothing that points users at a download before the assets are published (lockstep).
# Static: the step list, and what step prep and step sitelive may call.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
R=$ROOT/scripts/release.sh
fail() { echo "FAIL: $*" >&2; exit 1; }
steps=$(sed -n 's/^STEPS=(\(.*\))$/\1/p' "$R" | head -1)
pos() { local i=0 s; for s in $steps; do i=$((i + 1)); [ "$s" = "$1" ] && { echo $i; return; }; done; fail "step $1 is not in STEPS: $steps"; }
[ "$(pos tag)" -lt "$(pos prep)" ] && [ "$(pos prep)" -lt "$(pos release)" ] || fail "prep must run after tag and before release: $steps"
# everything that points users at a download waits for the published assets (step release)
for s in site aur brew scoop winget social; do [ "$(pos release)" -lt "$(pos "$s")" ] || fail "$s must run after release: $steps"; done
[ "$(pos winget)" -lt "$(pos sitelive)" ] && [ "$(pos sitelive)" -lt "$(pos social)" ] || fail "sitelive: after the package steps, before social: $steps"
# step prep: no asset, no publish
prep=$(sed -n '/^step_prep()/,/^}/p' "$R")
[ -n "$prep" ] || fail "no step_prep"
for bad in release_ready asset_sha aur_push latest.json 'gh release' step_site step_brew step_scoop step_winget; do
  if grep -q -- "$bad" <<<"$prep"; then fail "step_prep uses $bad (needs the assets or publishes)"; fi
done
# the pieces prep runs hold no asset use either (they are the same functions the later steps call)
for f in aur_prepare omarchy_prepare replies_draft; do
  body=$(sed -n "/^$f()/,/^}/p" "$R")
  [ -n "$body" ] || fail "no $f"
  if grep -qE 'release_ready|asset_sha|aur_push|gh release' <<<"$body"; then fail "$f uses the release assets or publishes"; fi
done
# the steps that do need the assets still check them first
for f in step_aur step_omarchy step_replies step_site; do
  body=$(sed -n "/^$f()/,/^}/p" "$R")
  grep -q release_ready <<<"$body" || fail "$f no longer calls release_ready"
done
# the feed commit is made by step site (after release), the Website wait by step sitelive
if sed -n '/^step_site()/,/^}/p' "$R" | grep -q 'wait_live'; then fail "step_site waits for the live site: that is step sitelive"; fi
body=$(sed -n '/^step_sitelive()/,/^}/p' "$R")
grep -q 'wait_live https://sculptforge.app/latest.json' <<<"$body" || fail "step_sitelive does not wait for the live feed"
# the beta list is unchanged: nothing public
grep -q '^\[ -z "\$PRE" \] || STEPS=(bump check ci tag release status)$' "$R" || fail "the beta step list changed"
# --hotfix (docs/releasing.md "Hotfix"): the promote merges the hotfix into main right after the tag and before anything that commits to main
# (prep, site, ...); the stage skips only the PC suite and never lets the queue move main.
hot=$(grep -m1 '^        STEPS=(bump check ci tag merge ' "$R" | sed -n 's/^ *STEPS=(\(.*\))$/\1/p')
[ -n "$hot" ] || fail "no hotfix promote step list (bump check ci tag merge ...)"
hpos() { local i=0 s; for s in $hot; do i=$((i + 1)); [ "$s" = "$1" ] && { echo $i; return; }; done; fail "step $1 is not in the hotfix steps: $hot"; }
[ "$(hpos tag)" -lt "$(hpos merge)" ] && [ "$(hpos merge)" -lt "$(hpos prep)" ] || fail "hotfix: merge must run after tag and before prep: $hot"
for s in site aur brew scoop winget omarchy replies sitelive social ideas status; do [ "$(hpos merge)" -lt "$(hpos "$s")" ] || fail "hotfix: $s runs before merge"; done
stage=$(sed -n '/^step_stage()/,/^}/p' "$R")
grep -q 'hotfix_check' <<<"$stage" && grep -q 'SF_T0_FULL=1' <<<"$stage" || fail "step_stage: a hotfix runs the allowlist check and T0 full"
grep -q 'with="" hot=(--hotfix)' <<<"$stage" || fail "step_stage: a hotfix skips the PC suite (with=\"\") and passes --hotfix to the queue"
MQ=$ROOT/scripts/merge-queue.sh
l_ret=$(grep -n 'if \[ -n "\$hotfix" \]; then' "$MQ" | tail -1 | cut -d: -f1)
l_push=$(grep -n 'git push -q origin "\$sha:refs/heads/main"' "$MQ" | tail -1 | cut -d: -f1)
[ -n "$l_ret" ] && [ -n "$l_push" ] && [ "$l_ret" -lt "$l_push" ] || fail "merge-queue.sh staging --hotfix must return before it pushes main"
body=$(sed -n "$l_ret,$((l_ret + 4))p" "$MQ")
grep -q 'return 0' <<<"$body" || fail "merge-queue.sh staging --hotfix: no return before the main push"
echo "release_overlap: ok"
