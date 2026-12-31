#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the Android APK (android/README.md): the app's native code with the NDK (libmain.so + libSDL3.so per ABI),
# then the Gradle project around it.
#
#   scripts/android-build.sh [--abi arm64-v8a] [--abi x86_64] [--debug] [--unsigned] [--out DIR]
#                            [--store] [--play] [--members] [--deps DIR]
#
# The APK is signed with this machine's debug key (a tester build that installs as it is), or with --unsigned left
# for scripts/android-sign.sh.
#
# Store builds (docs/design/android-stores.md): --store is the F-Droid build: no update check (the store updates the app),
# no payment links, no INTERNET permission (nothing in the Android build uses the network without it), no "dev" stamp, source
# paths mapped out of the binaries (reproducible), always unsigned. --play is --store as an Android App Bundle (an .aab for
# Google Play, unsigned: the upload key signs it elsewhere) that targets API 36 (Play's rule since 2026-08-31) and sells the
# membership through Play Billing (its only extra: the billing library, permissions BILLING and ACCESS_NETWORK_STATE).
# --members is the members' sideloaded APK: members only through member sign-in (docs/design/member-signin.md).
# --deps DIR builds from sources already on disk instead of downloading: DIR/SDL3, DIR/imgui and DIR/glm hold SDL 3.4.18 (tag
# release-3.4.18), Dear ImGui v1.91.9 and GLM 1.0.1 (F-Droid's srclibs), the same versions cmake/Fetch.cmake pins.
#
# Needs ANDROID_HOME (the SDK, with build-tools and platform 35), an NDK (ANDROID_NDK_HOME, else the newest in the
# SDK), Java 17, CMake 3.24+, Ninja and Gradle 8.9+ on PATH. GitHub's ubuntu-24.04 runners have all of them.
# Prints the APK's path last.
set -euo pipefail
# Projects never go to Google's cloud backup unless the user chooses it (an explicit in-app backup, later).
if grep -q 'android:allowBackup="true"\|fullBackupContent\|dataExtractionRules' android/app/src/main/AndroidManifest.xml; then
  echo "AndroidManifest.xml: allowBackup must be false, with no backup rules (users' projects stay on the device)" >&2; exit 1
fi
cd "$(dirname "$0")/.."
# The Play build alone backs up one file, the app trial's two times (src/play): its rules may name nothing else.
for f in android/app/src/play/res/xml/play_backup.xml android/app/src/play/res/xml/play_data_extraction.xml; do
  if [ "$(grep -c '<include domain="sharedpref" path="sf_trial.xml" />' "$f")" != "$(grep -c '<include' "$f")" ] || ! grep -q '<include' "$f"; then
    echo "$f: only sf_trial.xml may be backed up (users' projects stay on the device)" >&2; exit 1
  fi
done

abis=() type=release out=build-android unsigned= store= play= members= deps=
while [ $# -gt 0 ]; do
  case $1 in
    --abi) abis+=("$2"); shift ;;
    --debug) type=debug ;;
    --unsigned) unsigned=-PsfUnsigned=1 ;;
    --out) out=$2; shift ;;
    --store) store=1; unsigned=-PsfUnsigned=1 ;;
    --play) store=1; play=1; unsigned=-PsfUnsigned=1 ;;
    --members) members=1 ;;
    --deps) deps=$(cd "$2" && pwd); shift ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
  esac
  shift
