#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the iPad app and installs it on a connected iPad with a FREE Apple ID ("Personal Team": no paid account, no App Store
# Connect, no secrets in the repo). Runs on a Mac with Xcode 16+ (the owner's iPad, docs/ipad.md "Your own iPad").
#
#   scripts/ios-install.sh --check                  what is still missing (Xcode, licence, Apple ID, iPad, Developer Mode)
#   scripts/ios-install.sh [--device NAME|UDID] [--team ID] [--no-launch] [--no-store]
#                                                   build, install, launch; the members-only build (the paywall) is the
#                                                   default, its products only load for the real bundle id (TestFlight, or Xcode
#                                                   with packaging/ios/SculptForge.storekit, docs/ipad.md "Membership"): a dev
#                                                   install of your own wants --no-store (no gate, no sign-in)
#
# A free provisioning profile lasts 7 days: run it again (the installed app and its projects stay) and the week restarts.
# Signing needs the Mac's GUI session: over ssh the login keychain stays locked (errSecInternalComponent), so run this in
# Terminal on the Mac itself (or a double-clicked .command that runs it).
# Needs: Xcode with a SEPARATE free Apple ID added (Settings > Accounts; never the company's paid enrolment: a paid team is refused), the iPad paired by cable once (Developer Mode on, "Trust"), the
# Mac's login keychain unlocked (over ssh: `security unlock-keychain ~/Library/Keychains/login.keychain-db` first).
# The bundle id is app.sculptforge.ipad.dev: a free team can't register the real one if a paid team ever does.
# Exit 3: a step only the owner can do is missing (the message says which, one line each).
set -euo pipefail
cd "$(dirname "$0")/.."

check= device= team=${SF_APPLE_TEAM:-} launch=1 store=ON code=ON
while [ $# -gt 0 ]; do
  case $1 in
    --check) check=1 ;;
    --device) device=$2; shift ;;
    --team) team=$2; shift ;;
    --no-launch) launch= ;;
    --store) store=ON ;;
    --no-store) store=OFF ;;
    --no-member-code) code=OFF ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
  esac
  shift
done
bundle=app.sculptforge.ipad.dev
out=build-ios-install
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
missing=()

# Xcode installed but xcode-select still on the command line tools (it needs sudo to switch): use the app directly.
if ! xcodebuild -version >/dev/null 2>&1 && [ -d /Applications/Xcode.app/Contents/Developer ]; then
  export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
fi

# --- Xcode ---
if ! xcodebuild -version >/dev/null 2>&1; then
  missing+=("Xcode is not installed (App Store > Xcode), or not selected: sudo xcode-select -s /Applications/Xcode.app")
elif ! xcrun --find devicectl >/dev/null 2>&1; then
  missing+=("Xcode is older than 15 (no devicectl): update it")
elif ! xcodebuild -checkFirstLaunchStatus >/dev/null 2>&1; then
  missing+=("Xcode has not been opened once yet (licence and components): open it, Agree, Install")
fi

# --- the free team (a separate free Apple ID added in Xcode > Settings > Accounts; never the company's paid one) ---
cat > "$tmp/teams.py" <<'PYEOF'
import plistlib, sys
try: d = plistlib.load(open(sys.argv[1], "rb"))  # (Xcode's plist holds binary data: plutil's JSON conversion fails on it)
except Exception: sys.exit(0)
for teams in (d.get("IDEProvisioningTeamByIdentifier") or {}).values():
    for t in teams or []:
        if t.get("teamID"): print("free" if t.get("isFreeProvisioningTeam") else "paid", t["teamID"])
PYEOF
defaults export com.apple.dt.Xcode "$tmp/xcode.plist" 2>/dev/null || true
teams=$(python3 -I "$tmp/teams.py" "$tmp/xcode.plist" || true)
free=$(printf '%s\n' "$teams" | awk '$1 == "free" { print $2 }' | sort -u)
if [ -n "$team" ]; then
  printf '%s\n' "$free" | grep -qx "$team" ||
    missing+=("Team $team is not a free Personal Team in Xcode: this script signs with a free Apple ID only (a paid team is refused)")
elif [ "$(printf '%s\n' "$free" | grep -c .)" = 1 ]; then
  team=$free
elif [ -n "$free" ]; then
  missing+=("More than one free team in Xcode: pass --team ID (one of: $(echo $free))")
elif [ -n "$teams" ]; then
  missing+=("Xcode has only paid teams: add the SEPARATE free Apple ID meant for this (never the company's); a paid team is refused")
else
  missing+=("No Apple ID in Xcode: Xcode > Settings > Accounts > + > Apple ID (the separate free one; a Personal Team appears)")
