#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/release.sh guide_ok (ctest release_guide_check): the guide check (tools/guide/build_site.py --check) runs before the
# bump and stops the stage with its message when the What's New tagline has a colon chain (0.14.0: CI's guide_site test found it
# an hour into the stage), writes only under --out (website/guide untouched), and passes on a good tagline.
# Sandbox: the real build_site.py on a copy of the guide sources.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
W=$S/wt
mkdir -p "$W/tools" "$W/docs" "$W/website" "$S/work"
cp -r "$ROOT/tools/guide" "$W/tools/guide"
cp -r "$ROOT/docs/guide" "$W/docs/guide"
cp "$ROOT/CMakeLists.txt" "$W/"
cp "$ROOT/docs/supporters.txt" "$W/docs/"
cp "$ROOT/README.md" "$W/" 2>/dev/null || true
for f in index.html supporters.html support.html founding.json members-live.json; do cp "$ROOT/website/$f" "$W/website/" 2>/dev/null || true; done
cd "$W"
work=$S/work
die() { echo "STOPPED: $1"; echo "fix: $2"; exit 1; }
# shellcheck disable=SC1090
eval "$(sed -n '/^guide_ok()/,/^}/p' "$ROOT/scripts/release.sh")" # not source <(...): macOS bash 3.2 cannot
ver=$(grep -m1 '^## Version ' docs/guide/whats-new.md | sed 's/## Version //')
tag=$(awk -v v="## Version $ver" '$0==v{f=1;next} f&&/^tagline:/{print; exit}' docs/guide/whats-new.md)
[ -n "$tag" ] || fail "no tagline found in the copied whats-new.md"

# 1. the committed tagline passes; nothing is written outside --out
( guide_ok ) >"$S/out1" 2>&1 || fail "a good tagline stopped the release: $(cat "$S/out1")"
[ ! -e website/guide ] || fail "the check wrote website/guide"
[ ! -e "$work/guide-check" ] || fail "the check left $work/guide-check behind"

# 2. a colon chain in the newest tagline: stops, and says why
awk -v v="## Version $ver" '$0==v{f=1} f&&/^tagline:/&&!d{print "tagline: Splats: shows more."; d=1; next} {print}' docs/guide/whats-new.md >"$S/wn.md"
cp "$S/wn.md" docs/guide/whats-new.md
rc=0; ( guide_ok ) >"$S/out2" 2>&1 || rc=$?
[ $rc -ne 0 ] || fail "a tagline with a colon chain passed: $(cat "$S/out2")"
grep -q "^STOPPED: the guide check fails" "$S/out2" || fail "no stop message: $(cat "$S/out2")"
grep -q "tagline is the headline" "$S/out2" || fail "the check's own message is missing: $(cat "$S/out2")"
[ ! -e website/guide ] || fail "a failing check wrote website/guide"

# 3. and release.sh calls it from preflight (bump mode), right after the words check
grep -q '^    \[ "\$mode" != bump \] || guide_ok$' "$ROOT/scripts/release.sh" || fail "preflight does not call guide_ok for step bump"

# 4. release.sh i18n_ok (preflight, through words_ok): a release whose home page news lacks a translation stops and names the
# strings; a hotfix only warns, a beta (no site) is not asked. The sandbox's tables are filled for today's page first, so
# the case doesn't depend on what main's string files hold.
cp "$ROOT/docs/guide/whats-new.md" docs/guide/whats-new.md
cp -r "$ROOT/tools/brand" "$ROOT/tools/release" tools/
cp "$ROOT/website/download-card.js" website/
python3 -I - "$ver" <<'PY'
import json, sys
sys.path.insert(0, "tools/brand")
import site_i18n as s
for key, codes in s.release_missing(sys.argv[1]).items():
    for code in codes:
        f = s.STRINGS / f"{code}.json"
        d = json.loads(f.read_text(encoding="utf-8"))
        d[key] = key
        f.write_text(json.dumps(d, ensure_ascii=False), encoding="utf-8")
PY
# shellcheck disable=SC1090
eval "$(sed -n '/^i18n_ok()/,/^}/p' "$ROOT/scripts/release.sh")"
PRE='' HOTFIX='' BASE=$ver
( i18n_ok ) >"$S/out3" 2>&1 || fail "a fully translated release stopped: $(cat "$S/out3")"
BASE=999.0.0
# (a highlight still in changes/, which step bump moves into the features block, is asked for too)
mkdir -p changes
printf -- '---\nhighlight: Fragment thing: it waits in changes\n---\n' >changes/frag.md
rc=0; ( i18n_ok ) >"$S/out3" 2>&1 || rc=$?
[ $rc -ne 0 ] && grep -q '"Fragment thing' "$S/out3" || fail "a fragment's highlight was not asked for: $(cat "$S/out3")"
rm changes/frag.md
printf '## Version 999.0.0\n\n```features\ndate: unreleased\ntagline: An untranslated line.\nhighlight: A thing: new\ntitle: A card\nline: A card.\naction: guide:index.md\n```\n\n' >"$S/new.md"
awk -v f="$S/new.md" '/^## Version /&&!d{while((getline l<f)>0)print l; d=1} {print}' docs/guide/whats-new.md >"$S/wn4.md"
cp "$S/wn4.md" docs/guide/whats-new.md
rc=0; ( i18n_ok ) >"$S/out4" 2>&1 || rc=$?
[ $rc -ne 0 ] || fail "untranslated news passed: $(cat "$S/out4")"
grep -q '"An untranslated line"' "$S/out4" || fail "the missing string is not named: $(cat "$S/out4")"
( HOTFIX=1; i18n_ok ) >"$S/out5" 2>&1 || fail "a hotfix was held for translations: $(cat "$S/out5")"
grep -q "warning: the translated home pages" "$S/out5" || fail "a hotfix got no warning: $(cat "$S/out5")"
( PRE=beta.1; i18n_ok ) >"$S/out6" 2>&1 || fail "a beta was asked for site translations: $(cat "$S/out6")"
grep -q '^    i18n_ok$' "$ROOT/scripts/release.sh" || fail "words_ok does not call i18n_ok"

echo "release_guide_check ok"
