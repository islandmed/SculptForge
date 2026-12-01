#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/winsign-watch.sh X.Y.Z RUN: watches the windows-sign.yml run RUN of release vX.Y.Z (scripts/release.sh step winsign starts
# it in the background, detached). GitHub Actions can't wake a person, so this is the wake path (docs/releasing.md "Windows code
# signing"): one line to **input** (herdr) when
#   - a SignPath request waits for the maintainer's approval (the binaries, then the installer: approve both as hello@),
#   - the run succeeded (the signed files are on the release; Scoop and winget are brought up to date first),
#   - the run was denied, timed out or failed (the unsigned files stay: a complete release, nothing half-swapped).
# One read of the run every 2 minutes while it is in progress (SF_WINSIGN_POLL seconds); gives up after 7 hours.
# Env: REPO (default islandmed/SculptForge), SF_WINSIGN_RELEASE_SH (default scripts/release.sh), SF_WINSIGN_NO_WAKE=1 (print only).
set -uo pipefail
V=${1:-}; RUN=${2:-}
[[ "$V" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] && [[ "$RUN" =~ ^[0-9]+$ ]] || { echo "usage: scripts/winsign-watch.sh X.Y.Z RUN" >&2; exit 2; }
REPO=${REPO:-islandmed/SculptForge}
here=$(cd "$(dirname "$0")" && pwd)
RELEASE_SH=${SF_WINSIGN_RELEASE_SH:-$here/release.sh}
POLL=${SF_WINSIGN_POLL:-120}
URL=https://github.com/$REPO/actions/runs/$RUN

wake() { # one line to input; never fails the watcher
  echo "$(date +%H:%M) wake input: $1"
  [ -n "${SF_WINSIGN_NO_WAKE:-}" ] || herdr agent prompt input "$1" >/dev/null 2>&1 || true
}
org=$(gh variable get SIGNPATH_ORGANIZATION_ID -R "$REPO" 2>/dev/null || true)
secs=$(gh variable get SIGNPATH_TIMEOUT -R "$REPO" 2>/dev/null || true); secs=${secs:-9000}
mins=$(( secs / 60 ))
seen=
deadline=$(( $(date +%s) + 7 * 3600 ))
while [ "$(date +%s)" -lt "$deadline" ]; do
  # "status conclusion step" on one line: the SignPath step now waiting, if any
  line=$(gh run view "$RUN" -R "$REPO" --json status,conclusion,jobs -q '[.status, (.conclusion // "-"),
      ([.jobs[]? | .steps[]? | select(.status == "in_progress" and (.name | startswith("SignPath signs"))) | .name] | first // "-")] | @tsv' 2>/dev/null) || line=
  IFS=$'\t' read -r status conclusion step <<<"$line" || true
  if [ -z "${status:-}" ]; then sleep "$POLL"; continue; fi
  if [ "$status" = completed ]; then
    if [ "$conclusion" = success ]; then
      resync=$("$RELEASE_SH" "$V" --only winsign --yes 2>&1 | grep -E 'warning|NOT|STOPPED' | head -2 | tr '\n' ' ')
      wake "SculptForge $V: the Windows files are code-signed and on the release (SHA256SUMS.txt and its signature remade; run $URL). Scoop and winget follow it.${resync:+ Check: $resync}"
    else
      wake "SculptForge $V: Windows signing ended $conclusion (denied, timed out or failed; $URL). The unsigned Windows files stay on the release, which is complete. Rerun: gh run rerun $RUN -R $REPO --failed; else the notes say the Windows build is not signed."
    fi
    exit 0
  fi
  if [ -n "${step:-}" ] && [ "$step" != "-" ] && ! grep -qxF "$step" <<<"$seen"; then
    seen+="$step"$'\n'
    what=${step#SignPath signs the }
    wake "SignPath approval needed for SculptForge $V (the $what): approve the request waiting in https://app.signpath.io/Web/${org:-<org>}/SigningRequests as hello@ within $((mins / 60)) h $((mins % 60)) min, else Windows stays unsigned (run $URL). Approve BOTH requests (binaries, then the installer a few minutes later)."
  fi
  sleep "$POLL"
done
wake "SculptForge $V: the windows-sign run $URL is still going after 7 hours; the Windows files stay unsigned until it ends (the watcher has stopped: scripts/release.sh $V --only winsign starts it again)"
