#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/winsign-watch.sh (ctest release_winsign_watch): wakes input once per SignPath request that waits for approval, and once
# when the windows-sign run ends: success (after step winsign brought Scoop and winget up to date) or denied/failed (the unsigned
# files stay). Stand-ins for gh, herdr and release.sh.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
mkdir -p "$S/bin" "$S/st"
cat > "$S/bin/gh" <<'SH'
#!/bin/bash
case "$1 $2" in
  "variable get") case $3 in SIGNPATH_ORGANIZATION_ID) echo org123 ;; SIGNPATH_TIMEOUT) echo 9000 ;; esac ;;
  "run view") n=$(( $(cat "$ST/n" 2>/dev/null || echo 0) + 1 )); echo $n > "$ST/n"
              sed -n "${n}p" "$ST/script" ;;
esac
SH
cat > "$S/bin/herdr" <<'SH'
#!/bin/bash
echo "$*" >> "$ST/woke"
SH
cat > "$S/release.sh" <<'SH'
#!/bin/bash
echo "$*" >> "$ST/release.log"; echo "   ok: Scoop and winget up to date"
SH
chmod +x "$S/bin/gh" "$S/bin/herdr" "$S/release.sh"
export PATH="$S/bin:$PATH" ST="$S/st" SF_WINSIGN_POLL=0 SF_WINSIGN_RELEASE_SH="$S/release.sh"
T=$'\t'
run() { : > "$S/st/woke"; rm -f "$S/st/n" "$S/st/release.log"; printf '%b' "$1" > "$S/st/script"; bash "$ROOT/scripts/winsign-watch.sh" 1.2.3 42 > "$S/out" 2>&1 || fail "watcher failed: $(cat "$S/out")"; }

# approved both requests, then the swap: two approval wakes (each once, however many polls), one success wake, release.sh resyncs
run "in_progress${T}-${T}-\nin_progress${T}-${T}SignPath signs the binaries\nin_progress${T}-${T}SignPath signs the binaries\nin_progress${T}-${T}SignPath signs the installer\nin_progress${T}-${T}-\ncompleted${T}success${T}-\n"
[ "$(grep -c 'approval needed' "$S/st/woke")" = 2 ] || fail "approval wakes: $(cat "$S/st/woke")"
grep -q 'the binaries' "$S/st/woke" && grep -q 'the installer' "$S/st/woke" || fail "wakes name the request: $(cat "$S/st/woke")"
grep -q 'app.signpath.io/Web/org123/SigningRequests' "$S/st/woke" || fail "no approval link"
[ "$(grep -c 'code-signed and on the release' "$S/st/woke")" = 1 ] || fail "success wake: $(cat "$S/st/woke")"
[ "$(cat "$S/st/release.log")" = "1.2.3 --only winsign --yes" ] || fail "no resync: $(cat "$S/st/release.log")"

# denied: one wake, the unsigned files stay, no resync
run "in_progress${T}-${T}SignPath signs the binaries\ncompleted${T}failure${T}-\n"
grep -q 'ended failure' "$S/st/woke" && grep -q 'unsigned Windows files stay' "$S/st/woke" || fail "failure wake: $(cat "$S/st/woke")"
[ ! -s "$S/st/release.log" ] || fail "a failed run was resynced"
[ "$(wc -l < "$S/st/woke" | tr -d ' ')" = 2 ] || fail "wakes: $(cat "$S/st/woke")"

# a bad call
bash "$ROOT/scripts/winsign-watch.sh" 1.2 x >/dev/null 2>&1 && fail "bad arguments accepted"
echo "release_winsign_watch: ok"

# step winsign of release.sh: SIGNING off = nothing; a run in progress starts the watcher once; a succeeded run brings Scoop and
# winget up to date; a failed run is a warning (never a stop)
mkdir -p "$S/repo/scripts"; cp "$ROOT/scripts/winsign-watch.sh" "$S/repo/scripts/"
cat > "$S/bin/gh" <<'SH'
#!/bin/bash
case "$1 $2" in
  "variable get") [ "$3" = SIGNING ] && cat "$ST/signing" 2>/dev/null ;;
  "run list") cat "$ST/winrun" 2>/dev/null ;;
  "workflow run") echo "dispatched $*" >> "$ST/dispatch" ;;
  "run view") echo "completed${T:-}" ;;
esac
SH
cat > "$S/bin/sleep" <<'SH'
#!/bin/bash
exit 0
SH
chmod +x "$S/bin/sleep"
V=1.2.3 T=v1.2.3 REPO=o/r MODE=promote
ok() { echo "ok: $*"; }
release_ready() { :; }
step_scoop() { echo scoop >> "$ST/steps"; }
step_winget() { echo winget >> "$ST/steps"; }
resume() { echo "scripts/release.sh $V --from $1 --yes"; }
staged_run() { echo 555; }
eval "$(sed -n '/^winsign_run() {/,/^step_stage() {/p' "$ROOT/scripts/release.sh" | sed '$d')"
eval "$(sed -n '/^packages_run_id() {/,/^}/p' "$ROOT/scripts/release.sh")"
export SF_WINSIGN_STATE=$S/state SF_WINSIGN_NO_WAKE=1
cd "$S/repo"; rm -f "$ST"/{steps,dispatch}
out=$(step_winsign 2>&1) || fail "off: $out"; grep -q "signing is off" <<<"$out" || fail "off: $out"
echo signpath > "$ST/signing"
printf '9 in_progress \n' > "$ST/winrun"
out=$(step_winsign 2>&1) || fail "in progress: $out"; grep -q "watcher started" <<<"$out" || fail "no watcher: $out"
sleep() { :; }; out=$(step_winsign 2>&1); grep -q "already running" <<<"$out" || grep -q "watcher started" <<<"$out" || fail "second start: $out"
printf '9 completed success\n' > "$ST/winrun"
step_winsign >/dev/null 2>&1 || fail "success"; [ "$(paste -sd, "$ST/steps")" = "scoop,winget" ] || fail "resync steps: $(cat "$ST/steps" 2>/dev/null)"
printf '9 completed failure\n' > "$ST/winrun"; rm -f "$ST/steps"
out=$(step_winsign 2>&1) || fail "failed run stopped the step: $out"; grep -q "stay unsigned" <<<"$out" && [ ! -e "$ST/steps" ] || fail "failed run: $out"
: > "$ST/winrun"
out=$(step_winsign 2>&1) || fail "none: $out"; grep -q "dispatch" "$ST/dispatch" 2>/dev/null || true
echo "release_winsign_watch (step winsign): ok"
