#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The simulator layer, on the Mac (tools/flows/README.md): builds the iOS simulator app (unless SKIP_BUILD=1), generates the UI-test
# project, runs FlowUITests in the iPad simulator with REAL taps / keyboard / rotation. Run from anywhere in the repo tree; prints
# "PASS"/"FAIL" lines and exits 0 only when every test passed. Called by ~/Work/.sf/ipad-flows/sim.sh from the Linux box.
#   SF_SIM_UDID=<udid>   the simulator (default: the iPad Pro 13-inch (M5))      SF_SIM_NAME   the device name to look for
#   SKIP_BUILD=1         reuse build-ios-sim/SculptForge.app of this tree         SF_SIM_ONLY=FlowUITests/FlowUITests/testX   one test
set -euo pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin:/opt/homebrew/bin:/usr/local/bin
cd "$(dirname "$0")/../../.."
root=$PWD
name=${SF_SIM_NAME:-iPad Pro 13-inch (M5)}
udid=${SF_SIM_UDID:-$(xcrun simctl list devices available | grep -F "$name" | head -1 | sed -E 's/.*\(([0-9A-F-]{36})\).*/\1/')}
[ -n "$udid" ] || { echo "FAIL no simulator named $name"; exit 2; }
app=$root/build-ios-sim/SculptForge.app
bundle=app.sculptforge.ipad
if [ -z "${SKIP_BUILD:-}" ]; then
  # --no-store: the gate and the sign-in are out (the store build's real StoreKit gate cannot be passed in a simulator without a
  # StoreKit configuration); the Linux flows cover the gate (welcome_gate_ipad).
  scripts/ios-build.sh sim --no-store --out build-ios-sim | tail -1
fi
[ -d "$app" ] || { echo "FAIL no app at $app"; exit 2; }
# The on-screen keyboard: with the Mac's hardware keyboard connected the simulator shows none, and a finger-and-Pencil iPad does.
defaults write com.apple.iphonesimulator ConnectHardwareKeyboard -bool false
xcrun simctl boot "$udid" 2>/dev/null || true
xcrun simctl bootstatus "$udid" -b >/dev/null
xcrun simctl terminate "$udid" $bundle 2>/dev/null || true
xcrun simctl install "$udid" "$app"
python3 -I tools/flows/sim/make_xcodeproj.py tools/flows/sim >/dev/null
out=$root/flow-results; rm -rf "$out"; mkdir -p "$out/state"
only=${SF_SIM_ONLY:+-only-testing:$SF_SIM_ONLY}
set +e
TEST_RUNNER_SF_FLOW_SIM_TOUCH=${SF_FLOW_SIM_TOUCH:-} TEST_RUNNER_SF_FLOW_SIM_DIAG=${SF_FLOW_SIM_DIAG:-} TEST_RUNNER_SF_FLOW_SCRIPTS=$root/tools/flows/sim/scripts TEST_RUNNER_SF_FLOW_STATE_DIR=$out/state \
  xcodebuild test -project tools/flows/sim/FlowUITests.xcodeproj -scheme FlowUITests -destination "platform=iOS Simulator,id=$udid" \
    -derivedDataPath "$root/build-flowtests" -resultBundlePath "$out/result.xcresult" ${only:-} >"$out/xcodebuild.log" 2>&1
rc=$?
set -e
xcrun simctl io "$udid" screenshot "$out/last-screen.png" >/dev/null 2>&1 || true  # (what the simulator showed when the run ended)
grep -E "^Test Case .* (passed|failed)|error:|XCTAssert|failed -" "$out/xcodebuild.log" | sed -E "s/^Test Case .(-\[)?//" | head -40 || true
# (a run that executed no test is not a pass: a wrong -only-testing name ran nothing and said "TEST SUCCEEDED")
ran=$(grep -oE "Executed [0-9]+ tests?" "$out/xcodebuild.log" | tail -1 | grep -oE "[0-9]+" || echo 0)
[ "${ran:-0}" -gt 0 ] || { rc=3; echo "FAIL no test ran"; }
# (skipped is not passed: a run where every test skipped asserted nothing)
skipped=$(grep -cE "^Test Case .* skipped" "$out/xcodebuild.log" || true)
asserted=$(grep -cE "^Test Case .* passed" "$out/xcodebuild.log" || true)
if [ $rc -eq 0 ] && [ "${asserted:-0}" -eq 0 ]; then rc=5; echo "FAIL nothing asserted: $skipped test(s) skipped (real touch input does not reach a --ui-test app yet: tools/flows/README.md)"; fi
if [ $rc -eq 0 ]; then echo "PASS sim flows ($asserted passed, $skipped skipped)"; else echo "FAIL sim flows (xcodebuild exit $rc; $out/xcodebuild.log)"; fi
exit $rc
