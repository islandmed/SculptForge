#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/release.sh release_apk (ctest release_apk): Android APKs (arm64-v8a + x86_64 from the android.yml run of the tagged
# commit) are published only when SF_APK_PUBLISH=1 (default off: Android ships through Google Play only, owner 12-05); then they go
# onto the PRIVATE Insiders repository's release only, for a beta and for a stable release alike (the public release never gets an APK). The target is counted afterwards (both APKs +
# SHA256SUMS-android.txt, else loud). A missing or failed run (after one rerun), a missing artifact or a failing upload is a
# loud warning plus a marker (release.sh exits 1 at its end) and never stops the train; already uploaded: left alone.
# Stand-in gh and git repository in a sandbox.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
mkdir -p "$S/bin" "$S/work" "$S/rel"
cat > "$S/bin/gh" <<'SH'
#!/bin/sh
# gh run list ... | gh run view ID --json status|conclusion | gh run download ID -n NAME -D DIR
# gh release upload T -R repo --clobber FILES (records the file names as that release's assets) | gh release view T -R repo [--json assets]
echo "$*" >> "$GH_LOG"
repo=; for a in "$@"; do [ "$prev" = -R ] && repo=$(echo "$a" | tr / _); prev=$a; done
case "$1 $2" in
  "run list") case "$*" in
      *workflow_dispatch*) # (the verify_tag runs: "ID status conclusion", or just the ids when --json lacks status; a dispatch of ours adds run 8888, newest first)
          if [ -e "$GH_VDISPATCH" ] && [ -n "$GH_VNEW" ]; then case "$*" in *status*) echo "8888 completed $GH_VNEW" ;; *) echo 8888 ;; esac; fi
          [ -z "$GH_VROW" ] || case "$*" in *status*) echo "$GH_VROW" ;; *) echo "${GH_VROW%% *}" ;; esac ;;
      *) if [ -n "$GH_RUN" ]; then echo "$GH_RUN"; elif [ -e "$GH_DISPATCHED" ]; then echo "$GH_RUN_AFTER"; fi ;;
    esac ;;
  "workflow run") [ -z "$GH_NODISPATCH" ] || exit 1; touch "$GH_DISPATCHED"; case "$*" in *verify_tag=*) echo "$*" >> "$GH_VDISPATCH" ;; esac ;;
  "api repos/"*) # run facts: path, event, head_sha, head_branch (tab separated); 4242 = the tag's push run, 7777 = a verify_tag run
      case "$2" in */7777|*/8888) printf '%s\t%s\t%s\t%s\n' "${GH_VPATH:-.github/workflows/android.yml}" "${GH_VEVENT:-workflow_dispatch}" cafe "${GH_VBRANCH:-main}" ;;
        *) printf '%s\t%s\t%s\t%s\n' "${GH_PATH:-.github/workflows/android.yml}" "${GH_EVENT:-push}" "${GH_HEADSHA:-$GH_SHA}" "${GH_BRANCH:-v9.9.9-beta.3}" ;; esac ;;
  "run view") case "$*" in
      "run view 8888 "*"--json conclusion"*) echo "$GH_VNEW"; exit 0 ;; # (the verify run our dispatch made)
      *jobs*conclusion*) case "$*" in *Verify*) echo "${GH_VJOB-success}" ;; *) echo "${GH_SIGNJOB-success}" ;; esac ;;
      *jobs*) echo "${GH_WAITING:-0}" ;;
      *status*) if [ -n "$GH_WAITING" ]; then echo in_progress; else echo completed; fi ;;
      *) if [ -e "$GH_RERUN" ]; then echo success; else echo "$GH_CONC"; fi ;; esac ;;
  "run download")
    [ -z "$GH_NODL" ] || exit 1
    while [ $# -gt 0 ]; do [ "$1" = -n ] && name=$2; [ "$1" = -D ] && dir=$2; shift; done
    mkdir -p "$dir"
    mf() { # mf APKDIR OUT: the manifest of the APKs in APKDIR (+ GH_MAN's mutation), as android.yml's "Record what was verified" writes it
      h=$(sha256sum "$1/SculptForge-9.9.9-android-arm64-v8a-debug.apk" | cut -d' ' -f1)
      { for a in "$1"/*.apk; do printf '%s  %s\n' "$h" "$(basename "$a")"; done; echo "cert ${GH_CERT:-$PIN}"; } > "$2"
      case "$GH_MAN" in
        badhash) sed -i "1s/^[0-9a-f]\{64\}/$(printf '%064d' 0)/" "$2" ;;
        extralist) echo "$h  SculptForge-9.9.9-android-armeabi-debug.apk" >> "$2" ;;
        dupe) sed -n '1p' "$2" >> "$2" ;;
        junk) echo "echo pwned" >> "$2" ;;
        twocert) echo "cert $PIN" >> "$2" ;;
      esac
    }
    case "$name" in
      sculptforge-android-release) # (the signed artifact of the android-release-sign job)
        echo apk > "$dir/SculptForge-9.9.9-android-arm64-v8a-debug.apk"; echo apk > "$dir/SculptForge-9.9.9-android-x86_64-debug.apk"
        if [ -n "$GH_MAN" ] && [ "$GH_MAN" != none ]; then mf "$dir" "$dir/VERIFIED-SHA256SUMS"; fi
        [ "$GH_MAN" != missing ] || rm "$dir/SculptForge-9.9.9-android-x86_64-debug.apk" # (listed, not in the artifact)
        [ "$GH_MAN" != extra ] || echo apk > "$dir/SculptForge-9.9.9-android-armeabi-debug.apk" # (in the artifact, not listed)
        [ -z "$GH_APKBYTES" ] || echo "$GH_APKBYTES" > "$dir/SculptForge-9.9.9-android-x86_64-debug.apk" ;;
      sculptforge-android-verified-v9.9.9-beta.3) # (a verify_tag run's artifact: the manifest of the tag's APKs)
        [ -z "$GH_VNODL" ] || exit 1
        st=$dir.stage; mkdir -p "$st"; echo apk > "$st/SculptForge-9.9.9-android-arm64-v8a-debug.apk"; echo apk > "$st/SculptForge-9.9.9-android-x86_64-debug.apk"
        mf "$st" "$dir/VERIFIED-SHA256SUMS"; rm -rf "$st" ;;
      *) exit 1 ;;
    esac ;;
  "release upload")
    case "$GH_UPFAIL" in "") ;; all) exit 1 ;; *) [ "$repo" = "$GH_UPFAIL" ] && exit 1 ;; esac
    echo "$*" >> "$GH_UPLOADS"
    seen=; for a in "$@"; do
      if [ -n "$seen" ]; then [ -z "$GH_UPSHORT" ] || [ "$(basename "$a")" != SHA256SUMS-android.txt ] || continue; basename "$a" >> "$GH_REL/$repo"; fi
      if [ "$a" = --clobber ]; then seen=1; fi
    done ;;
  "release view") case "$*" in
      *--json*) cat "$GH_REL/$repo" 2>/dev/null || true ;;
      *) [ -n "$GH_IREL" ] || [ "$repo" != pri_insiders ] || exit 1 ;;
    esac ;;
  "release create") [ -z "$GH_CREATEFAIL" ] || exit 1; echo "$*" >> "$GH_CREATED"; : > "$GH_REL/pri_insiders" ;;
esac
SH
chmod +x "$S/bin/gh"
# the pin check: a stand-in that passes unless GH_BADKEY is set (scripts/android-verify.sh itself is tested at 7b)
printf '#!/bin/sh\n[ -z "$GH_BADKEY" ]\n' > "$S/verify"; chmod +x "$S/verify"; export SF_ANDROID_VERIFY=$S/verify
printf '#!/bin/sh\necho "$*" >> "$HERDR_LOG"\n' > "$S/bin/herdr"; chmod +x "$S/bin/herdr" # never the real sfmonitor
git init -q "$S/repo" && cd "$S/repo" && git -c user.name=t -c user.email=t@e commit -q --allow-empty -m beta && git tag v9.9.9-beta.3
export PATH=$S/bin:$PATH GH_LOG=$S/gh.log GH_UPLOADS=$S/uploads GH_CREATED=$S/created HERDR_LOG=$S/herdr.log GH_DISPATCHED=$S/dispatched GH_VDISPATCH=$S/vdispatch GH_RERUN=$S/rerun GH_REL=$S/rel SF_APK_POLLS=2 SF_APK_POLL_S=0 SF_APK_RUN_POLLS=2 SF_APK_RUN_S=0
REPO=pub/app INSIDERS_REPO=pri/insiders
V=9.9.9-beta.3 T=v9.9.9-beta.3 PRE=beta.3 RELEASE_REPO=pri/insiders
work=$S/work
sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
ok() { echo "ok: $*"; }
red() { echo "$*" >&2; }
resume() { echo "scripts/release.sh 9.9.9 --from $1 --yes"; }
gh_watch() { return 0; }
# shellcheck disable=SC1090
eval "$(sed -n '/^apk_missing()/,/^}/p;/^apk_lacks()/,/^}/p;/^apk_have_signer()/,/^}/p;/^apk_run_why()/,/^}/p;/^apk_manifest_why()/,/^}/p;/^apk_redispatch_verify()/,/^}/p;/^apk_verify_by_run()/,/^}/p;/^apk_publish_r2()/,/^}/p;/^release_apk()/,/^}/p' "$ROOT/scripts/release.sh")" # not source <(...): macOS bash 3.2 cannot
# curl stand-in for R2 (apk_publish_r2): reads the -K config like curl would (user/url/header lines), logs ARGV only to $CURL_LOG and the
# config to $CURL_CFG (so a test can prove the secret is in the config file and nowhere else), keeps "objects" in $S/r2.
cat > "$S/bin/curl" <<'SH'
#!/bin/sh
echo "$*" >> "$CURL_LOG"
cfg=; put=; head=; out=; mv=; ms=; cs=; prev=
for a in "$@"; do
  case "$prev" in -K) cfg=$a ;; -T) put=$a ;; -o) out=$a ;; -H) case "$a" in x-amz-meta-version:*) mv=${a#x-amz-meta-version: } ;; x-amz-meta-sha256:*) ms=${a#x-amz-meta-sha256: } ;; x-amz-checksum-sha256:*) cs=${a#x-amz-checksum-sha256: } ;; esac ;; esac
  [ "$a" = -I ] && head=1
  prev=$a
done
[ -z "$cfg" ] || cat "$cfg" >> "$CURL_CFG"
url=$(sed -n 's/^url = "\(.*\)"$/\1/p' "$cfg"); key=$(echo "$url" | sed 's|^https://[^/]*/||' | tr / _)
[ -z "$CURL_FAIL" ] || exit 22
if [ -n "$put" ]; then # (R2 refuses a body whose x-amz-checksum-sha256 is not its own)
  [ "$cs" = "$(python3 -c 'import sys,hashlib,base64;print(base64.b64encode(hashlib.sha256(open(sys.argv[1],"rb").read()).digest()).decode())' "$put")" ] || exit 22
  mkdir -p "$S_R2"; echo "$ms" > "$S_R2/$key.sum"; cp "$put" "$S_R2/$key"; echo "$mv" > "$S_R2/$key.ver"; echo "$url" >> "$S_R2/puts"; exit 0; fi
if [ -n "$head" ]; then
  [ -e "$S_R2/$key" ] || exit 22
  { echo "HTTP/2 200"; echo "Content-Length: ${CURL_LEN:-$(wc -c < "$S_R2/$key" | tr -d ' ')}"; echo "x-amz-meta-version: ${CURL_VER:-$(cat "$S_R2/$key.ver")}"; echo "x-amz-meta-sha256: ${CURL_SUM:-$(cat "$S_R2/$key.sum")}"; } > "$out"
fi
SH
chmod +x "$S/bin/curl"
export CURL_LOG=$S/curl.log CURL_CFG=$S/curl.cfg S_R2=$S/r2
SECRET=r2secretVALUEdoNOTleak0123456789abcdef
R2ENV=$S/r2.env
printf 'R2_ACCOUNT_ID=0123456789abcdef0123456789abcdef\nR2_ACCESS_KEY_ID=AKIDtest123\nR2_SECRET_ACCESS_KEY=%s\n' "$SECRET" > "$R2ENV"; chmod 600 "$R2ENV"
export SF_R2_ENV=$R2ENV
APKS='SculptForge-9.9.9-android-arm64-v8a-debug.apk
SculptForge-9.9.9-android-x86_64-debug.apk
SHA256SUMS-android.txt'
reset() {
    rm -rf "$work/apk" "$work/apk-missing" "$S/rerun" "$S/rerun.log" "$S/gh.log" "$S/uploads" "$S/created" "$S/herdr.log" "$S/dispatched" "$S/vdispatch" "$S/rel" "$S/r2" "$S/curl.log" "$S/curl.cfg"
    mkdir -p "$S/rel"; : > "$S/gh.log"; export CURL_FAIL= CURL_LEN= CURL_VER= CURL_SUM= SF_R2_ENV=$R2ENV
    printf 'SHA256SUMS.txt\nSculptForge-9.9.9-linux.tar.gz\n' > "$work/assets"
    export GH_RUN=4242 GH_CONC=success GH_NODL= GH_UPFAIL= GH_UPSHORT= GH_IREL= GH_CREATEFAIL= GH_RUN_AFTER= GH_NODISPATCH= GH_WAITING= GH_BADKEY=
    export GH_VNEW= GH_MAN= GH_VROW= GH_VNODL= GH_CERT= GH_PATH= GH_EVENT= GH_HEADSHA= GH_BRANCH= GH_VPATH= GH_VEVENT= GH_VBRANCH= GH_APKBYTES=; unset GH_SIGNJOB GH_VJOB; export GH_SIGNJOB GH_VJOB # (unset = the stand-in's default "success"; exported so a bare assignment reaches it)
}
stable() { V=9.9.9 T=v9.9.9-beta.3 PRE= RELEASE_REPO=pub/app; }
beta() { V=9.9.9-beta.3 T=v9.9.9-beta.3 PRE=beta.3 RELEASE_REPO=pri/insiders; }
has() { grep -qx "$2" "$S/rel/$1" 2>/dev/null; }
complete() { has "$1" SculptForge-9.9.9-android-arm64-v8a-debug.apk && has "$1" SculptForge-9.9.9-android-x86_64-debug.apk && has "$1" SHA256SUMS-android.txt; }

# 0. the switch is OFF unless SF_APK_PUBLISH=1: no gh call at all, no marker, no post, success (owner 12-05: Android is Google Play only)
reset; stable; out=$(SF_APK_PUBLISH= release_apk 2>&1) || fail "off: failed: $out"
[ ! -s "$S/gh.log" ] && [ ! -e "$S/uploads" ] && [ ! -e "$S/created" ] && [ ! -s "$work/apk-missing" ] || fail "off: gh was called or something was uploaded/marked: $(cat "$S/gh.log")"
grep -q 'skipped' <<<"$out" || fail "off: no line saying so: $out"
reset; beta; out=$(SF_APK_PUBLISH=0 release_apk 2>&1) || fail "off (beta): $out"
[ ! -s "$S/gh.log" ] || fail "off (beta): gh was called"
# (everything below runs with the switch on)
export SF_APK_PUBLISH=1
# 1. the beta: both APKs and their sums, to the private repository only
reset; out=$(release_apk 2>&1) || fail "failed: $out"
[ -s "$S/uploads" ] || fail "nothing uploaded: $out"
grep -q -- '-R pri/insiders' "$S/uploads" || fail "not to the Insiders repository: $(cat "$S/uploads")"
grep -q 'arm64-v8a' "$S/uploads" && grep -q 'x86_64' "$S/uploads" && grep -q 'SHA256SUMS-android.txt' "$S/uploads" || fail "files: $(cat "$S/uploads")"
if grep -q 'pub/app' "$S/uploads"; then fail "a beta touched the public repository"; fi
grep -qF 'android.yml' "$S/gh.log" || fail "did not look for the android.yml run"
complete pri_insiders || fail "beta: Insiders release incomplete: $(cat "$S/rel/pri_insiders")"
grep -q 'SculptForge-9.9.9-android-arm64-v8a-debug.apk$' "$work/apk/SHA256SUMS-android.txt" || fail "sums: $(cat "$work/apk/SHA256SUMS-android.txt")"

# 2. a beta that publishes to the public repository: nothing, no gh call at all
reset; RELEASE_REPO=pub/app; release_apk >/dev/null || fail "failed for the public repository"; beta
[ ! -s "$S/gh.log" ] || fail "gh called for a beta on the public repository"
# 2b. a stable release (Android is members-only from 0.15.7, owner 12-05): the APKs and sums land on its own release on the Insiders
# repository (made when missing) and NEVER on the public release, and sfmonitor is asked to post in #members with the insiders link
reset; stable; out=$(release_apk 2>&1) || fail "failed for a stable release: $out"
grep -q -- '-R pri/insiders --title SculptForge 9.9.9 for Android (members)' "$S/created" || fail "no members' release made: $(cat "$S/created" 2>/dev/null)"
complete pri_insiders || fail "stable: insiders: $(cat "$S/rel/pri_insiders" 2>/dev/null)"
[ ! -e "$S/rel/pub_app" ] && ! grep -q 'pub/app' "$S/uploads" || fail "stable: an APK went to the public release: $(cat "$S/uploads")"
[ ! -s "$work/apk-missing" ] || fail "stable: marker after a clean upload: $(cat "$work/apk-missing")"
for _ in $(seq 1 100); do grep -q 'sfmonitor post in #members' "$S/herdr.log" 2>/dev/null && break; sleep 0.1; done # (the post is a background job of the command substitution: wait cannot see it)
grep -q 'sfmonitor post in #members: SculptForge 9.9.9 for Android is up for members: https://github.com/pri/insiders/releases/tag/v9.9.9-beta.3; arm64-v8a for phones and tablets; its SHA-256: ' "$S/herdr.log" || fail "no #members post with the insiders link: $(cat "$S/herdr.log" 2>/dev/null)"
if grep -q 'free for everyone\|pub/app' "$S/herdr.log"; then fail "the #members post names the public release: $(cat "$S/herdr.log")"; fi
grep -qE "its SHA-256: $(sha256sum "$work/apk/release/SculptForge-9.9.9-android-arm64-v8a-debug.apk" | cut -d' ' -f1)$" "$S/herdr.log" || fail "the #members post lacks the APK's SHA-256: $(cat "$S/herdr.log")"
# 2b'. SF_SKIP_APK=1 (the merger's 0.15.7 switch) forces it off even with SF_APK_PUBLISH=1: nothing is looked up, made or uploaded anywhere, no #members post
reset; stable; out=$(SF_SKIP_APK=1 release_apk 2>&1) || fail "SF_SKIP_APK failed: $out"
[ ! -s "$S/gh.log" ] && [ ! -e "$S/uploads" ] && [ ! -e "$S/created" ] || fail "SF_SKIP_APK still called gh: $(cat "$S/gh.log" 2>/dev/null)"
sleep 0.5; [ ! -s "$S/herdr.log" ] || fail "SF_SKIP_APK asked for a post: $(cat "$S/herdr.log")"
grep -q 'skipped' <<<"$out" || fail "SF_SKIP_APK: no skip line: $out"
# 2c. the members' release has the APKs already: left alone (no run lookup, no upload, no post)
reset; stable; GH_IREL=1; printf '%s\n' "$APKS" > "$S/rel/pri_insiders"
out=$(release_apk 2>&1) || fail "failed: $out"
[ ! -e "$S/created" ] && [ ! -e "$S/uploads" ] && ! grep -q 'run list' "$S/gh.log" || fail "stable: re-made or re-uploaded though it has them"
# 2d. creating the members' release fails: loud, marked, and the public release still gets nothing
reset; stable; GH_CREATEFAIL=1; out=$(release_apk 2>&1) || fail "a failed create failed the release: $out"
grep -q WARNING <<<"$out" && [ -s "$work/apk-missing" ] || fail "stable create failure: $out"
[ ! -e "$S/rel/pub_app" ] || fail "public release filled after a members' create failure"
# 2e. the upload to the members' release fails: loud, marked, the count names it; still nothing on the public release
reset; stable; GH_UPFAIL=pri_insiders; out=$(release_apk 2>&1) || fail "failed when the members' upload failed: $out"
! complete pri_insiders && [ ! -e "$S/rel/pub_app" ] || fail "members' upload failure: wrong state"
grep -q 'WARNING.*pri/insiders' <<<"$out" && grep -q 'pri/insiders' "$work/apk-missing" || fail "no loud warning for the members' release: $out"
# 2f. the count: an upload that worked but left the release short (no SHA256SUMS-android.txt on it) is caught by name
reset; stable; GH_UPSHORT=1; out=$(release_apk 2>&1) || fail "failed with a short release: $out"
grep -q 'pri/insiders is missing SHA256SUMS-android.txt' <<<"$out" || fail "count did not name the short release: $out"
[ -s "$work/apk-missing" ] || fail "short release: no marker"
beta

# 3. no run for the commit: android.yml is started on the tag and its APKs land (0.13.1 shipped an empty members' release)
reset; GH_RUN= GH_RUN_AFTER=5151; out=$(release_apk 2>&1) || fail "failed without a run: $out"
grep -q 'workflow run android.yml -R pub/app --ref v9.9.9-beta.3' "$S/gh.log" || fail "android.yml not started: $(cat "$S/gh.log")"
grep -q -- '-R pri/insiders' "$S/uploads" || fail "no APKs after starting the run: $out"
# 3b. no run appears even after starting one (or the start fails): a warning, no upload, success
reset; GH_RUN=; out=$(release_apk 2>&1) || fail "failed when no run appeared"
grep -q WARNING <<<"$out" || fail "no warning without a run: $out"
[ ! -e "$S/uploads" ] || fail "uploaded without a run"
reset; GH_RUN= GH_NODISPATCH=1; out=$(release_apk 2>&1) || fail "failed when the start failed"
grep -q WARNING <<<"$out" && [ ! -e "$S/uploads" ] || fail "start failure: $out"

# 4. the run failed (no infra_retry here): a loud warning, the marker release.sh turns into an exit code, no upload
reset; GH_CONC=failure; out=$(release_apk 2>&1) || fail "failed with a red run"
grep -q WARNING <<<"$out" || fail "no warning for a red run"
[ -s "$work/apk-missing" ] || fail "a red run left no apk-missing marker"
grep -q 'until: scripts/release.sh 9.9.9 --only release --yes' <<<"$out" && ! grep -q 'until: [^)]*--from release' <<<"$out" || fail "the warning must name --only release (--from re-runs the site/feed steps): $out"
[ ! -e "$S/uploads" ] || fail "uploaded from a red run"
# 4b. a red run gets one rerun of its failed jobs (0.14.1, 0.14.2: Maven Central 429): when the rerun is green the APKs land, no marker
infra_retry() { echo "$1" >> "$S/rerun.log"; [ -z "$RERUN_FIXES" ] || touch "$S/rerun"; }
reset; GH_CONC=failure; RERUN_FIXES=1; out=$(release_apk 2>&1) || fail "failed with a red run that a rerun fixes: $out"
[ "$(cat "$S/rerun.log")" = 4242 ] || fail "the red run was not rerun once: $(cat "$S/rerun.log" 2>/dev/null)"
[ -s "$S/uploads" ] && [ ! -s "$work/apk-missing" ] || fail "rerun green: no upload or a marker: $out"
# 4c. still red after the rerun: loud, marked, no upload (the train exits 1 at its end)
reset; GH_CONC=failure; RERUN_FIXES=; out=$(release_apk 2>&1) || fail "failed with a red run after its rerun"
grep -q 'WARNING.*after its rerun' <<<"$out" && [ -s "$work/apk-missing" ] && [ ! -e "$S/uploads" ] || fail "red after rerun: $out"
# 4d. a cancelled run is never rerun
reset; GH_CONC=cancelled; RERUN_FIXES=1; out=$(release_apk 2>&1) || fail "failed with a cancelled run"
[ ! -e "$S/rerun.log" ] && [ -s "$work/apk-missing" ] || fail "cancelled run: $out"
unset -f infra_retry

# 4e. the signing job waits for the owner's approval: loud, marked, says so; no upload, no hang
reset; GH_WAITING=1; out=$(release_apk 2>&1) || fail "failed while waiting for the approval: $out"
grep -q 'WARNING.*approval' <<<"$out" || fail "no approval warning: $out"
[ -s "$work/apk-missing" ] && [ ! -e "$S/uploads" ] || fail "approval wait: marker/upload wrong"
# 4f. the APKs are not signed with our key: nothing is uploaded, loud, marked
reset; GH_BADKEY=1; out=$(release_apk 2>&1) || fail "a wrong key failed the whole release: $out"
grep -q 'REFUSED.*not signed with the SculptForge Android key' <<<"$out" || fail "no refusal for a wrong key: $out"
[ -s "$work/apk-missing" ] && [ ! -e "$S/uploads" ] || fail "uploaded APKs signed with another key"

# 5. artifacts expired: warning, no upload
reset; GH_NODL=1; out=$(release_apk 2>&1) || fail "failed with expired artifacts"
grep -q WARNING <<<"$out" || fail "no warning for missing artifacts"
[ ! -e "$S/uploads" ] || fail "uploaded without any file"

# 6. the upload fails: warning, still success
reset; GH_UPFAIL=all; out=$(release_apk 2>&1) || fail "failed when the upload failed"
grep -q 'WARNING.*upload' <<<"$out" || fail "no warning for a failed upload: $out"

# 7. already there: left alone
reset; printf '%s\n' "$APKS" > "$S/rel/pri_insiders"
release_apk >/dev/null || fail "failed when already uploaded"
[ ! -e "$S/uploads" ] && ! grep -q 'run list' "$S/gh.log" || fail "looked again though the APKs are on the release"

# 7b. scripts/android-verify.sh against a stand-in apksigner. The lines are apksigner 37.0.0's real output, copied from the dry run
#     of the signing job with a throwaway key (11-29, run 46320285964; the digest is swapped for the pin): our APKs are v3-only and print
#     "V3.0 Signer: certificate ...", never "Signer #1". Our certificate passes in each format; another one, an extra signer in any
#     block (made by repeating the real line: apksigner would not sign two keys without a lineage there), an unsigned APK, a format
#     without a digest line and no apksigner do not.
cat > "$S/apksigner" <<'SH'
#!/bin/sh
[ "$1" = verify ] && [ "$2" = --print-certs ] || exit 9
OTHER=$(printf 'ab%.0s' $(seq 1 32))
v3() { echo "V3.0 Signer: certificate DN: CN=throwaway dry run"; echo "V3.0 Signer: certificate SHA-256 digest: $1"
       echo "V3.0 Signer: certificate SHA-1 digest: dd641047b417a47a9211631410e77df8f03bf8f8"
       echo "V3.0 Signer: certificate MD5 digest: 551c4f583462153f800be4a4e26c9725"; }
case "${3##*/}" in # (the file name only: a temp folder named ...v2... must not pick the v2 case, 11-30 runner)
  *unsigned*) echo "DOES NOT VERIFY" >&2; echo "ERROR: Missing META-INF/MANIFEST.MF" >&2; exit 1 ;;
  *other*) v3 "$OTHER" ;;
  *two*) v3 "$PIN"; v3 "$OTHER" ;;
  *dupe*) v3 "$PIN"; v3 "$PIN" ;;
  *v2*) echo "V2 Signer: certificate DN: CN=throwaway old"; echo "V2 Signer: certificate SHA-256 digest: $PIN" ;;
  *v1*) echo "Signer #1 certificate DN: CN=old"; echo "Signer #1 certificate SHA-256 digest: $PIN" ;;
  *nocert*) echo "Verifies" ;;
  *) v3 "$PIN" ;;
