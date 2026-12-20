#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Checks that every given Play bundle is signed with our UPLOAD key: it verifies as a signed jar, has exactly one signer, and that
# signer's certificate SHA-256 equals the pin in scripts/android-upload-cert.sha256 (the public fingerprint Play Console shows under
# App signing > Upload key certificate; the one place it lives). play.yml's job `publish` runs this before it uploads anything.
#
#   scripts/android-play-verify.sh AAB...      exit 0: all match; 1: a mismatch, an unsigned bundle or no JDK tools
#
# (Not `jarsigner -verify -strict`: our upload certificate is self-signed on purpose, and -strict turns that expected warning into
# exit status 4. The exact certificate pin below is the stronger check.) JDK: $JAVA_HOME, else PATH.
set -euo pipefail
[ $# -gt 0 ] || { echo "usage: android-play-verify.sh AAB..." >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
pin=$(tr -d ' :\n\r' < "$here/android-upload-cert.sha256" | tr 'A-F' 'a-f')
[ "${#pin}" -eq 64 ] || { echo "android-play-verify: scripts/android-upload-cert.sha256 is not a SHA-256" >&2; exit 1; }
bin=${JAVA_HOME:+$JAVA_HOME/bin/}
for t in jarsigner keytool; do
  command -v "${bin}$t" >/dev/null || { echo "android-play-verify: no $t (set JAVA_HOME)" >&2; exit 1; }
done
rc=0
for aab in "$@"; do
  v=$("${bin}jarsigner" -verify -verbose:summary "$aab" 2>&1) || true
  grep -q '^jar verified' <<<"$v" || { echo "android-play-verify: $aab does not verify as a signed jar" >&2; rc=1; continue; }
  got=$("${bin}keytool" -printcert -jarfile "$aab" 2>/dev/null | sed -En 's/^[[:space:]]*SHA256: *([0-9A-Fa-f:]+)$/\1/p' | tr -d ':' | tr 'A-F' 'a-f')
  [ -n "$got" ] || { echo "android-play-verify: $aab has no signer certificate" >&2; rc=1; continue; }
  if [ "$(printf '%s\n' "$got" | wc -l)" -ne 1 ] || [ "$got" != "$pin" ]; then
    echo "android-play-verify: $aab is NOT signed by exactly the SculptForge upload key (certificate(s): $(printf '%s ' $got), expected $pin)" >&2
    rc=1
  else
    echo "ok: $(basename "$aab") signed with the SculptForge upload key"
  fi
done
exit $rc
