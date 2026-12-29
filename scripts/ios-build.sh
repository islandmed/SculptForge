#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the iPad app (docs/ipad.md) on a Mac with Xcode (GitHub's macOS runners: .github/workflows/ios.yml).
#
#   scripts/ios-build.sh sim [--tests] [--out DIR]   the simulator app (Ninja, arm64): DIR/SculptForge.app; --tests: the core suite too
#   scripts/ios-build.sh device [--build N] [--signed] [--out DIR]
#                                                   the device archive (Xcode, arm64): DIR/SculptForge.xcarchive, unsigned
#                                                   unless --signed (scripts/ios-testflight.sh: manual signing with the App Store
#                                                   profile named $SF_IOS_PROFILE of team $SF_IOS_TEAM, its certificate in the
#                                                   keychain search list)
#
# The members-only build is the default (owner 12-08): StoreKit membership (src/app/IosStoreKit.swift) and the gate, which is
# closed until someone subscribes (the in-app purchase) or signs in with the member code (docs/ipad.md "Membership").
#   --no-store (or SF_IOS_STORE=0) leaves the gate and the sign-in out: dev and simulator builds (the CI smoke run, which has no
#   paywall to get past) open without one. --store is the default, accepted for old command lines.
#   --no-member-code (or SF_IOS_MEMBER_CODE=0) leaves the member-code sign-in out: the in-app purchase is then the only way in
#   (the App Review fallback: nothing else changes).
#
# --build N is the build number (CFBundleVersion; every TestFlight upload needs a higher one, CI passes its run number).
# Prints the .app's or the archive's path last.
set -euo pipefail
cd "$(dirname "$0")/.."

kind=${1:-}
shift || true
out= tests=OFF build=1 signed= store=ON code=ON
[ "${SF_IOS_STORE:-1}" = 0 ] && store=OFF
[ "${SF_IOS_MEMBER_CODE:-1}" = 0 ] && code=OFF
while [ $# -gt 0 ]; do
  case $1 in
    --tests) tests=ON ;;
    --out) out=$2; shift ;;
    --build) build=$2; shift ;;
    --signed) signed=1 ;;
    --store) store=ON ;;
    --no-store) store=OFF ;;
    --no-member-code) code=OFF ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
  esac
  shift
done
# The app trial and one-time unlock (CMake SCULPTFORGE_STORE_OWN), on in every store build (owner 12-20); SF_STORE_OWN=0 turns it off.
own=OFF
if [ $store = ON ] && [ "${SF_STORE_OWN:-1}" = 1 ]; then own=ON; fi
common=(-DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release -DSCULPTFORGE_USE_SYSTEM_SDL=OFF
        -DSCULPTFORGE_IOS_BUILD="$build" -DCMAKE_CXX_SCAN_FOR_MODULES=OFF
        -DSCULPTFORGE_STORE_BILLING=$store -DSCULPTFORGE_STORE_GATE=$store -DSCULPTFORGE_STORE_OWN=$own -DSCULPTFORGE_MEMBER_SIGNIN=$([ $store = ON ] && echo $code || echo OFF))

case $kind in
  sim)
    out=${out:-build-ios-sim}
    cmake -S . -B "$out" -G Ninja "${common[@]}" -DCMAKE_OSX_SYSROOT=iphonesimulator -DSCULPTFORGE_IOS_TESTS=$tests \
      ${CMAKE_CXX_COMPILER_LAUNCHER:+-DCMAKE_C_COMPILER_LAUNCHER=$CMAKE_CXX_COMPILER_LAUNCHER -DCMAKE_CXX_COMPILER_LAUNCHER=$CMAKE_CXX_COMPILER_LAUNCHER}
    targets=(sculptforge)
    [ $tests = ON ] && targets+=(sculptforge_tests)
    cmake --build "$out" --target "${targets[@]}" -- -k 0 # (all compile errors in one CI run)
    echo "$PWD/$out/SculptForge.app"
    ;;
  device)
    out=${out:-build-ios-device}
    # (Xcode: the asset catalog's icon, and the archive xcodebuild signs and exports; static libraries stay out of it)
    cmake -S . -B "$out/xcode" -G Xcode "${common[@]}" -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_XCODE_GENERATE_SCHEME=ON \
      -DCMAKE_XCODE_ATTRIBUTE_SKIP_INSTALL=YES ${signed:+-DSCULPTFORGE_IOS_TEAM="$SF_IOS_TEAM" -DSCULPTFORGE_IOS_PROFILE="$SF_IOS_PROFILE"}
    sign=(CODE_SIGNING_ALLOWED=NO CODE_SIGNING_REQUIRED=NO CODE_SIGN_IDENTITY=)
    if [ -n "$signed" ]; then # (manual signing of the app target only, set in CMake from these two; the rest stays unsigned libraries)
      : "${SF_IOS_TEAM:?} ${SF_IOS_PROFILE:?}"
      sign=()
    fi
    xcodebuild -project "$out/xcode/SculptForge.xcodeproj" -scheme sculptforge -configuration Release -sdk iphoneos \
      -destination 'generic/platform=iOS' -archivePath "$out/SculptForge.xcarchive" -quiet archive ${sign[@]+"${sign[@]}"} # (bash 3.2: an empty array is unbound under set -u)
    app=$(find "$out/SculptForge.xcarchive/Products/Applications" -maxdepth 1 -name '*.app' -print -quit)
    [ -n "$app" ] || { echo "the archive has no app in Products/Applications" >&2; exit 1; }
    python3 -I tests/store_build/check_store_release.py --shipped "$app" >&2 # (what the upload is made from; stdout's last line is the path)
    echo "$PWD/$out/SculptForge.xcarchive"
    ;;
  *) echo "usage: scripts/ios-build.sh sim|device [--tests] [--no-store] [--no-member-code] [--build N] [--out DIR]" >&2; exit 2 ;;
esac