esac
SH
chmod +x "$S/apksigner"
export PIN; PIN=$(tr -d ' :\n' < "$ROOT/scripts/android-cert.sha256" | tr 'A-F' 'a-f')
[ "${#PIN}" -eq 64 ] || fail "scripts/android-cert.sha256 is not a SHA-256"
: > "$S/ours.apk"; : > "$S/v1.apk"; : > "$S/v2.apk"; : > "$S/nocert.apk"; : > "$S/dupe.apk"; : > "$S/other.apk"; : > "$S/two.apk"; : > "$S/unsigned.apk"
v() { APKSIGNER=$S/apksigner "$ROOT/scripts/android-verify.sh" "$@" 2>&1; }
v "$S/ours.apk" >/dev/null || fail "our key was refused (v3 format)"
v "$S/v2.apk" "$S/v1.apk" "$S/dupe.apk" >/dev/null || fail "our key was refused in the v2 / v1 / repeated-block format"
v "$S/nocert.apk" >/dev/null && fail "an APK without a digest line passed"
v "$S/ours.apk" "$S/other.apk" >/dev/null && fail "another key passed"
v "$S/two.apk" >/dev/null && fail "an extra signer passed"
v "$S/unsigned.apk" >/dev/null && fail "an unsigned APK passed"
(PATH=/usr/bin:/bin ANDROID_HOME= APKSIGNER= "$ROOT/scripts/android-verify.sh" "$S/ours.apk" >/dev/null 2>&1) && fail "passed without apksigner"
{ v "$S/other.apk" || true; } | grep -q "NOT signed with the SculptForge Android key" || fail "no clear message on a mismatch"
{ v "$S/two.apk" || true; } | grep -q "NOT signed with the SculptForge Android key" || fail "no clear message on a second signer"

