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
xcrun simctl launch --terminate-running-process --stdout="$out/store.log" --stderr="$out/store.log" "$udid" $bundle
sleep 100 # (software rendering: a few seconds a frame)
xcrun simctl io "$udid" screenshot "$out/paywall.png" >/dev/null
fail=0
xcrun simctl spawn "$udid" launchctl list | grep -q "UIKitApplication:$bundle" ||
  { echo "the members-only app is not running 100 s after it started (log: store.log)"; fail=1; }
find ~/Library/Logs/DiagnosticReports -name 'SculptForge*' -newer "$app" -exec cp {} "$out/" \; 2>/dev/null
ls "$out"/*.ips >/dev/null 2>&1 && { echo "the app crashed (report beside the log)"; fail=1; }
exit $fail
