#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds, signs and uploads the iPad app to TestFlight with no third-party tools: xcodebuild archives with a distribution
# certificate and provisioning profile the owner made once by hand (imported into a temporary keychain), exports, and uploads
# with an App Store Connect API key that can only upload (role App Manager).
#
#   scripts/ios-testflight.sh --check               validate the secrets' shapes and the certificate/profile pairing, then ask App Store
#                                                   Connect (altool --list-apps, read-only) whether the key works and the app record exists
#                                                   (--offline skips that one network call); nothing is built
#   scripts/ios-testflight.sh --build N [--out DIR]
#
# Needs, in the environment (GitHub: the "testflight" environment's secrets, which only the owner adds):
#   ASC_KEY_ID, ASC_ISSUER_ID   the App Store Connect API key's id and its issuer id
#   ASC_KEY_P8                  the key itself (the .p8 file's text)
#   APPLE_TEAM_ID               the developer team (10 characters)
#   DIST_CERT_P12_B64           the Apple Distribution certificate with its private key (.p12), base64
#   DIST_CERT_PASSWORD          the .p12's password
#   DIST_PROFILE_B64            the App Store provisioning profile for the bundle id (.mobileprovision), base64
#   TESTFLIGHT_TESTERS          optional secret: comma list of e-mails for the internal "Core team" group (set in the testflight environment; unset: the team's admins)
# After the upload scripts/ios-testflight-group.py waits for Apple to process the build, answers export compliance, makes sure
# the internal group "Core team" exists with the testers, and adds the build (nothing is deleted; a second run changes nothing).
# None of them is ever printed: no `set -x`, every file is private (umask 077) in a temporary folder, the keychain is
# temporary with a random password; all of it is removed on exit. The .p12 password is read from a file descriptor everywhere except
# `security import -P` (which has no such option: it is in that one command's arguments, on an ephemeral runner only). Exit 3 when any is missing (the job is dormant until then).
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."

build= out=build-ios-testflight check= offline=
while [ $# -gt 0 ]; do
  case $1 in
    --check) check=1 ;;
    --offline) offline=1 ;;
    --build) build=$2; shift ;;
    --out) out=$2; shift ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
  esac
  shift
done
[ -n "$check" ] || [ -n "$build" ] || { echo "--build N is required (a number higher than the last upload's), or --check" >&2; exit 2; }
for v in ASC_KEY_ID ASC_ISSUER_ID ASC_KEY_P8 APPLE_TEAM_ID DIST_CERT_P12_B64 DIST_CERT_PASSWORD DIST_PROFILE_B64; do
  [ -n "${!v:-}" ] || { echo "$v is not set: no TestFlight upload (the owner adds the testflight environment's secrets)"; exit 3; }
done
bundle_id=app.sculptforge.ipad
bad() { echo "check failed: $*" >&2; exit 4; }

work=$(mktemp -d)
keychain=${RUNNER_TEMP:-$work}/sf-signing.keychain-db # (CI: the workflow's always() step deletes this path too)
searchlist=$(security list-keychains -d user | tr -d '"' | tr '\n' ' ')
cleanup() {
  [ -f "$keychain" ] && security delete-keychain "$keychain" >/dev/null 2>&1 || true
  [ -n "$searchlist" ] && security list-keychains -d user -s $searchlist >/dev/null 2>&1 || true
  [ -n "${profile_file:-}" ] && rm -f "$profile_file"
  [ -n "${asc_key_file:-}" ] && rm -f "$asc_key_file"
  rm -rf "$work"
}
trap cleanup EXIT

# The key, the certificate and the profile, each in a private file
key=$work/AuthKey.p8; p12=$work/dist.p12; prof=$work/dist.mobileprovision
printf '%s\n' "$ASC_KEY_P8" > "$key"
printf '%s' "$DIST_CERT_P12_B64" | base64 --decode > "$p12" 2>/dev/null || bad "DIST_CERT_P12_B64 is not base64"
printf '%s' "$DIST_PROFILE_B64" | base64 --decode > "$prof" 2>/dev/null || bad "DIST_PROFILE_B64 is not base64"
unset ASC_KEY_P8 DIST_CERT_P12_B64 DIST_PROFILE_B64 # (nothing below needs the text itself)

# The shapes (not the values: nothing here prints a secret)
[[ $ASC_KEY_ID =~ ^[A-Z0-9]{10}$ ]] || bad "ASC_KEY_ID is not 10 letters/digits"
[[ $ASC_ISSUER_ID =~ ^[0-9a-fA-F-]{36}$ ]] || bad "ASC_ISSUER_ID is not a UUID"
[[ $APPLE_TEAM_ID =~ ^[A-Z0-9]{10}$ ]] || bad "APPLE_TEAM_ID is not 10 letters/digits"
grep -q 'BEGIN PRIVATE KEY' "$key" || bad "ASC_KEY_P8 is not the .p8 key's text"
# (the p12 password is read from a file descriptor, never an argument; -legacy: Apple's p12 files use the old ciphers)
openssl pkcs12 -in "$p12" -passin fd:3 -nokeys -clcerts -out "$work/cert.pem" 3<<<"$DIST_CERT_PASSWORD" >/dev/null 2>&1 \
  || openssl pkcs12 -legacy -in "$p12" -passin fd:3 -nokeys -clcerts -out "$work/cert.pem" 3<<<"$DIST_CERT_PASSWORD" >/dev/null 2>&1 \
  || bad "the certificate (.p12) does not open with DIST_CERT_PASSWORD"
