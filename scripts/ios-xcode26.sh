#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Sourced by scripts/ios-testflight.sh: App Store Connect only takes builds made with the iOS 26 SDK (Xcode 26 or later; run
# 47803135807 on the macos-15 image's default Xcode 16: "Validation failed: SDK version issue ... iOS 18.5 SDK"). Picks the newest
# Xcode 26+ installed beside the default one (DEVELOPER_DIR), prints the Xcode and the SDK, and fails early below SDK 26.
# SF_XCODE_APPS = the folder that holds the Xcode_*.app bundles (default /Applications; the test points it at stand-ins).
sf_sdk_major() { xcrun --sdk iphoneos --show-sdk-version 2>/dev/null | cut -d. -f1; }
sf_require_xcode26() {
  local apps=${SF_XCODE_APPS:-/Applications} major app best= v cands=()
  major=$(sf_sdk_major); major=${major:-0}
  if [ "$major" -lt 26 ]; then
    for app in "$apps"/Xcode*.app; do # (the newest release: Xcode_26.3.app beats Xcode_26.0.app; a beta suffix is skipped)
      [ -d "$app/Contents/Developer" ] || continue
      v=$(basename "$app" .app); v=${v#Xcode}; v=${v#[_-]}
      [[ $v =~ ^[0-9]+(\.[0-9]+)*$ ]] && [ "${v%%.*}" -ge 26 ] && cands+=("$v $app")
    done
    best=$(printf '%s\n' "${cands[@]}" | sort -V | tail -1 | cut -d' ' -f2-)
    [ -n "$best" ] && export DEVELOPER_DIR=$best/Contents/Developer
    major=$(sf_sdk_major); major=${major:-0}
  fi
  echo "Xcode: $(xcodebuild -version 2>&1 | tr '\n' ' ')| iphoneos SDK $(xcrun --sdk iphoneos --show-sdk-version 2>/dev/null || echo '?')"
  if [ "$major" -lt 26 ]; then
    echo "check failed: the iOS SDK here is older than 26: App Store Connect refuses the upload. Xcode folders found: $(ls -d "$apps"/Xcode*.app 2>/dev/null | xargs -n1 basename 2>/dev/null | tr '\n' ' ')" >&2
    return 4
  fi
}
