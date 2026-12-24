#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# When Android's "taking longer than usual to start" may come: never over a box of the app (android/.../SlowStart.java, which has no
# Android imports: compiled and run here with the desktop's JDK). Skipped (77) without a JDK.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
bin=${JAVA_HOME:+$JAVA_HOME/bin/}
command -v "${bin}javac" >/dev/null && command -v "${bin}java" >/dev/null || { echo "skip: no JDK"; exit 77; }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
cp "$ROOT/tests/android_slow_start_test.java" "$T/SlowStartTest.java" # (javac wants the class's own file name)
"${bin}javac" -d "$T" "$ROOT/android/app/src/main/java/org/sculptforge/app/SlowStart.java" "$T/SlowStartTest.java"
"${bin}java" -cp "$T" org.sculptforge.app.SlowStartTest
