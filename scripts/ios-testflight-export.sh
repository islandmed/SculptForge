#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The TestFlight export + upload (scripts/ios-testflight.sh): xcodebuild -exportArchive, and a red result whenever it did not
# work. 12-07 run 47803135807 ended green after "** EXPORT FAILED **" (SDK too old) because the job piped the script into tee
# without pipefail: so this step fails on the exit code AND on the failure text, whatever xcodebuild's code was.
#   scripts/ios-testflight-export.sh ARCHIVE EXPORT_OPTIONS_PLIST EXPORT_DIR KEY_P8_FILE   (ASC_KEY_ID, ASC_ISSUER_ID in the environment)
set -uo pipefail
archive=$1 plist=$2 dir=$3 key=$4
log=$dir.log
mkdir -p "$(dirname "$log")"
xcodebuild -exportArchive -archivePath "$archive" -exportOptionsPlist "$plist" -exportPath "$dir" \
  -authenticationKeyPath "$key" -authenticationKeyID "$ASC_KEY_ID" -authenticationKeyIssuerID "$ASC_ISSUER_ID" -quiet >"$log" 2>&1
rc=$?
if [ $rc -ne 0 ] || grep -Eq 'EXPORT FAILED|Validation failed|error:' "$log"; then
  echo "TestFlight export/upload FAILED (xcodebuild exit $rc); its message:" >&2
  grep -Ev '^\s*$' "$log" | tail -25 | sed "s/${ASC_ISSUER_ID//\//\\/}/<issuer>/g; s/${ASC_KEY_ID//\//\\/}/<key id>/g" >&2
  exit 1
fi
echo "export and upload: xcodebuild reported no error"
