#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
# scripts/android-play-verify.sh: accepts a bundle signed with the pinned certificate; refuses an unsigned one, one signed with another
# key, and one signed twice. Throwaway keys, made here. Skipped (77) without a JDK.
set -euo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
bin=${JAVA_HOME:+$JAVA_HOME/bin/}
command -v "${bin}jarsigner" >/dev/null && command -v "${bin}keytool" >/dev/null || { echo "skip: no JDK"; exit 77; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
mkdir "$t/s" "$t/j"; cp "$here/scripts/android-play-verify.sh" "$t/s/"
echo x > "$t/j/x.txt"; (cd "$t/j" && "${bin}jar" cf ../u.jar x.txt) 2>/dev/null || { (cd "$t/j" && zip -qr ../u.jar x.txt); }
for k in a b; do
  SF_PW=testpass1 "${bin}keytool" -genkeypair -keystore "$t/$k.p12" -alias upload -keyalg RSA -keysize 2048 -validity 3 -dname "CN=$k" -storepass:env SF_PW >/dev/null 2>&1
done
sign() { SF_PW=testpass1 "${bin}jarsigner" -sigalg SHA256withRSA -digestalg SHA-256 -keystore "$t/$1.p12" -storepass:env SF_PW -signedjar "$2" "$3" upload >/dev/null 2>&1; }
sign a "$t/a.aab" "$t/u.jar"; sign b "$t/b.aab" "$t/u.jar"; sign b "$t/ab.aab" "$t/a.aab"
pin=$(SF_PW=testpass1 "${bin}keytool" -list -v -keystore "$t/a.p12" -storepass:env SF_PW | sed -En 's/^[[:space:]]*SHA256: *(.*)$/\1/p')
echo "$pin" > "$t/s/android-upload-cert.sha256"
v() { "$t/s/android-play-verify.sh" "$@" >/dev/null 2>&1; }
fail=0
v "$t/a.aab" || { echo "FAIL: the pinned key was refused"; fail=1; }
v "$t/u.jar" && { echo "FAIL: an unsigned bundle was accepted"; fail=1; }
v "$t/b.aab" && { echo "FAIL: another key was accepted"; fail=1; }
v "$t/ab.aab" && { echo "FAIL: a second signer was accepted"; fail=1; }
v "$t/a.aab" "$t/b.aab" && { echo "FAIL: one bad bundle among two passed"; fail=1; }
[ $fail -eq 0 ] && echo "android_play_verify: ok"
exit $fail
