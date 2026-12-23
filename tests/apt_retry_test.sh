#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# packaging/linux/apt-retry.sh (ctest apt_retry): a stand-in apt-get that fails while the sources still name the Azure mirror (the
# 11-11 DNS failure), in a sandbox /etc/apt. update and install must succeed through archive.ubuntu.com; a mirror that is down
# everywhere must fail after the last mirror; a missing package must fail at once, without trying the other mirrors.
# 12-08: the same for the runner images' deb822 `URIs: mirror+file:/etc/apt/apt-mirrors.txt`, and a failed attempt's apt output must reach stderr
# (and $GITHUB_STEP_SUMMARY) while a success stays quiet there.
# 12-08: the 240 s timeout killed apt-get mid-dpkg and every retry then died on "dpkg was interrupted": only the download phase of an install
# is time-limited, the install phase is not, and an interrupted dpkg is repaired (dpkg --configure -a, apt-get -f install -y) before a retry.
# 12-09: a 404 for the package files (mirror mid-sync) waits and retries on the same mirror: apt-get update + the attempt again, 3 waits at most,
# then the real apt error is the exit status; the repair's `apt-get -f install -y` runs under the install timeout.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
mkdir -p "$S/apt/sources.list.d" "$S/bin"
# stand-ins: timeout logs its arguments (seconds first) and runs the command; dpkg logs and marks the state repaired
cat > "$S/bin/timeout" <<'STUB'
#!/bin/sh
echo "$*" >> "$TIMEOUT_LOG"
shift
exec "$@"
STUB
cat > "$S/dpkg" <<'STUB'
#!/bin/sh
echo "dpkg $*" >> "$STUB_LOG"
touch "$STUB_REPAIRED"
STUB
chmod +x "$S/bin/timeout" "$S/dpkg"
cat > "$S/apt-get" <<'STUB'
#!/bin/sh
echo "$*" >> "$STUB_LOG"
case "$STUB_MODE" in
  slowdl) case "$*" in *--download-only*) [ -e "$STUB_COUNT" ] || { : > "$STUB_COUNT"; exit 124; } ;; esac ;;
  interrupted) case "$*" in "install -y"*) [ -e "$STUB_REPAIRED" ] || { echo "E: dpkg was interrupted, you must manually run 'sudo dpkg --configure -a' to correct the problem." >&2; exit 100; } ;; esac ;;
  msdown) grep -rqs packages.microsoft.com "$APT_RETRY_ETC"/sources.list.d/*.list "$APT_RETRY_ETC"/sources.list.d/*.sources && { echo "E: Failed to fetch https://packages.microsoft.com/ubuntu/24.04/prod/dists/noble/InRelease  403  Forbidden" >&2; exit 100; } ;;
  azure) grep -rq azure.archive.ubuntu.com "$APT_RETRY_ETC" && { echo "E: Failed to fetch http://azure.archive.ubuntu.com: Temporary failure resolving" >&2; exit 100; } ;;
  mirrorfile) grep -rq 'mirror+file:' "$APT_RETRY_ETC" && { echo "E: Failed to fetch mirror+file:/etc/apt/apt-mirrors.txt: Temporary failure resolving 'azure.archive.ubuntu.com'" >&2; exit 100; } ;;
  404twice) case "$*" in install*) [ "$(grep -c . "$STUB_404" 2>/dev/null || echo 0)" -ge 2 ] || { echo x >> "$STUB_404"; echo "E: Failed to fetch http://ports.ubuntu.com/ubuntu-ports/pool/main/d/dbus/dbus_1.12.20-2ubuntu4.3_arm64.deb  404  Not Found [IP: 1.2.3.4 80]" >&2; exit 100; } ;; esac ;;
  404always) case "$*" in install*) echo "E: Failed to fetch http://ports.ubuntu.com/ubuntu-ports/pool/main/d/dbus/dbus_1.12.20-2ubuntu4.3_arm64.deb  404  Not Found [IP: 1.2.3.4 80]" >&2; exit 100 ;; esac ;;
  down) echo "E: Failed to fetch: Temporary failure resolving" >&2; exit 100 ;;
  missing) echo "E: Unable to locate package nosuchpkg" >&2; exit 100 ;;
esac
exit 0
STUB
chmod +x "$S/apt-get"
export APT_RETRY_ETC=$S/apt APT_RETRY_APT_GET=$S/apt-get APT_RETRY_PAUSE=0 STUB_LOG=$S/log
export APT_RETRY_DPKG=$S/dpkg APT_RETRY_DPKG_DIR=$S/dpkg-state STUB_REPAIRED=$S/repaired STUB_COUNT=$S/count STUB_404=$S/count404 APT_RETRY_404_WAIT=0 TIMEOUT_LOG=$S/timeouts
export PATH=$S/bin:$PATH
unset APT_RETRY_TIMEOUT APT_RETRY_INSTALL_TIMEOUT
mkdir -p "$S/dpkg-state/updates"
reset_sources() {
  printf 'deb http://azure.archive.ubuntu.com/ubuntu/ jammy main\ndeb http://security.ubuntu.com/ubuntu/ jammy-security main\n' > "$S/apt/sources.list"
  printf 'Types: deb\nURIs: http://azure.archive.ubuntu.com/ubuntu/\nSuites: noble\n' > "$S/apt/sources.list.d/ubuntu.sources"
  : > "$S/log"; : > "$S/timeouts"; rm -f "$S/repaired" "$S/count" "$S/count404" "$S/dpkg-state/updates"/*
}
run() { STUB_MODE=$1 sh "$ROOT/packaging/linux/apt-retry.sh" "${@:2}" >"$S/out" 2>"$S/err"; rc=$?; cat "$S/err" >> "$S/out"; return $rc; }

reset_sources
run azure install -y foo || { cat "$S/out"; fail "install did not survive the Azure mirror"; }
grep -q 'archive.ubuntu.com/ubuntu/ jammy main' "$S/apt/sources.list" || fail "sources.list was not switched to archive.ubuntu.com"
grep -q 'security.ubuntu.com' "$S/apt/sources.list" || fail "the security source was rewritten"
grep -rq azure "$S/apt/sources.list" "$S/apt/sources.list.d/ubuntu.sources" && fail "an Azure source is left"
grep -qx 'update' "$S/log" || fail "install did not refresh the package lists after switching"
grep -q 'apt-retry: apt-get install failed' "$S/out" || fail "the switch was not logged"
grep -q 'Acquire::Retries' "$S/apt/apt.conf.d/80-sf-retries" || fail "no retry settings left for later apt-get calls"

reset_sources
run azure update || fail "update did not survive the Azure mirror"

reset_sources
run down update && fail "a mirror that is down everywhere reported success"
grep -q 'mirror+http://mirrors.ubuntu.com/mirrors.txt' "$S/apt/sources.list" || fail "the last fallback mirror was never tried"

reset_sources
run missing install -y nosuchpkg && fail "a missing package reported success"
[ "$(grep -c . "$S/log")" = 1 ] || { cat "$S/log"; fail "a missing package went through the other mirrors"; }
# deb822 + mirror+file (the current runner image): the fallback must really switch, and say so
reset_sources
printf 'Types: deb\nURIs: mirror+file:/etc/apt/apt-mirrors.txt\nSuites: noble noble-updates\nComponents: main\n\nTypes: deb\nURIs: http://security.ubuntu.com/ubuntu/\nSuites: noble-security\n' > "$S/apt/sources.list.d/ubuntu.sources"
rm -f "$S/apt/sources.list"
: > "$S/summary"
GITHUB_STEP_SUMMARY=$S/summary run mirrorfile install -y foo || { cat "$S/out"; fail "install did not survive the mirror+file source"; }
grep -q 'mirror+file' "$S/apt/sources.list.d/ubuntu.sources" && fail "the mirror+file source was not switched"
grep -q '^URIs: http://archive.ubuntu.com/ubuntu/' "$S/apt/sources.list.d/ubuntu.sources" || fail "the mirror+file source did not go to archive.ubuntu.com"
grep -q 'security.ubuntu.com' "$S/apt/sources.list.d/ubuntu.sources" || fail "the security source was rewritten (deb822)"
grep -q 'retrying through http://archive.ubuntu.com/ubuntu/' "$S/err" || { cat "$S/err"; fail "the switch was not logged on stderr"; }
grep -q 'apt-mirrors.txt' "$S/err" || fail "the failed attempt's apt output did not reach stderr"
grep -q 'apt-mirrors.txt' "$S/summary" || fail "the failed attempt's apt output did not reach the step summary"
grep -q '^```' "$S/summary" || fail "the step summary has no code block"

# a first-try success is quiet on stderr and in the summary
reset_sources
: > "$S/summary"
GITHUB_STEP_SUMMARY=$S/summary run ok install -y foo || fail "a plain install failed"
[ ! -s "$S/err" ] || { cat "$S/err"; fail "a success wrote to stderr"; }
[ ! -s "$S/summary" ] || fail "a success wrote to the step summary"

# a failure keeps only the tail (40 lines) of a long apt log
reset_sources
cat > "$S/apt-long" <<'STUB'
#!/bin/sh
[ "$1" = -f ] && exit 0   # the repair between mirrors is not part of the tail under test
i=0; while [ $i -lt 100 ]; do echo "line $i"; i=$((i+1)); done
exit 100
STUB
chmod +x "$S/apt-long"
APT_RETRY_APT_GET=$S/apt-long run ok update && fail "a failing apt-get reported success"
grep -q '^line 99$' "$S/err" || fail "the end of the apt output is not on stderr"
grep -q '^line 50$' "$S/err" && fail "more than the last 40 lines reached stderr"
# a download that times out: repair, then the retry goes through the next mirror, then the install itself
reset_sources
run slowdl install -y foo || { cat "$S/out"; fail "install did not survive a timed-out download"; }
grep -q 'timed out after 240 s' "$S/err" || fail "the timed-out download was not reported"
grep -qx 'dpkg --configure -a' "$S/log" || grep -q '^dpkg --configure -a' "$S/log" || fail "no dpkg --configure -a before the retry"
grep -qx -e '-f install -y' "$S/log" || fail "no apt-get -f install -y before the retry"
[ "$(grep -c -e '--download-only' "$S/log")" = 2 ] || { cat "$S/log"; fail "the download was not retried exactly once"; }
[ "$(tail -n 1 "$S/log")" = 'install -y foo' ] || { cat "$S/log"; fail "the real install did not run last"; }
# the install phase is not under the short timeout (a kill mid-dpkg is what broke the staging CI)
grep -q '^240 .* install --download-only' "$S/timeouts" || { cat "$S/timeouts"; fail "the download phase is not under the 240 s timeout"; }
grep -q '^240 .* install -y' "$S/timeouts" && fail "the install phase runs under the 240 s timeout"
grep -q '^1800 .* install -y foo' "$S/timeouts" || { cat "$S/timeouts"; fail "the install phase has no generous timeout"; }
grep -q '^240 .* update' "$S/timeouts" || fail "update is not under the 240 s timeout"
# the install timeout can be turned off
reset_sources
APT_RETRY_INSTALL_TIMEOUT=0 run ok install -y foo || fail "install without a timeout failed"
grep -q ' install -y foo' "$S/timeouts" && fail "APT_RETRY_INSTALL_TIMEOUT=0 still ran the install under timeout"

# "dpkg was interrupted" leads to the repair and a retry (same mirror), never to "fail at once"
reset_sources
run interrupted install -y foo || { cat "$S/out"; fail "install did not survive 'dpkg was interrupted'"; }
grep -q '^dpkg --configure -a' "$S/log" || fail "no repair after 'dpkg was interrupted'"
grep -qx -e '-f install -y' "$S/log" || fail "no apt-get -f install -y after 'dpkg was interrupted'"
[ "$(grep -c '^install -y foo' "$S/log")" = 2 ] || { cat "$S/log"; fail "the install was not retried after the repair"; }
grep -rq azure "$S/apt/sources.list" || fail "an interrupted dpkg switched the mirror"

# leftovers in /var/lib/dpkg/updates are repaired before the first attempt
reset_sources
: > "$S/dpkg-state/updates/0001"
run ok install -y foo || fail "install with pending dpkg updates failed"
[ "$(head -n 1 "$S/log")" = 'dpkg --configure -a' ] || { cat "$S/log"; fail "pending dpkg updates were not repaired first"; }
reset_sources
run ok install -y foo || fail "a plain install failed"
grep -q 'dpkg' "$S/log" && fail "a clean dpkg state was 'repaired'"

# 404 twice, then fine: two waits on the same mirror (update before each go), success, no mirror switch
reset_sources
run 404twice install -y foo || { cat "$S/out"; fail "install did not survive two 404s"; }
[ "$(grep -c 'apt-retry: 404 from the mirror' "$S/err")" = 2 ] || { cat "$S/err"; fail "expected exactly 2 logged 404 waits"; }
grep -q '(2/3)' "$S/err" || fail "the second wait is not numbered"
[ "$(grep -cx update "$S/log")" = 2 ] || { cat "$S/log"; fail "no apt-get update before each 404 retry"; }
grep -rq azure "$S/apt/sources.list" || fail "a 404 switched the mirror"
# 404 always: 3 waits in all, then the real apt error and a failing exit
reset_sources
run 404always install -y foo && fail "a mirror that 404s forever reported success"
[ "$(grep -c 'apt-retry: 404 from the mirror' "$S/err")" = 3 ] || { cat "$S/err"; fail "expected exactly 3 logged 404 waits"; }
grep -q '404  Not Found' "$S/err" || fail "the real apt error is not on stderr"
grep -q 'failed on every mirror' "$S/err" || fail "the final failure is not reported"
# the repair's apt-get -f install -y is under the install timeout
reset_sources
run interrupted install -y foo || fail "interrupted install failed"
grep -q '^1800 .* -f install -y' "$S/timeouts" || { cat "$S/timeouts"; fail "the repair's apt-get -f install -y has no timeout"; }
reset_sources
APT_RETRY_INSTALL_TIMEOUT=0 run interrupted install -y foo || fail "interrupted install without a timeout failed"
grep -q ' -f install -y' "$S/timeouts" && fail "APT_RETRY_INSTALL_TIMEOUT=0 still ran the repair under timeout"
# 12-20: packages.microsoft.com answers 403: on a runner its source is left out and the update works; elsewhere no source file is touched
reset_sources
ms=$S/apt/sources.list.d/microsoft-prod.list
echo 'deb [arch=amd64] https://packages.microsoft.com/ubuntu/24.04/prod noble main' > "$ms"
GITHUB_ACTIONS=false run msdown update && fail "the 403 stand-in did not fail"
[ -f "$ms" ] || fail "a source file was taken out outside a runner"
reset_sources
GITHUB_ACTIONS=true GITHUB_STEP_SUMMARY='' run msdown update || { cat "$S/out"; fail "update did not survive packages.microsoft.com's 403"; }
[ ! -f "$ms" ] && [ -f "$ms.sf-off" ] || fail "the Microsoft source is still listed"
[ -f "$S/apt/sources.list.d/ubuntu.sources" ] || fail "the Ubuntu source went too"
echo "apt_retry OK"