# 7c. no apksigner on this machine (the laptop has no Java): the signing job's VERIFIED-SHA256SUMS stands in, checked byte for byte.
#     First the lookup itself: $SF_ANDROID_VERIFY, $APKSIGNER, the newest build-tools under $ANDROID_HOME, PATH.
mkdir -p "$S/sdk/build-tools/33.0.0" "$S/sdk/build-tools/34.0.0" "$S/sdk2/build-tools/34.0.0" "$S/pathdir"
cp "$S/apksigner" "$S/sdk/build-tools/34.0.0/apksigner"; cp "$S/apksigner" "$S/pathdir/apksigner"
SAFE=$S/bin:/usr/bin:/bin
( unset SF_ANDROID_VERIFY APKSIGNER ANDROID_HOME; PATH=$S/nobin; apk_have_signer ) && fail "an apksigner was found with nothing set"
( unset SF_ANDROID_VERIFY ANDROID_HOME; PATH=$SAFE; APKSIGNER=$S/apksigner apk_have_signer ) || fail "APKSIGNER not used"
( unset SF_ANDROID_VERIFY APKSIGNER; PATH=$SAFE; ANDROID_HOME=$S/sdk apk_have_signer ) || fail "ANDROID_HOME build-tools not used"
mkdir -p "$S/lsonly"; for t in ls sort tail; do ln -sf "$(command -v $t)" "$S/lsonly/$t"; done
( unset SF_ANDROID_VERIFY APKSIGNER; PATH=$S/lsonly; ANDROID_HOME=$S/sdk2 apk_have_signer ) && fail "an empty build-tools dir counted as an apksigner"
( unset SF_ANDROID_VERIFY APKSIGNER ANDROID_HOME; PATH=$S/pathdir:$SAFE; apk_have_signer ) || fail "an apksigner on PATH not used"
# the tag's commit carries the pin (release.sh reads it from the tag), and the run facts name that commit
mkdir -p scripts && cp "$ROOT/scripts/android-cert.sha256" scripts/ && git add scripts && git -c user.name=t -c user.email=t@e commit -q -m pin && git tag -f v9.9.9-beta.3 >/dev/null
export GH_SHA; GH_SHA=$(git rev-parse 'v9.9.9-beta.3^{commit}')
OTHERCERT=$(printf 'cd%.0s' $(seq 1 32))
APKFILES='SculptForge-9.9.9-android-arm64-v8a-debug.apk'
# with an apksigner the strong check runs and a bad manifest is not even read
reset; GH_MAN=badhash; out=$(release_apk 2>&1) || fail "failed with an apksigner: $out"
grep -q 'verified locally with apksigner' <<<"$out" && complete pri_insiders || fail "apksigner path: $out"
# (the stand-in apk_have_signer says "none" from here on)
apk_have_signer() { return 1; }
refused() { # refused "why" [more why]: a loud REFUSED naming the reason, the marker, nothing uploaded, nothing on the release
    grep -q "REFUSED.*$1" <<<"$out" || fail "$2: no REFUSED/$1: $out"
    [ -s "$work/apk-missing" ] && [ ! -e "$S/uploads" ] && [ ! -s "$S/rel/pri_insiders" ] || fail "$2: marker/upload wrong"
}
# 1. OK: the run is android.yml's push run of the tag's commit and tag, the Sign job succeeded, the manifest matches
reset; GH_MAN=ok; out=$(release_apk 2>&1) || fail "manifest OK failed: $out"
grep -q "verified by run 4242's signing job" <<<"$out" || fail "manifest OK: no path message: $out"
[ ! -s "$work/apk-missing" ] && complete pri_insiders || fail "manifest OK: not uploaded: $out"
grep -q 'api repos/pub/app/actions/runs/4242' "$S/gh.log" || fail "manifest OK: run facts not read"
# 2. the checks, one by one
reset; GH_MAN=badhash; out=$(release_apk 2>&1) || fail "$out"; refused 'does not match its checksum' "hash mismatch"
reset; GH_MAN=extra; out=$(release_apk 2>&1) || fail "$out"; refused 'unlisted: SculptForge-9.9.9-android-armeabi-debug.apk' "extra APK"
reset; GH_MAN=missing; out=$(release_apk 2>&1) || fail "$out"; refused 'missing: SculptForge-9.9.9-android-x86_64-debug.apk' "listed APK missing"
reset; GH_MAN=extralist; out=$(release_apk 2>&1) || fail "$out"; refused 'missing: SculptForge-9.9.9-android-armeabi-debug.apk' "manifest lists a third APK"
reset; GH_MAN=ok GH_CERT=$OTHERCERT; out=$(release_apk 2>&1) || fail "$out"; refused 'not the pin' "cert line differs"
reset; GH_MAN=twocert; out=$(release_apk 2>&1) || fail "$out"; refused 'exactly one cert line' "two cert lines"
reset; GH_MAN=dupe; out=$(release_apk 2>&1) || fail "$out"; refused 'not the listed ones' "a repeated line"
reset; GH_MAN=junk; out=$(release_apk 2>&1) || fail "$out"; refused 'neither a checksum nor the cert' "a foreign line"
reset; GH_MAN=ok GH_SIGNJOB=failure; out=$(release_apk 2>&1) || fail "$out"; refused 'job "Sign the release APKs" of run 4242 is "failure"' "Sign job red"
reset; GH_MAN=ok GH_SIGNJOB=skipped; out=$(release_apk 2>&1) || fail "$out"; refused 'is "skipped"' "Sign job skipped"
reset; GH_MAN=ok GH_SIGNJOB=; out=$(release_apk 2>&1) || fail "$out"; refused 'is "missing"' "no Sign job"
reset; GH_MAN=ok GH_HEADSHA=deadbeefdeadbeef; out=$(release_apk 2>&1) || fail "$out"; refused 'is of commit deadbeef' "headSha differs"
reset; GH_MAN=ok GH_BRANCH=main; out=$(release_apk 2>&1) || fail "$out"; refused 'is of "main", not "v9.9.9-beta.3"' "headBranch differs"
reset; GH_MAN=ok GH_EVENT=workflow_dispatch; out=$(release_apk 2>&1) || fail "$out"; refused 'not "push"' "event differs"
reset; GH_MAN=ok GH_PATH=.github/workflows/t0.yml; out=$(release_apk 2>&1) || fail "$out"; refused 'not .github/workflows/android.yml' "another workflow"
reset; GH_MAN=ok GH_PATH='.github/workflows/android.yml@refs/tags/v9.9.9-beta.3'; out=$(release_apk 2>&1) || fail "$out (a ref suffix on the path)"
complete pri_insiders || fail "path with a ref suffix was refused"
# 3. a tag from before the manifest: no manifest in the artifact. No verify run: one is started (workflow_dispatch on main, verify_tag), nothing uploaded
reset; GH_MAN=none; out=$(release_apk 2>&1) || fail "$out"; refused 'built before VERIFIED-SHA256SUMS' "no manifest"
grep -q -- 'workflow run android.yml -R pub/app --ref main -f verify_tag=v9.9.9-beta.3' "$S/vdispatch" || fail "verify run not started: $(cat "$S/vdispatch" 2>/dev/null)"
reset; GH_MAN=none GH_NODISPATCH=1; out=$(release_apk 2>&1) || fail "$out"; refused 'gh workflow run android.yml -R pub/app --ref main -f verify_tag=v9.9.9-beta.3' "verify run not startable"
# 3b. a finished, green verify run of that tag: its manifest is accepted under the same checks (the Verify job, main, workflow_dispatch)
reset; GH_MAN=none GH_VROW="7777 completed success"; out=$(release_apk 2>&1) || fail "verify run OK failed: $out"
grep -q "verified by run 7777's signing job" <<<"$out" && complete pri_insiders || fail "verify run OK: $out"
[ ! -e "$S/vdispatch" ] || fail "started another verify run though one is green"
reset; GH_MAN=none GH_VROW="7777 completed failure"; out=$(release_apk 2>&1) || fail "$out"; refused 'did not succeed' "verify run red"
reset; GH_MAN=none GH_VROW="7777 in_progress "; out=$(release_apk 2>&1) || fail "$out"; refused 'still going' "verify run running"
[ ! -e "$S/vdispatch" ] || fail "started a second verify run while one is going"
reset; GH_MAN=none GH_VROW="7777 completed success" GH_VJOB=failure; out=$(release_apk 2>&1) || fail "$out"; refused 'job "Verify the tag.s signed APKs" of run 7777 is "failure"' "verify job red"
reset; GH_MAN=none GH_VROW="7777 completed success" GH_VBRANCH=feat/x; out=$(release_apk 2>&1) || fail "$out"; refused 'is of "feat/x", not "main"' "verify run not on main"
reset; GH_MAN=none GH_VROW="7777 completed success" GH_VEVENT=push; out=$(release_apk 2>&1) || fail "$out"; refused 'not "workflow_dispatch"' "verify run is a push"
reset; GH_MAN=none GH_VROW="7777 completed success" GH_VPATH=.github/workflows/t0.yml; out=$(release_apk 2>&1) || fail "$out"; refused 'not .github/workflows/android.yml' "verify run of another workflow"
reset; GH_MAN=none GH_VROW="7777 completed success" GH_VNODL=1; out=$(release_apk 2>&1) || fail "$out"; refused 'no VERIFIED-SHA256SUMS from the verify run 7777' "verify artifact gone"
reset; GH_MAN=none GH_VROW="7777 completed success" GH_CERT=$OTHERCERT; out=$(release_apk 2>&1) || fail "$out"; refused 'not the pin' "verify manifest cert differs"
reset; GH_MAN=none GH_VROW="7777 completed success" GH_APKBYTES=changed; out=$(release_apk 2>&1) || fail "$out"; refused 'does not match its checksum' "tag APKs are not the ones the verify run saw"
# 3b'. the latest verify run was CANCELLED or timed out (0.15.0 / 0.14.8, 11-30): one new verify_tag is dispatched, waited on, and its
#      manifest accepted under the same checks; a failed new run, or one that never appears, refuses with the run URL
for c in cancelled timed_out; do
    reset; GH_MAN=none GH_VROW="7777 completed $c" GH_VNEW=success; out=$(release_apk 2>&1) || fail "$c verify: $out"
    [ "$(wc -l < "$S/vdispatch")" = 1 ] && grep -q -- '-f verify_tag=v9.9.9-beta.3' "$S/vdispatch" || fail "$c verify: not exactly one new verify_tag: $(cat "$S/vdispatch" 2>/dev/null)"
    grep -q "verified by run 8888's signing job" <<<"$out" && complete pri_insiders && [ ! -s "$work/apk-missing" ] || fail "$c verify: the new run's manifest was not used: $out"