done
[ ${#abis[@]} -gt 0 ] || abis=(arm64-v8a)
if [ -n "$deps" ]; then
  for d in SDL3 imgui glm; do [ -d "$deps/$d" ] || { echo "--deps: $deps/$d is missing" >&2; exit 2; }; done
fi

: "${ANDROID_HOME:?ANDROID_HOME is not set (the Android SDK)}"
ndk=${ANDROID_NDK_HOME:-${ANDROID_NDK_LATEST_HOME:-$(ls -d "$ANDROID_HOME"/ndk/* 2>/dev/null | sort -V | tail -1)}}
[ -f "$ndk/build/cmake/android.toolchain.cmake" ] || { echo "No Android NDK (set ANDROID_NDK_HOME)" >&2; exit 1; }
version=$(sed -nE 's/^project\(SculptForge VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
IFS=. read -r ma mi pa <<<"$version"
code=$((ma * 1000000 + mi * 1000 + pa)) # 0.12.6 -> 12006: a newer version installs over an older one

# Store builds: no update check, no payment links, no dev stamp; the checkout's path is mapped out of every string in the code
# (assert and log text, debug info), so two machines building the same tag in different folders get the same libraries.
store_cmake=() store_gradle=()
# The app trial and one-time unlock (CMake SCULPTFORGE_STORE_OWN, Gradle sfStoreOwn): on in the Play build (owner
# 12-20; SF_STORE_OWN=0 turns it off); every other build is told OFF (a reused native folder keeps what it was configured with).
own=OFF
if [ -n "$play" ] && [ "${SF_STORE_OWN:-1}" = 1 ]; then own=ON; fi
if [ -n "$store" ]; then
  pmap="-ffile-prefix-map=$PWD=/sf"
  [ -z "$deps" ] || pmap="$pmap -ffile-prefix-map=$deps=/deps"
  store_cmake=(-DSCULPTFORGE_ANDROID_UPDATE_CHECK=OFF -DSCULPTFORGE_EXTERNAL_PAYMENT_LINKS=OFF -DSCULPTFORGE_DEV_BUILD=OFF
    "-DCMAKE_C_FLAGS=$pmap" "-DCMAKE_CXX_FLAGS=$pmap")
  store_gradle=(-PsfStore=1)
fi
# Play: the membership through Play Billing (docs/design/android-stores.md): the native glue (SCULPTFORGE_STORE_BILLING) and the
# Java side with the library (Gradle sfPlay; the library is AndroidX). F-Droid and the sideloaded APK have neither.
# The Play build is members-only (SCULPTFORGE_STORE_GATE) once the Play licence key is in android/play-license-key.txt; until
# then it builds without the gate and says so (CMake refuses a gate without the key: no purchase could verify).
if [ -n "$play" ]; then
  store_gradle+=(-PsfTargetSdk=36 -PsfPlay=1 -Pandroid.useAndroidX=true)
  if grep -qE '^[A-Za-z0-9+/=]{100,}$' android/play-license-key.txt; then
    store_cmake+=(-DSCULPTFORGE_STORE_BILLING=ON -DSCULPTFORGE_STORE_GATE=ON)
  else
    store_cmake+=(-DSCULPTFORGE_STORE_BILLING=ON -DSCULPTFORGE_STORE_GATE=OFF)
    echo "android-build.sh: WARNING: no Play licence key in android/play-license-key.txt: this Play build is NOT members-only" >&2
  fi
elif [ -n "$store" ]; then
  store_cmake+=(-DSCULPTFORGE_STORE_BILLING=OFF -DSCULPTFORGE_STORE_GATE=OFF) # (the same native folder as a Play build: back off)
fi
store_cmake+=(-DSCULPTFORGE_STORE_OWN=$own)
if [ $own = ON ]; then store_gradle+=(-PsfStoreOwn=1); fi
# Member sign-in (docs/design/member-signin.md): --members is the members' sideloaded APK: sign-in is its members-only gate, no
# store, no update check (it would reach the network without a sign-in; members hear of releases in #members), no website
# membership asks. A Play build gets sign-in ("existing members sign in") only with SF_PLAY_SIGNIN=1: it brings INTERNET back,
# so the Play Console's Data safety answers change first (docs/design/member-signin.md, owner list).
member_cmake=() member_gradle=()
if [ -n "$members" ]; then
  [ -z "$store" ] || { echo "--members is the sideloaded members' APK: not with --store or --play (SF_PLAY_SIGNIN=1 for Play)" >&2; exit 2; }
  member_cmake=(-DSCULPTFORGE_MEMBER_SIGNIN=ON -DSCULPTFORGE_STORE_BILLING=OFF -DSCULPTFORGE_STORE_GATE=OFF
    -DSCULPTFORGE_ANDROID_UPDATE_CHECK=OFF -DSCULPTFORGE_EXTERNAL_PAYMENT_LINKS=OFF)
  member_gradle=(-PsfMember=1)
elif [ -n "$play" ] && [ "${SF_PLAY_SIGNIN:-0}" = 1 ]; then
  member_cmake=(-DSCULPTFORGE_MEMBER_SIGNIN=ON)
  member_gradle=(-PsfMember=1)
else
  member_cmake=(-DSCULPTFORGE_MEMBER_SIGNIN=OFF) # (the same native folder as a members' build: back off)
fi
deps_cmake=()
if [ -n "$deps" ]; then
  deps_cmake=(-DFETCHCONTENT_SOURCE_DIR_SDL3="$deps/SDL3" -DFETCHCONTENT_SOURCE_DIR_IMGUI="$deps/imgui" -DFETCHCONTENT_SOURCE_DIR_GLM="$deps/glm")
fi

cmake_type=Release
[ $type = debug ] && cmake_type=RelWithDebInfo
jni=$PWD/$out/jniLibs
rm -rf "$jni" "$out/symbols"
sdl=
for abi in "${abis[@]}"; do
  b=$out/native-$abi
  # (no C++ modules here: CMake would scan with the system's clang-scan-deps, which can't read the NDK's PCHs)
  cmake -S . -B "$b" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=$cmake_type -DSCULPTFORGE_USE_SYSTEM_SDL=OFF -DSCULPTFORGE_PLUGINS=OFF \
    -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON \
    ${deps_cmake[@]+"${deps_cmake[@]}"} ${store_cmake[@]+"${store_cmake[@]}"} ${member_cmake[@]+"${member_cmake[@]}"} \
    ${CMAKE_CXX_COMPILER_LAUNCHER:+-DCMAKE_C_COMPILER_LAUNCHER=$CMAKE_CXX_COMPILER_LAUNCHER -DCMAKE_CXX_COMPILER_LAUNCHER=$CMAKE_CXX_COMPILER_LAUNCHER}
  cmake --build "$b" --target sculptforge -- -k 0 # (all compile errors in one CI run)
  mkdir -p "$jni/$abi"
  cp "$b/libmain.so" "$jni/$abi/"
  cp "$(find "$b" -name libSDL3.so -print -quit)" "$jni/$abi/"
  # Google Play reads crash reports with the symbol tables the strip below removes: the bundle's own copy goes in a zip beside it.
  if [ -n "$play" ]; then mkdir -p "$out/symbols/$abi"; cp "$jni/$abi"/*.so "$out/symbols/$abi/"; fi
  # Release: no debug sections in the APK (RelWithDebInfo keeps them, for ndk-stack).
  if [ $type = release ]; then "$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip --strip-unneeded "$jni/$abi"/*.so; fi
  sdl=$(sed -nE 's/^SDL3_SOURCE_DIR:STATIC=(.*)/\1/p' "$b/CMakeCache.txt") # (SDL's own project() sets it)
done
[ -d "$sdl/android-project/app/src/main/java" ] || { echo "SDL's Java sources not found in '$sdl'" >&2; exit 1; }

# Density fallbacks for the launcher icon (the cube); Android 9+ shows the lion in res/mipmap-anydpi-v26.
res=$PWD/$out/res
rm -rf "$res"
for d in mdpi:48 hdpi:64 xhdpi:128 xxhdpi:128 xxxhdpi:256; do
  mkdir -p "$res/mipmap-${d%%:*}"
  cp "assets/branding/sculptforge-${d##*:}.png" "$res/mipmap-${d%%:*}/ic_launcher.png"
done

# The licence and the third-party notices travel inside the APK (assets/, read by the About window): the licences of
# what is linked in (MIT, BSD, OFL, ISC, Apache) want their notices with every binary copy, and a phone is offline.
case $out in /*) assets=$out/assets ;; *) assets=$PWD/$out/assets ;; esac
rm -rf "$assets"
mkdir -p "$assets"
cp LICENSE LICENSE-EXCEPTION.md THIRD_PARTY_NOTICES.md "$assets/"

if ! command -v gradle >/dev/null; then # (pinned; checked against Gradle's published SHA-256)
  g=gradle-8.11.1
  if [ ! -x "$out/$g/bin/gradle" ]; then
    curl -fsSL --retry 3 -o "$out/$g-bin.zip" "https://services.gradle.org/distributions/$g-bin.zip"
    echo "$(curl -fsSL --retry 3 "https://services.gradle.org/distributions/$g-bin.zip.sha256")  $out/$g-bin.zip" | sha256sum -c -
    (cd "$out" && unzip -q -o "$g-bin.zip")
  fi
  PATH=$PWD/$out/$g/bin:$PATH
fi
task=assembleRelease
[ $type = debug ] && task=assembleDebug
[ -z "$play" ] || task=bundleRelease
# Maven Central rate-limits shared CI IPs (429, or a "not found" Gradle then caches for 24 h): a dependency-resolution failure is
# tried again, twice, after a pause and with --refresh-dependencies (drops those cached misses). Any other failure stops at once.
refresh=
for attempt in 1 2 3; do
  if (cd android && gradle --no-daemon -q "$task" -PsfJniLibs="$jni" -PsfRes="$res" -PsfAssets="$assets" \
        -PsfSdlJava="$sdl/android-project/app/src/main/java" -PsfVersion="$version" -PsfVersionCode="$code" $unsigned ${store_gradle[@]+"${store_gradle[@]}"} ${member_gradle[@]+"${member_gradle[@]}"} $refresh) \
        2>&1 | tee "$out/gradle.log"; then break; fi
  if [ "$attempt" -ge 3 ] || ! grep -qE 'Could not (resolve|find|get|GET)|Received status code (429|5[0-9][0-9])|timed out|Connection reset' "$out/gradle.log"; then
    exit 1
  fi
  echo "gradle: dependency resolution failed (attempt $attempt of 3); trying again in $((attempt * 45)) s" >&2
  sleep $((attempt * 45))
  refresh=--refresh-dependencies
done
suffix=-test
[ $type = debug ] && suffix=-debug
[ -n "$unsigned" ] && suffix=-unsigned
name=$out/SculptForge-$version-android-$(IFS=+; echo "${abis[*]}")
if [ -n "$play" ]; then # (the bundle Google Play takes; the upload key signs it in a separate step, never here)
  dest=$name-play.aab
  cp "$(find android/app/build/outputs/bundle/$type -name '*.aab' -print -quit)" "$dest"
  # (uploaded by hand next to the bundle: Play Console > App bundle explorer > Downloads > Native debug symbols; same build, same IDs)
  (cd "$out/symbols" && zip -qr -X "../$(basename "$name")-native-debug-symbols.zip" .)
else
  dest=$name$suffix.apk
  cp "$(find android/app/build/outputs/apk/$type -name '*.apk' -print -quit)" "$dest"
fi
echo "$dest"
