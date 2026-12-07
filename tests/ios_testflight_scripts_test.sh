#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/ios-xcode26.sh and scripts/ios-testflight-export.sh with stand-in xcodebuild/xcrun (no Mac, no Apple): the newest Xcode
# 26+ is picked and an older SDK fails early; an export that fails (exit code, or "EXPORT FAILED" / "Validation failed" under exit 0:
# the 12-07 run that stayed green) makes the script exit non-zero; a clean export passes; the issuer id never reaches the output.
set -uo pipefail
case $(uname -s) in Linux|Darwin) ;; *) echo "skipped: stand-in tools need a Unix shell"; exit 0 ;; esac
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
mkdir -p "$S/bin" "$S/apps/Xcode_16.4.app/Contents/Developer" "$S/apps/Xcode_26.0.app/Contents/Developer" "$S/apps/Xcode_26.3.app/Contents/Developer" "$S/apps/Xcode_26.0.1.app/Contents/Developer" "$S/apps/Xcode_27_beta.app/Contents/Developer" "$S/old/Xcode_16.4.app/Contents/Developer"
cat > "$S/bin/xcrun" <<'X'
#!/bin/bash
case "${DEVELOPER_DIR:-}" in *Xcode_26*) echo 26.0 ;; *) echo 18.5 ;; esac
X
cat > "$S/bin/xcodebuild" <<'X'
#!/bin/bash
if [ "$1" = -version ]; then echo "Xcode ${DEVELOPER_DIR:-default}"; exit 0; fi
case "$STUB_MODE" in
  ok) ;;
  code) echo "** EXPORT FAILED **"; exit 70 ;;
  text) echo "Validation failed: SDK version issue. issuer $ASC_ISSUER_ID"; echo "** EXPORT FAILED **"; exit 0 ;;
esac
X
chmod +x "$S/bin/"*
export PATH="$S/bin:$PATH" ASC_KEY_ID=ABCDE12345 ASC_ISSUER_ID=69a6de70-03db-47e3-e053-5b8c7c11a4d1

# Xcode selection
out=$(unset DEVELOPER_DIR; SF_XCODE_APPS=$S/apps bash -c ". '$ROOT/scripts/ios-xcode26.sh'; sf_require_xcode26 && echo \"picked \$DEVELOPER_DIR\"" 2>&1) || fail "xcode 26 present but refused: $out"
[[ $out == *"picked $S/apps/Xcode_26.3.app/Contents/Developer"* && $out == *"SDK 26.0"* ]] || fail "wrong Xcode picked: $out"
out=$(unset DEVELOPER_DIR; SF_XCODE_APPS=$S/old bash -c ". '$ROOT/scripts/ios-xcode26.sh'; sf_require_xcode26" 2>&1); rc=$?
[ $rc -eq 4 ] && [[ $out == *"older than 26"* && $out == *"SDK 18.5"* ]] || fail "old SDK was not refused (exit $rc): $out"
out=$(DEVELOPER_DIR=$S/apps/Xcode_26.0.app/Contents/Developer SF_XCODE_APPS=$S/old bash -c ". '$ROOT/scripts/ios-xcode26.sh'; sf_require_xcode26" 2>&1) || fail "already on SDK 26 but refused: $out"

# Export
run() { STUB_MODE=$1 "$ROOT/scripts/ios-testflight-export.sh" "$S/a.xcarchive" "$S/e.plist" "$S/o/export" "$S/k.p8" 2>&1; }
out=$(run ok) || fail "clean export failed: $out"
out=$(run code); rc=$?; [ $rc -ne 0 ] && [[ $out == *"EXPORT FAILED"* ]] || fail "failing export (exit 70) passed ($rc): $out"
out=$(run text); rc=$?; [ $rc -ne 0 ] && [[ $out == *"Validation failed"* ]] || fail "export failure under exit 0 passed ($rc): $out"
[[ $out != *69a6de70* ]] || fail "the issuer id reached the output: $out"
echo "ok: Xcode 26 picked, old SDK refused, failed exports exit non-zero, issuer id hidden"