done
reset; GH_MAN=none GH_VROW="7777 completed cancelled" GH_VNEW=cancelled; out=$(release_apk 2>&1) || fail "$out"
[ "$(wc -l < "$S/vdispatch")" = 1 ] || fail "a second re-dispatch after a cancelled new run"
refused 'new verify run 8888 of v9.9.9-beta.3 is "cancelled" (https://github.com/pub/app/actions/runs/8888)' "new verify run cancelled too"
reset; GH_MAN=none GH_VROW="7777 completed cancelled" GH_VNEW=failure; out=$(release_apk 2>&1) || fail "$out"; refused 'is "failure" (https://github.com/pub/app/actions/runs/8888)' "new verify run red"
reset; GH_MAN=none GH_VROW="7777 completed cancelled" GH_VNEW= ; out=$(release_apk 2>&1) || fail "$out"; refused 'did not appear' "new verify run never listed"
reset; GH_MAN=none GH_VROW="7777 completed cancelled" GH_VNEW=success GH_NODISPATCH=1; out=$(release_apk 2>&1) || fail "$out"; refused 'could not be started' "re-dispatch refused by gh"
reset; GH_MAN=none GH_VROW="7777 completed cancelled" GH_VNEW=success GH_VJOB=failure; out=$(release_apk 2>&1) || fail "$out"; refused 'job "Verify the tag.s signed APKs" of run 8888 is "failure"' "new verify job red"
# a FAILED verify run is never re-dispatched: refused with its URL (a bad signature or certificate is for a person to read)
reset; GH_MAN=none GH_VROW="7777 completed failure" GH_VNEW=success; out=$(release_apk 2>&1) || fail "$out"; refused 'https://github.com/pub/app/actions/runs/7777' "failed verify run: URL"
[ ! -e "$S/vdispatch" ] || fail "a failed verify run was re-dispatched: $(cat "$S/vdispatch")"
# 3c. the verify run does not excuse the tag run: its own checks still apply
reset; GH_MAN=none GH_VROW="7777 completed success" GH_SIGNJOB=failure; out=$(release_apk 2>&1) || fail "$out"; refused 'job "Sign the release APKs" of run 4242' "verify run but Sign job red"
# 4. a stable release needs the same: both releases stay empty on a refusal
reset; stable; GH_MAN=badhash; out=$(release_apk 2>&1) || fail "$out"
[ -s "$work/apk-missing" ] && [ ! -e "$S/uploads" ] && [ ! -s "$S/rel/pub_app" ] || fail "stable: a refused manifest uploaded something"
beta
unset -f apk_have_signer
eval "$(sed -n '/^apk_have_signer()/,/^}/p' "$ROOT/scripts/release.sh")"

