#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The members-only iPad build in the simulator (.github/workflows/ios.yml, scripts/ios-build.sh --store): it installs and starts,
# StoreKit finds no plans (the simulator has no App Store record of the app), and the paywall must stand: the app keeps
# running (no crash in the StoreKit glue), a screenshot shows the gate. Purchases are tested with packaging/ios/SculptForge.storekit
# in Xcode (docs/ipad.md), never here.
#   tools/ci/ios-store-sim.sh APP OUTDIR
set -uo pipefail
app=$1 out=$2
mkdir -p "$out"
out=$(cd "$out" && pwd)
bundle=app.sculptforge.ipad
# (a list into a variable first: `grep -q` closing the pipe early makes launchctl die of SIGPIPE, and pipefail calls that "not running")
running() { local l; l=$(xcrun simctl spawn "$1" launchctl list 2>/dev/null); grep -q "UIKitApplication:$bundle" <<<"$l"; }
runtime=$(xcrun simctl list runtimes -j | python3 -c '
import json, sys
r = [x for x in json.load(sys.stdin)["runtimes"] if x.get("isAvailable") and x.get("platform", "iOS") == "iOS" and "iOS" in x["name"]]
print(sorted(r, key=lambda x: [int(p) for p in x["version"].split(".")])[-1]["identifier"])')
type=$(xcrun simctl list devicetypes -j | python3 -c '
import json, re, sys
names = [d["name"] for d in json.load(sys.stdin)["devicetypes"]]
for pattern in (r"iPad \(A16\)", r"iPad \(10th generation\)", r"iPad \(9th generation\)"):
    hits = [n for n in names if re.fullmatch(pattern, n)]
    if hits:
        print(sorted(hits)[-1]); break')
[ -n "$type" ] || { echo "no base iPad simulator in this Xcode"; exit 1; }
udid=$(xcrun simctl create sf-store "$type" "$runtime")
xcrun simctl boot "$udid"
xcrun simctl bootstatus "$udid" -b >/dev/null
xcrun simctl install "$udid" "$app" || { echo "install failed"; exit 1; }
fail=0
# The app trial and one-time unlock (SCULPTFORGE_STORE_OWN, off in every build): their Swift still type-checks with it on.
src=$(cd "$(dirname "$0")/../../src/app" && pwd)
if xcrun --sdk iphonesimulator swiftc -typecheck -swift-version 5 -parse-as-library -D SF_STORE_OWN -module-name sf_ios_membership \
     -target "$(uname -m)-apple-ios16.0-simulator" -sdk "$(xcrun --sdk iphonesimulator --show-sdk-path)" \
     "$src/IosStoreKit.swift" "$src/IosMemberSignin.swift"; then
  echo "Swift with SF_STORE_OWN type-checks"
else
  echo "the Swift no longer compiles with SF_STORE_OWN on"; fail=1
fi
# Nothing of the stand-in store, its test verbs or the StoreKit test file in the app (tests/store_build/check_store_release.py)
python3 -I "$(dirname "$0")/../../tests/store_build/check_store_release.py" --shipped "$app" || fail=1
# 1. as it is: StoreKit finds no plans in a simulator, so the screen fails closed (paywall.png)
xcrun simctl launch --terminate-running-process --stdout="$out/store.log" --stderr="$out/store.log" "$udid" $bundle
sleep 100 # (software rendering: a few seconds a frame)
xcrun simctl io "$udid" screenshot "$out/paywall.png" >/dev/null
running "$udid" ||
  { echo "the members-only app is not running 100 s after it started (log: store.log)"; fail=1; }
# 2. the plans' real button text (SF_STORE_DEMO_PLANS: the prices and the trial of packaging/ios/SculptForge.storekit as text; no
# purchase starts from it), upright (1640x2360) then turned once (2360x1640, SF_IOS_TURN as in ios-sim-shots.sh)
SIMCTL_CHILD_SF_STORE_DEMO_PLANS=1 xcrun simctl launch --terminate-running-process --stdout="$out/store-plans.log" \
  --stderr="$out/store-plans.log" "$udid" $bundle
sleep 100
xcrun simctl io "$udid" screenshot "$out/paywall-plans-portrait.png" >/dev/null
SIMCTL_CHILD_SF_STORE_DEMO_PLANS=1 SIMCTL_CHILD_SF_IOS_TURN=landscape xcrun simctl launch --terminate-running-process \
  --stdout="$out/store-plans-turned.log" --stderr="$out/store-plans-turned.log" "$udid" $bundle
sleep 100
xcrun simctl io "$udid" screenshot "$out/paywall-plans-landscape.png" >/dev/null
running "$udid" ||
  { echo "the members-only app is not running after it was turned (log: store-plans-turned.log)"; fail=1; }
find ~/Library/Logs/DiagnosticReports -name 'SculptForge*' -newer "$app" -exec cp {} "$out/" \; 2>/dev/null
ls "$out"/*.ips >/dev/null 2>&1 && { echo "the app crashed (report beside the log)"; fail=1; }
exit $fail
