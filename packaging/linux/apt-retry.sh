#!/bin/sh
# apt-get that survives a flaky mirror: apt-retry.sh update | install -y PKG... (any apt-get arguments; run as root, or it sudo's).
# 0.12.6: azure.archive.ubuntu.com failed DNS on the runners and every job that installs packages went red.
#   1. apt itself retries (Acquire::Retries) with short timeouts, IPv4 only; the same settings stay in apt.conf.d for later apt-get calls.
#   2. A failed run switches the Ubuntu sources to archive.ubuntu.com, then to mirror+http://mirrors.ubuntu.com/mirrors.txt, and runs again
#      (an install refreshes the package lists first). Each switch is logged.
#      12-08: current runner images use deb822 ubuntu.sources with `URIs: mirror+file:/etc/apt/apt-mirrors.txt`; that form is rewritten too
#      (before, the switch changed nothing and the 900 s timeout burned three times).
#   3. A package that doesn't exist fails at once; nothing else is hidden: after the last mirror the real apt error is the exit status.
#   4. A failed attempt's last 40 lines of apt output go to stderr (and to $GITHUB_STEP_SUMMARY when set); a success stays quiet there.
#      Each network attempt is cut off after APT_RETRY_TIMEOUT seconds (default 240).
# 12-08 (dpkg): the 240 s cut killed apt-get in the middle of dpkg on a big install, and every later attempt died with "dpkg was interrupted".
#   5. Only the network part is time-limited: `install` first runs `apt-get install --download-only` under the 240 s timeout (that is where a
#      dead mirror hangs), then the real install under APT_RETRY_INSTALL_TIMEOUT (default 1800, 0 = none; SIGTERM only, never SIGKILL).
#   6. Before every retry (and at the start when /var/lib/dpkg/updates is not empty) the dpkg state is repaired: dpkg --configure -a, then
#      apt-get -f install -y, both logged to stderr. "dpkg was interrupted" means repair and retry on the same mirror, never "fail at once".
# 12-09 (404): ports.ubuntu.com listed dbus 1.12.20-2ubuntu4.3 but answered 404 for the files on every retry (mirror mid-sync after a security
#   update); switching mirrors can't help on ports.
#   7. A failed attempt whose log has `Failed to fetch ... 404` waits and retries on the same mirror: sleep APT_RETRY_404_WAIT seconds (default
#      300), apt-get update, the attempt again; at most 3 waits per run (each logged to stderr), then the normal mirror flow carries on.
#   8. The `apt-get -f install -y` of the repair runs under the install timeout too (SIGTERM only, still never fatal).
# 12-20 (Microsoft 403): the runner images list packages.microsoft.com, which answered 403 for a while; apt-get update then fails as a whole on every
#   Ubuntu mirror. Nothing we install comes from there.
#   9. On a GitHub runner every source file that names packages.microsoft.com is taken out first (renamed to *.sf-off, logged).
set -u
[ "$(id -u)" -eq 0 ] || [ -n "${APT_RETRY_ETC:-}" ] || exec sudo "$0" "$@"   # (APT_RETRY_ETC / APT_RETRY_APT_GET: tests/apt_retry_test.sh)
etc=${APT_RETRY_ETC:-/etc/apt}
[ $# -gt 0 ] || { echo "usage: apt-retry.sh update|install -y PKG..." >&2; exit 2; }
conf=$etc/apt.conf.d/80-sf-retries
mkdir -p "$etc/apt.conf.d"
[ -f "$conf" ] || printf 'Acquire::Retries "5";\nAcquire::http::Timeout "30";\nAcquire::https::Timeout "30";\nAcquire::ForceIPv4 "true";\nDpkg::Lock::Timeout "120";\n' > "$conf"
export DEBIAN_FRONTEND=noninteractive
log=$(mktemp)
trap 'rm -f "$log"' EXIT
aptget=${APT_RETRY_APT_GET:-apt-get}
dpkgdir=${APT_RETRY_DPKG_DIR:-/var/lib/dpkg}
# run SECONDS ARGS...: apt-get ARGS, cut off (SIGTERM) after SECONDS; 0 = no time limit
run() {
  secs=$1; shift
  if [ "$secs" -gt 0 ] && command -v timeout >/dev/null 2>&1; then timeout "$secs" "$aptget" "$@" >"$log" 2>&1; else "$aptget" "$@" >"$log" 2>&1; fi
  rc=$?; cat "$log"
  if [ $rc -ne 0 ]; then
    [ $rc -ne 124 ] || echo "apt-retry: apt-get $* timed out after $secs s" >> "$log"
    echo "apt-retry: output of the failed apt-get $* (last 40 lines):" >&2; tail -n 40 "$log" >&2
    if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then { echo "apt-get $* failed:"; echo '```'; tail -n 40 "$log"; echo '```'; } >> "$GITHUB_STEP_SUMMARY" 2>/dev/null || :; fi
  fi
  return $rc
}
# repair: finish what an interrupted dpkg left half done (never time-limited, never fatal itself)
repair() {
  echo "apt-retry: repairing the dpkg state (dpkg --configure -a; apt-get -f install -y)" >&2
  "${APT_RETRY_DPKG:-dpkg}" --configure -a >&2 || :
  secs=${APT_RETRY_INSTALL_TIMEOUT:-1800}
  if [ "$secs" -gt 0 ] && command -v timeout >/dev/null 2>&1; then timeout "$secs" "$aptget" -f install -y >&2 || :; else "$aptget" -f install -y >&2 || :; fi
}
# attempt ARGS...: one go at the requested command. Only the network part is on the short clock; a step that changes system state (dpkg) is not.
attempt() {
  case $1 in
    update) run "${APT_RETRY_TIMEOUT:-240}" "$@" ;;
    install) shift
      run "${APT_RETRY_TIMEOUT:-240}" install --download-only "$@" && run "${APT_RETRY_INSTALL_TIMEOUT:-1800}" install "$@" ;;
    *) run "${APT_RETRY_INSTALL_TIMEOUT:-1800}" "$@" ;;
  esac
}
# try_mirror ARGS...: attempt; "dpkg was interrupted" gets a repair and one more go on the same mirror; a 404 (mirror mid-sync) waits, updates
# and goes again on the same mirror, up to 3 waits per run (waits_404)
waits_404=0
try_mirror() {
  attempt "$@" && return 0
  if grep -q 'dpkg was interrupted' "$log"; then repair; attempt "$@" && return 0; fi
  while [ "$waits_404" -lt 3 ] && grep -Eq 'Failed to fetch.*404' "$log"; do
    waits_404=$((waits_404 + 1))
    echo "apt-retry: 404 from the mirror (mid-sync?); waiting ${APT_RETRY_404_WAIT:-300} s, then apt-get update and retry ($waits_404/3)" >&2
    sleep "${APT_RETRY_404_WAIT:-300}"
    if [ "$1" != update ]; then run "${APT_RETRY_TIMEOUT:-240}" update || :; fi
    attempt "$@" && return 0
  done
  return 1
}
# switch_mirror BASE: point every archive.ubuntu.com / mirrors.ubuntu.com / mirror+file: (apt-mirrors.txt) source at BASE; false when nothing changed.
switch_mirror() {
  changed=1
  for f in "$etc/sources.list" "$etc"/sources.list.d/*.list "$etc"/sources.list.d/*.sources; do
    [ -f "$f" ] || continue
    before=$(cksum < "$f")
    sed -i -E -e "s#(mirror\+)?https?://[A-Za-z0-9.-]*(archive|mirrors)\.ubuntu\.com/[^ ]*#$1#g" -e "s#mirror\+file:[^ ]*#$1#g" "$f"
    [ "$(cksum < "$f")" = "$before" ] || changed=0
  done
  return $changed
}
if [ "${GITHUB_ACTIONS:-}" = true ]; then
  for f in "$etc"/sources.list.d/*.list "$etc"/sources.list.d/*.sources; do
    if [ -f "$f" ] && grep -q 'packages\.microsoft\.com' "$f"; then
      mv "$f" "$f.sf-off" && echo "apt-retry: left out $(basename "$f") (packages.microsoft.com: nothing here comes from it)" >&2
    fi
  done
fi
[ -z "$(ls -A "$dpkgdir/updates" 2>/dev/null)" ] || repair
for mirror in "" "http://archive.ubuntu.com/ubuntu/" "mirror+http://mirrors.ubuntu.com/mirrors.txt"; do
  if [ -n "$mirror" ]; then
    switch_mirror "$mirror" || continue
    echo "apt-retry: apt-get $1 failed; retrying through $mirror (sources switched)" >&2
    repair
    if [ "$1" != update ]; then run "${APT_RETRY_TIMEOUT:-240}" update || continue; fi
  fi
  try_mirror "$@" && exit 0
  grep -q 'dpkg was interrupted' "$log" || ! grep -Eq 'Unable to locate package|has no installation candidate|dpkg: error|E: Unmet dependencies' "$log" || break
  echo "apt-retry: apt-get $1 failed${mirror:+ on $mirror}" >&2
  sleep "${APT_RETRY_PAUSE:-5}"
done
echo "apt-retry: apt-get $* failed on every mirror" >&2
exit 1