# 10. SF_APK_PUBLISH: the verified arm64 members' APK also goes to the member service's R2 bucket (stable only; SF_SKIP_APK wins)
R2KEY=0123456789abcdef0123456789abcdef.r2.cloudflarestorage.com/sculptforge-member-apk/android/SculptForge-android-arm64-v8a.apk
r2_clean() { # no secret in argv, output or the release log; the config file is gone
    ! grep -rqF "$SECRET" "$S/curl.log" "$S/gh.log" 2>/dev/null && ! grep -qF "$SECRET" <<<"$1" && [ -z "$(ls "$work" | grep '^r2')" ]
}
# 10a. switch off (the default): curl is never called
reset; stable; out=$(SF_APK_PUBLISH=0 release_apk 2>&1) || fail "10a: $out"
[ ! -e "$S/curl.log" ] || [ ! -s "$S/curl.log" ] || fail "10a: curl called with SF_APK_PUBLISH=0: $(cat "$S/curl.log")"
# 10b. on: one PUT of the arm64 APK to the right key with the version header, read back, the secret only in the config file
reset; stable; export SF_APK_PUBLISH=1; out=$(release_apk 2>&1) || fail "10b: $out"; 
[ "$(wc -l < "$S/r2/puts")" = 1 ] && grep -qx "https://$R2KEY" "$S/r2/puts" || fail "10b: puts: $(cat "$S/r2/puts" 2>/dev/null)"
grep -q -- '-H x-amz-meta-version: 9.9.9 ' "$S/curl.log" || fail "10b: no version header: $(cat "$S/curl.log")"
grep -q -- '-T .*android-arm64-v8a-debug.apk' "$S/curl.log" || fail "10b: not the arm64 APK: $(cat "$S/curl.log")"
want=$(sha256sum "$(find "$work/apk" -name '*arm64-v8a*.apk' | head -1)" | cut -d' ' -f1)
[ "$(cat "$S/r2/sculptforge-member-apk_android_SculptForge-android-arm64-v8a.apk.sum")" = "$want" ] || fail "10b: no x-amz-meta-sha256 of the APK"
grep -q -- "-H x-amz-checksum-sha256: $(python3 -c 'import sys,base64;print(base64.b64encode(bytes.fromhex(sys.argv[1])).decode())' "$want") " "$S/curl.log" || fail "10b: no x-amz-checksum-sha256: $(cat "$S/curl.log")"
grep -q -- ' -I ' "$S/curl.log" || fail "10b: no HEAD after the PUT"
grep -qF "$SECRET" "$S/curl.cfg" && grep -q 'aws:amz:auto:s3' "$S/curl.cfg" || fail "10b: the config file lacks the key or the signing scheme"
r2_clean "$out" || fail "10b: the secret leaked or a temp file is left: $out"
grep -q 'the members. APK is in R2' <<<"$out" && [ ! -s "$work/apk-missing" ] || fail "10b: not clean: $out $(cat "$work/apk-missing" 2>/dev/null)"
[ "$(ls "$S/r2" | grep -v '\.ver$\|\.sum$\|^puts$')" = sculptforge-member-apk_android_SculptForge-android-arm64-v8a.apk ] || fail "10b: object names: $(ls "$S/r2")"
cmp -s "$S/r2/sculptforge-member-apk_android_SculptForge-android-arm64-v8a.apk" "$(find "$work/apk" -name '*arm64-v8a*.apk' | head -1)" || fail "10b: the object is not the APK"
[ "$(cat "$S/r2/sculptforge-member-apk_android_SculptForge-android-arm64-v8a.apk.ver")" = 9.9.9 ] || fail "10b: version metadata"
# 10c. SF_SKIP_APK wins over it; a beta never publishes to the members' bucket
reset; stable; export SF_APK_PUBLISH=1; out=$(SF_SKIP_APK=1 release_apk 2>&1) || fail "10c: $out"
[ ! -s "$S/curl.log" ] || fail "10c: SF_SKIP_APK still called curl"
reset; beta; export SF_APK_PUBLISH=1; out=$(release_apk 2>&1) || fail "10c beta: $out"
[ ! -s "$S/curl.log" ] || fail "10c: a beta called curl"
# 10d. the credentials file is missing: a loud warning + marker, the GitHub uploads are done, the train goes on
reset; stable; export SF_APK_PUBLISH=1 SF_R2_ENV=$S/none.env; out=$(release_apk 2>&1) || fail "10d stopped: $out"
grep -q 'WARNING' <<<"$out" && grep -q 'r2-member-apk\|none.env' "$work/apk-missing" || fail "10d: no warning or marker: $out"
complete pri_insiders || fail "10d: the GitHub release was held back"
[ ! -s "$S/curl.log" ] || fail "10d: curl called without credentials"
# 10e. a failed PUT: the same
reset; stable; export SF_APK_PUBLISH=1 CURL_FAIL=1; out=$(release_apk 2>&1) || fail "10e stopped: $out"
grep -q 'WARNING' <<<"$out" && grep -q 'PUT failed' "$work/apk-missing" || fail "10e: no warning or marker: $out"
r2_clean "$out" || fail "10e: the secret leaked or a temp file is left"
# 10f. the object reads back wrong (size, then version): the same
for bad in "CURL_LEN=1" "CURL_VER=0.0.1" "CURL_SUM=$(printf '%064d' 0)"; do
    reset; stable; export SF_APK_PUBLISH=1 "$bad"; out=$(release_apk 2>&1) || fail "10f $bad stopped: $out"
    grep -q 'reads back as' "$work/apk-missing" || fail "10f $bad: no marker: $out"