openssl x509 -in "$work/cert.pem" -noout -checkend 86400 >/dev/null || bad "the distribution certificate has expired"
openssl x509 -in "$work/cert.pem" -noout -subject | grep -q 'Apple Distribution' || bad "the certificate is not an Apple Distribution certificate"
security cms -D -i "$prof" > "$work/profile.plist" 2>/dev/null || bad "DIST_PROFILE_B64 is not a provisioning profile"
pl() { /usr/libexec/PlistBuddy -c "Print :$1" "$work/profile.plist" 2>/dev/null; }
profile_name=$(pl Name); profile_uuid=$(pl UUID)
[ "$(pl Entitlements:application-identifier)" = "$APPLE_TEAM_ID.$bundle_id" ] || bad "the profile is not for $bundle_id under APPLE_TEAM_ID"
[ "$(pl TeamIdentifier:0)" = "$APPLE_TEAM_ID" ] || bad "the profile belongs to another team"
pl ProvisionedDevices >/dev/null && bad "the profile lists devices: it is a development/ad hoc profile, not App Store"
[ "$(pl Platform:0)" = iOS ] || bad "the profile is not for iOS"
now=$(date +%s); exp=$(date -j -f '%a %b %d %T %Z %Y' "$(pl ExpirationDate)" +%s 2>/dev/null || echo 0)
[ "$exp" -gt "$now" ] || bad "the provisioning profile has expired (or its date is unreadable)"
# the profile must hold this certificate
want=$(openssl x509 -in "$work/cert.pem" -outform der | openssl dgst -sha1 | awk '{print $NF}')
found=
for i in 0 1 2 3 4 5 6 7 8 9; do
  der=$(plutil -extract "DeveloperCertificates.$i" raw -o - "$work/profile.plist" 2>/dev/null) || break
  [ "$(printf '%s' "$der" | base64 --decode | openssl dgst -sha1 | awk '{print $NF}')" = "$want" ] && found=1
done
[ -n "$found" ] || bad "the profile was made for another certificate than the .p12's"
xcodebuild -version >/dev/null || bad "no Xcode on this Mac"
# (Apple takes only builds from the iOS 26 SDK: Xcode 26 is picked beside the runner's default; see scripts/ios-xcode26.sh)
. scripts/ios-xcode26.sh
sf_require_xcode26 >&2 || exit 4
if [ -n "$check" ] && [ -z "$offline" ]; then
  # The key-auth no-op: lists the team's apps with the API key (altool reads ~/.private_keys/AuthKey_<id>.p8; removed on exit).
  # It proves the key id, issuer and key text belong together and that the app record (step 3 of the owner's list) exists.
  mkdir -p "$HOME/.private_keys"; asc_key_file="$HOME/.private_keys/AuthKey_$ASC_KEY_ID.p8"; cp "$key" "$asc_key_file"
  apps=$(xcrun altool --list-apps --apiKey "$ASC_KEY_ID" --apiIssuer "$ASC_ISSUER_ID" --output-format json 2>&1) \
    || bad "App Store Connect refused the API key (key id, issuer id and key text must come from one key with the App Manager role)"
  grep -q "$bundle_id" <<<"$apps" || bad "the key works, but App Store Connect has no app with the bundle id $bundle_id (owner step: New App)"
fi
if [ -n "$check" ]; then echo "ok: the key, certificate and profile fit each other and $bundle_id (profile \"$profile_name\")"; exit 0; fi

# The temporary keychain: random password, first in the search list for this run, deleted on exit
kpw=$(openssl rand -hex 24)
security create-keychain -p "$kpw" "$keychain"
security set-keychain-settings -lut 7200 "$keychain"
security unlock-keychain -p "$kpw" "$keychain"
security import "$p12" -P "$DIST_CERT_PASSWORD" -A -t cert -f pkcs12 -k "$keychain" >/dev/null
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$kpw" "$keychain" >/dev/null
security list-keychains -d user -s "$keychain" $searchlist
profile_dir="$HOME/Library/MobileDevice/Provisioning Profiles"; mkdir -p "$profile_dir"
profile_file="$profile_dir/$profile_uuid.mobileprovision"; cp "$prof" "$profile_file"

SF_IOS_TEAM=$APPLE_TEAM_ID SF_IOS_PROFILE=$profile_name scripts/ios-build.sh device --signed --build "$build" --out "$out" >/dev/null

# The export (App Store Connect distribution, signed by the profile) uploaded as it is written, authenticated by the
# API key (role App Manager: it can upload builds and nothing else).
cat > "$work/export.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>method</key><string>app-store-connect</string>
	<key>destination</key><string>upload</string>
	<key>signingStyle</key><string>manual</string>
	<key>signingCertificate</key><string>Apple Distribution</string>
	<key>teamID</key><string>${APPLE_TEAM_ID}</string>
	<key>provisioningProfiles</key><dict><key>${bundle_id}</key><string>${profile_name}</string></dict>
	<key>uploadSymbols</key><true/>
	<key>manageAppVersionAndBuildNumber</key><false/>
</dict>
</plist>
EOF
scripts/ios-testflight-export.sh "$out/SculptForge.xcarchive" "$work/export.plist" "$out/export" "$key"
version=$(sed -nE 's/^project\(SculptForge VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
echo "Uploaded SculptForge $version ($build) to App Store Connect."
# The group step: the same key (its file, never its text, is passed), the issuer id from the environment
sha=${GITHUB_SHA:-$(git rev-parse HEAD 2>/dev/null || echo unknown)}
python3 -I scripts/ios-testflight-group.py --key "$key" --build "$build" --version "$version" --sha "$sha"