fi
# A paid team's signing identities must not be on this Mac: only the free team's "Apple Development" one belongs here.
if security find-identity -v -p codesigning 2>/dev/null | grep -q -E "Developer ID|Distribution"; then
  missing+=("This Mac's keychain holds a Developer ID or Distribution identity: remove it (only the free team's Apple Development one belongs here)")
fi

# --- the iPad ---
udid= name=
if xcrun --find devicectl >/dev/null 2>&1; then
  xcrun devicectl list devices --json-output "$tmp/devices.json" >/dev/null 2>&1 || true
  cat > "$tmp/pick.py" <<'PYEOF'
import json, sys
try: d = json.load(open(sys.argv[1]))
except Exception: sys.exit(0)
want = sys.argv[2]
for dev in d.get("result", {}).get("devices", []):
    hw, p, c = dev.get("hardwareProperties", {}), dev.get("deviceProperties", {}), dev.get("connectionProperties", {})
    if hw.get("deviceType") != "iPad": continue
    if c.get("pairingState") != "paired": continue
    if want and want not in (hw.get("udid"), dev.get("identifier"), p.get("name")): continue
    print(dev.get("identifier"), p.get("name", "iPad").replace(" ", "_")); break
PYEOF
  picked=$(python3 -I "$tmp/pick.py" "$tmp/devices.json" "$device" || true)
  udid=${picked%% *} name=${picked#* }
  if [ -z "$udid" ]; then
    missing+=("No paired iPad: plug it in, unlock it, tap Trust, and in Xcode > Window > Devices and Simulators wait until it shows")
  else
    xcrun devicectl device info details --device "$udid" --json-output "$tmp/info.json" >/dev/null 2>&1 || true
    mode=$(python3 -I -c '
import json, sys
try: d = json.load(open(sys.argv[1]))
except Exception: sys.exit(0)
print(d.get("result", {}).get("deviceProperties", {}).get("developerModeStatus", ""))' "$tmp/info.json" 2>/dev/null || true)
    [ -z "$mode" ] || [ "$mode" = enabled ] ||
      missing+=("Developer Mode is off on the iPad: Settings > Privacy & Security > Developer Mode > On (it restarts)")
  fi
fi

if [ ${#missing[@]} -gt 0 ]; then
  printf 'missing: %s\n' "${missing[@]}"
  exit 3
fi
echo "ready: team $team, iPad ${name//_/ } ($udid)"
[ -z "$check" ] || exit 0

# --- build (Xcode generator, automatic signing with the free team) ---
build=$(date +%y%m%d%H%M)
own=OFF # (the app trial and one-time unlock, CMake SCULPTFORGE_STORE_OWN: on in every store build; SF_STORE_OWN=0 turns it off)
if [ $store = ON ] && [ "${SF_STORE_OWN:-1}" = 1 ]; then own=ON; fi
cmake -S . -B "$out" -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_BUILD_TYPE=Release -DSCULPTFORGE_USE_SYSTEM_SDL=OFF -DSCULPTFORGE_IOS_BUILD="$build" \
  -DSCULPTFORGE_IOS_BUNDLE_ID="$bundle" -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DCMAKE_XCODE_GENERATE_SCHEME=ON \
  -DSCULPTFORGE_STORE_BILLING=$store -DSCULPTFORGE_STORE_GATE=$store -DSCULPTFORGE_STORE_OWN=$own -DSCULPTFORGE_MEMBER_SIGNIN=$([ $store = ON ] && echo $code || echo OFF) >/dev/null
xcodebuild -project "$out/SculptForge.xcodeproj" -scheme sculptforge -configuration Release -sdk iphoneos \
  -destination "id=$udid" -allowProvisioningUpdates -quiet build \
  DEVELOPMENT_TEAM="$team" CODE_SIGN_STYLE=Automatic PRODUCT_BUNDLE_IDENTIFIER="$bundle"
app=$(find "$out/Release-iphoneos" -maxdepth 1 -name 'SculptForge.app' -print -quit)
[ -n "$app" ] || { echo "no SculptForge.app under $out/Release-iphoneos" >&2; exit 1; }

# --- install and start ---
xcrun devicectl device install app --device "$udid" "$app"
if [ -n "$launch" ]; then
  xcrun devicectl device process launch --device "$udid" --terminate-existing "$bundle" ||
    echo "installed; the iPad is locked or the app untrusted: unlock it, then Settings > General > VPN & Device Management > your Apple ID > Trust"
fi
echo "installed $bundle (build $build) on ${name//_/ }; the free profile lasts 7 days: run this script again to renew it"