done
# 10g. a credentials file that is not what we expect (an account id with a slash) never reaches curl
reset; stable; export SF_APK_PUBLISH=1; printf 'R2_ACCOUNT_ID=x/../y\nR2_ACCESS_KEY_ID=a\nR2_SECRET_ACCESS_KEY=b\n' > "$S/bad.env"; chmod 600 "$S/bad.env"
out=$(SF_R2_ENV=$S/bad.env release_apk 2>&1) || fail "10g stopped: $out"
[ ! -s "$S/curl.log" ] && [ -s "$work/apk-missing" ] || fail "10g: curl called or no marker"
reset; beta # (back to the beta state the next sections expect)
# 8. release_ready (just before release_apk): a beta's files carry the base version's names, which the desktop install
#    scripts' check would refuse; a beta skips that check (0.12.13-beta.1 stopped there), a stable release still runs it.
die() { echo "DIE: $*"; return 1; }
eval "$(sed -n '/^release_ready()/,/^}/p' "$ROOT/scripts/release.sh")"
cat > "$S/bin/gh" <<'SH'
#!/bin/sh
case "$1 $2" in "release view") printf 'SHA256SUMS.txt\nSculptForge-9.9.9-x86_64.AppImage\n' ;; esac
SH
out=$(cd "$ROOT" && release_ready 2>&1) || fail "a beta stopped in release_ready: $out"
out=$(cd "$ROOT" && PRE= V=9.9.9 release_ready 2>&1) && fail "a stable release with missing install assets passed: $out"
grep -q 'DIE: install/install.sh' <<<"$out" || fail "stable: not the install-asset check: $out"

# 9. the asset floor: a beta's 28 assets are a finished beta, a stable release still needs 30 (0.12.14-beta.1 stopped at 30)
eval "$(sed -n '/^min_assets()/p' "$ROOT/scripts/release.sh")"
[ "$(PRE=beta.1 min_assets)" -le 28 ] || fail "a beta's 28 assets are below its floor: $(PRE=beta.1 min_assets)"
[ "$(PRE= min_assets)" -eq 30 ] || fail "stable floor is not 30: $(PRE= min_assets)"
echo "release_apk: ok"
