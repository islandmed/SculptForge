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
  sed -n "/^$f()/,/^}/p" "$R" | grep -q release_ready || fail "$f no longer calls release_ready"
done
# the feed commit is made by step site (after release), the Website wait by step sitelive
if sed -n '/^step_site()/,/^}/p' "$R" | grep -q 'wait_live'; then fail "step_site waits for the live site: that is step sitelive"; fi
sed -n '/^step_sitelive()/,/^}/p' "$R" | grep -q 'wait_live https://sculptforge.app/latest.json' || fail "step_sitelive does not wait for the live feed"
# the beta list is unchanged: nothing public
grep -q '^\[ -z "\$PRE" \] || STEPS=(bump check ci tag release status)$' "$R" || fail "the beta step list changed"
echo "release_overlap: ok"
