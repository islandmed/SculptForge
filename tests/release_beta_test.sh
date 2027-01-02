#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/release.sh's beta path, run for real in a sandbox (ctest release_script_beta): a shared clone of this
# checkout (with its uncommitted changes), a bare repository as origin, and stand-ins for gh, curl, cmake and ctest,
# so nothing reaches GitHub, the website or the build. It releases 9.0.0-beta.1 (steps bump check status: members
# only, nothing public),
# then promotes it to 9.0.0 (bump check site) with the beta tag present, and checks what each one may and may not
# touch (docs/releasing.md, "Betas"). Those two take the old path (--rebuild: bump pushed to main). Then build once,
# promote: 9.0.1 staged (--stage) and promoted, with the refusals (a dispatched or a stranger's staging run, the
# signing key at repository level).
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
# CI containers check the repository out as another user ("dubious ownership"); HOME changes below, so not --global.
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=safe.directory GIT_CONFIG_VALUE_0='*'
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
quiet() { "$@" >"$S/out.log" 2>&1 || { cat "$S/out.log" >&2; fail "$*"; }; }

# CI checks out with filter: blob:none, and the sandbox clone below (--shared) cannot fetch what is missing: the guide is built from
# the last release's tag (build_site.py --docs-ref), whose pages a branch editing the guide changed. Read them here first, where the
# promisor remote can fetch them (a branch that edits a guide page was red on "invalid object" for it).
tag=$(git -C "$ROOT" describe --tags --abbrev=0 --match 'v[0-9]*.[0-9]*.[0-9]*' --exclude '*-*' HEAD 2>/dev/null) &&
    git -C "$ROOT" archive "$tag" docs/guide >/dev/null 2>&1 || true

# --- the sandbox -----------------------------------------------------------------------------------------------------
git clone -q --shared --no-checkout "$ROOT" "$S/repo"
cd "$S/repo"
git sparse-checkout set --no-cone /.github/workflows/ /.github/announcements/ /.github/allowed-actions.txt /CMakeLists.txt /CHANGELOG.md /CITATION.cff /packaging/ /docs/ /tools/ /website/ \
    /scripts/ /changes/ /install/ /fastlane/ /tests/ui/whats_new.sfui
git checkout -q -B main "$(git -C "$ROOT" rev-parse HEAD)"
# This checkout's uncommitted changes (the tree being tested), then one commit on main.
paths=(.github/announcements .github/workflows .github/allowed-actions.txt CMakeLists.txt CHANGELOG.md packaging docs tools website scripts changes fastlane tests/ui/whats_new.sfui)
(cd "$ROOT" && git diff --name-only HEAD -- "${paths[@]}" && git ls-files --others --exclude-standard -- "${paths[@]}") |
    while read -r f; do
        if [ -e "$ROOT/$f" ]; then mkdir -p "$(dirname "$f")" && cp "$ROOT/$f" "$f"; else rm -f "$f"; fi
    done
git config user.name test && git config user.email test@example.org
# The app's compiled credits as step bump leaves them: onboarding updates website/members-live.json on main at once,
# while founding.json and supporters.txt wait for the next release's bump, so main's copies can trail it.
python3 tools/guide/build_site.py --app-credits >/dev/null
rm -f changes/[!R]*.md # this branch's own fragments: the test writes its own
mkdir -p changes
cat > changes/beta-test.md <<'EOF'
---
whats_new: **Beta test feature**: something new to try.
highlight: First highlight of the beta
member_request: true
highlight: Second highlight of the beta
highlight: Third highlight of the beta
added: **Beta test feature**: something new to try.
tour: none (a test fixture)
testers:
  - Windows, 150% scaling: open the beta test feature and try it.
---
EOF
# The real tree's What's New may still hold {{NAME}} placeholders for numbers not measured yet; this test is about the
# steps, so the sandbox fills them (the placeholder check itself is tested below).
sed -i 's/{{[A-Z0-9_]*}}/measured/g' docs/guide/whats-new.md CHANGELOG.md
# The real list of guide files published early may name What's New, and then no beta may fold notes into it (release.sh errata_beta_ok; its
# cases: tests/release_beta_site_test.sh). Here the steps are the point, so the list is empty.
sed -i '/^[[:space:]]*[^#[:space:]]/d' docs/guide/ERRATA.txt
# The site pages too, from the sandbox's own generator (after the placeholders above). A base whose committed
# supporters.html or sitemap.xml trails build_site.py (automation commits site data between releases, so branches on an
# older main carry the trail) left step bump's regeneration uncommitted, and step check stopped on "uncommitted
# changes": this test failed on T0 for those branches (11-09).
python3 tools/guide/build_site.py >/dev/null
# The made-up releases below have no website translations, which preflight's i18n_ok refuses (its own case:
# tests/release_guide_check_test.sh). Without the translator it has nothing to ask.
rm -f tools/brand/site_i18n.py
git add -A . && git commit -q -m "sandbox"
git init -q --bare "$S/origin.git"
git remote set-url origin "$S/origin.git"
# One root commit with the whole tree: CI's shallow checkout can't be pushed to a fresh bare repository.
git reset -q --soft "$(git commit-tree "HEAD^{tree}" -m sandbox)"
git push -q origin main

# Stand-ins: gh answers the few questions the tested steps ask; curl serves the sandbox's own site.
mkdir -p "$S/bin" "$S/home" "$S/build"
touch "$S/build/CTestTestfile.cmake"
cat > "$S/bin/gh" <<EOF
#!/usr/bin/env bash
# staging's Packages run for the asked commit (tools/release/staged_run.py): STAGED_EVENT, STAGED_ACTOR vary it.
# Listings by branch (runs of other commits with the same build-input key) are empty here.
runs() {
  sha=\$(sed -n 's/.*head_sha=\([0-9a-f]*\).*/\1/p' <<<"\$1")
  [ -n "\$sha" ] || { echo '{"workflow_runs": []}'; return; } # (the branch listings: no other commit's run)
  printf '{"workflow_runs": [{"id": 77, "path": ".github/workflows/packages.yml", "head_sha": "%s", "head_branch": "staging",
    "event": "%s", "status": "completed", "conclusion": "success", "created_at": "%s",
    "head_repository": {"full_name": "islandmed/SculptForge"}, "repository": {"full_name": "islandmed/SculptForge"},
    "actor": {"login": "%s"}, "triggering_actor": {"login": "islandmed"}}]}\n' \
    "\$sha" "\${STAGED_EVENT:-push}" "\$(date -u +%FT%TZ)" "\${STAGED_ACTOR:-islandmed}"
}
case "\$*" in
  "auth status"*) echo "Logged in to github.com account islandmed" ;;
  "api users/"*) exit 0 ;; # every credited handle is an account (tools/release/check_credits.py)
  "secret list --env"*) printf 'INSIDERS_REPO_TOKEN\t2026-11-05T00:00:00Z\nUPDATE_SIGNING_KEY\t2026-11-05T00:00:00Z\n' ;;
  "secret list"*) printf 'DISCORD_MEMBERS_WEBHOOK\t2026-11-05T00:00:00Z\n'; [ -z "\${SECRET_AT_REPO:-}" ] || printf 'UPDATE_SIGNING_KEY\t2026-11-05T00:00:00Z\n' ;;
  "api repos/islandmed/SculptForge/actions/workflows/packages.yml/runs"*) runs "\$2" ;;
  "api repos/islandmed/SculptForge/actions/runs/77/artifacts"*)
    python3 -c 'import json; print(json.dumps({"artifacts": [{"name": n} for n in "linux-x86_64 linux-arm64 flatpak-x86_64 flatpak-aarch64 vfx-vfx2026-x86_64 vfx-vfx2026-arm64 vfx-vfx2027-x86_64 vfx-vfx2027-arm64 macos windows staged-sums".split()]}))' ;;
  "api repos/islandmed/SculptForge/git/ref/tags/"*) exit 1 ;; # not pushed yet
  "api repos/islandmed/sculptforge-brushes/git/trees/main"*) python3 "$S/repo/tools/brush-gallery/check_published.py" --tree-json ;; # (published as is)
  # ci.yml's full matrix (tools/ci/full_reuse.py): one run, green on the tree FULL_TREE
  "api repos/islandmed/SculptForge/commits/"*) printf '{"commit": {"tree": {"sha": "%s"}}}\n' "\$(git rev-parse "\${2##*/}^{tree}")" ;;
  "api repos/islandmed/SculptForge/actions/workflows/ci.yml/runs"*)
    printf '{"workflow_runs": [{"id": 88, "path": ".github/workflows/ci.yml", "status": "completed", "conclusion": "success", "event": "workflow_dispatch",
      "created_at": "2026-01-01T00:00:00Z", "head_repository": {"full_name": "islandmed/SculptForge"}, "head_commit": {"tree_id": "%s"}, "head_sha": "%040d"}]}\n' "\${FULL_TREE:-none}" 0 ;;
  "api repos/islandmed/SculptForge/actions/runs/88/jobs"*)
    # (as many green jobs of each kind as the rule itself asks for, so new parts in ci.yml need no change here)
    python3 -c 'import json, sys; sys.dont_write_bytecode = True; sys.path.insert(0, "$S/repo/tools/ci"); from full_reuse import NEED; b, end = chr(92), chr(36)
name = lambda rx, i: rx.split("|")[0].strip("^" + end).replace(b + "d+", str(i)).replace(b, "").replace(".*", "CY%d" % i)
print(json.dumps({"jobs": [{"name": name(rx, i), "conclusion": "success"} for _, rx, need in NEED for i in range(1, need + 1)]}))' ;;
  "run list"*) echo 7 ;;
  "run view"*"-q .status"*) echo completed ;;
  "run view"*"-q .conclusion"*) echo success ;;
  "repo view sculptforge/sculptforge-insiders"*) echo "sculptforge/sculptforge-insiders" ;;
  "release view"*) printf 'SHA256SUMS.txt\nSHA256SUMS.txt.sig\n' # (signed: the app has an update key)
    # what install/install.sh and install.ps1 download (tools/release/check_install_assets.py)
    for f in x86_64.AppImage aarch64.AppImage darwin-universal.dmg windows-x86_64.zip windows-x86_64.exe; do
      echo "SculptForge-\${3#v}-\$f"; done ;;
  "release download"*) exit 1 ;;
  *homebrew-tap*) printf '  version "0.10.10"\n' | base64 ;;
  "pr view 1800"*) echo "OPEN islandmed sculptforge-bump" ;;
  *omarchy-pkgs/contents*) printf "sha256sums=('%064d')\n" 0 | base64 ;;
  *) echo "gh stand-in: unexpected gh \$*" >&2; exit 1 ;;
esac
EOF
cat > "$S/bin/curl" <<EOF
#!/usr/bin/env bash
for a in "\$@"; do
  case "\$a" in
    https://sculptforge.app/latest.json*) git -C "$S/origin.git" show main:website/latest.json; exit ;;
    https://sculptforge.app/guide/whats-new.html*) git -C "$S/origin.git" show main:docs/guide/whats-new.md; exit ;;
  esac
done
echo "curl stand-in: unexpected curl \$*" >&2; exit 1
EOF
# herdr: release.sh prompts live agents (the CMO's headline pick, sfmonitor, SignPath approval). The sandbox has no
# launch headline, so every stage asks the CMO; without this stand-in that went to the real herdr (11-24).
printf '#!/bin/sh\necho "$*" >> "%s/herdr.log"\n' "$S" > "$S/bin/herdr"
printf '#!/bin/sh\nexit 0\n' > "$S/bin/cmake"
printf '#!/bin/sh\nexit 0\n' > "$S/bin/ctest"
chmod +x "$S/bin/"*
# The public gallery as published (no GitHub API call: shared CI runners hit its rate limit): this tree's own files.
python3 -c 'import json, sys; sys.path.insert(0, sys.argv[1]); import check_published as c; print(json.dumps(c.local_tree()))' \
    "$ROOT/tools/brush-gallery" > "$S/gallery.json"
# A machine-wide push guard (global hooks) finds its script under $HOME; the sandbox's HOME is empty, so the guard
# failed and refused the sandbox pushes. Where the real one exists, link it in: it still runs on every sandbox push.
# Without one (CI) nothing changes.
if [ -f "$HOME/Work/.sf/pre-push-guard.py" ]; then
    mkdir -p "$S/home/Work/.sf" && ln -s "$HOME/Work/.sf/pre-push-guard.py" "$S/home/Work/.sf/pre-push-guard.py"
fi
REAL_HOME=$HOME
export PATH="$S/bin:$PATH" HOME="$S/home" BUILD_DIR="$S/build" YES=1 SF_GALLERY_PUBLIC="$S/gallery.json"
unset HIGHLIGHTS

before() { git show "$1:$2"; }
stable_files="CITATION.cff packaging/rez/package.py packaging/linux/org.sculptforge.SculptForge.metainfo.xml website/index.html packaging/arch/PKGBUILD"

# --- usage ---------------------------------------------------------------------------------------------------------
for bad in 9.0.0-beta 9.0.0-beta.x 9.0.0-alpha.1 v9.0.0-beta.1 9.0; do
    if scripts/release.sh "$bad" --only status >/dev/null 2>&1; then fail "release.sh accepted '$bad'"; fi
done

# --- the beta ------------------------------------------------------------------------------------------------------
start=$(git rev-parse HEAD)
echo 'placeholder: {{SOME_NUMBER}}' >>CHANGELOG.md && git commit -q -am placeholder
scripts/release.sh 9.0.0-beta.1 --rebuild --only bump >"$S/out.log" 2>&1 && fail "bump passed with an unfilled placeholder"
grep -q 'unfilled placeholders: CHANGELOG.md' "$S/out.log" || fail "no placeholder stop: $(cat "$S/out.log")"
git reset -q --hard HEAD^
scripts/release.sh 9.0.0-beta.1 --only bump >"$S/out.log" 2>&1 && fail "bump on main without --rebuild (promote mode) bumped"
grep -q -- '--stage' "$S/out.log" || fail "promote mode's bump doesn't point at --stage: $(cat "$S/out.log")"
quiet scripts/release.sh 9.0.0-beta.1 --rebuild --only bump
grep -q '^project(SculptForge VERSION 9.0.0 ' CMakeLists.txt || fail "beta bump: CMakeLists.txt is not at 9.0.0"
grep -qx 'set(SCULPTFORGE_PRERELEASE "beta.1")' CMakeLists.txt || fail "beta bump: no prerelease beta.1"
for f in $stable_files; do
    [ "$(before "$start" "$f")" = "$(cat "$f")" ] || fail "beta bump changed $f (a beta leaves it to the stable release)"
done
grep -q '^## \[9.0.0\]' CHANGELOG.md && fail "beta bump made a CHANGELOG [9.0.0] section"
grep -q 'Beta test feature' CHANGELOG.md || fail "beta bump: the fragment's entry is not in CHANGELOG [Unreleased]"
grep -q '^## Version 9.0.0$' docs/guide/whats-new.md || fail "beta bump: no What's New 9.0.0"
[ ! -e changes/beta-test.md ] || fail "beta bump: the fragment is still there"
tf=$HOME/Work/.sf/state/release-testers/release-testers-9.0.0-beta.1.md # outside the checkout: the promote runs elsewhere
grep -q 'open the beta test feature' "$tf" || fail "beta bump: no testers checklist"
[ ! -e release-testers-9.0.0-beta.1.md ] || fail "beta bump wrote the testers checklist into the checkout"
[ "$(git rev-parse HEAD)" = "$(git -C "$S/origin.git" rev-parse main)" ] || fail "beta bump: main not pushed"
grep -qx 'env SF_GUIDE_VERSION 9.0.0' tests/ui/whats_new.sfui && grep -qx 'expect_text "Version 9.0.0"' tests/ui/whats_new.sfui ||
    fail "beta bump didn't pin tests/ui/whats_new.sfui to 9.0.0"
# Every STOPPED message ends with the exact command that resumes, --yes included.
echo "# uncommitted" >> tests/ui/whats_new.sfui
scripts/release.sh 9.0.0-beta.1 --only check >"$S/out.log" 2>&1 && fail "check passed with uncommitted changes"
grep -q "then: BUILD_DIR=$BUILD_DIR scripts/release.sh 9.0.0-beta.1 --from check --yes$" "$S/out.log" || fail "STOPPED without the resume command: $(cat "$S/out.log")"
git checkout -q -- tests/ui/whats_new.sfui

quiet scripts/release.sh 9.0.0-beta.1 --only check
grep -q 'CMakeLists.txt says 9.0.0 beta.1' "$S/out.log" || fail "beta check: $(cat "$S/out.log")"
quiet scripts/release.sh 9.0.0-beta.1 --rebuild --only bump # again: nothing left to do
grep -q 'already says' "$S/out.log" || fail "beta bump is not idempotent: $(cat "$S/out.log")"

# A beta is members only: nothing of the site or the update feed changes.
[ "$(git rev-parse HEAD)" = "$(git -C "$S/origin.git" rev-parse main)" ] || fail "beta check pushed something"
git diff --quiet "$start" HEAD -- website/latest.json website/index.html || fail "the beta touched the update feed or the home page"
scripts/release.sh 9.0.0-beta.1 --only preview >/dev/null 2>&1 && fail "a beta still has a preview (public feed) step"
quiet scripts/release.sh 9.0.0-beta.1 --only status
grep -qF "Testers:  $tf" "$S/out.log" || fail "beta status names no testers checklist: $(cat "$S/out.log")"
grep -q 'sculptforge/sculptforge-insiders/releases/tag/v9.0.0-beta.1' "$S/out.log" || fail "beta status doesn't name the members' repository"
grep -q 'scripts/release.sh 9.0.0 --yes' "$S/out.log" || fail "beta status doesn't say how to promote"
git tag v9.0.0-beta.1 "$(git rev-parse HEAD)" # what step tag would have pushed

# --- promoting it: the stable 9.0.0 with the beta tag present ------------------------------------------------------
# People give the version its tagline before the stable release (the home page card needs it).
python3 - <<'EOF'
p = "docs/guide/whats-new.md"
t = open(p, encoding="utf-8").read()
head = "## Version 9.0.0\n\n```features\ndate: unreleased\n"
assert head in t, "no 9.0.0 features block"
open(p, "w", encoding="utf-8").write(t.replace(head, head + "tagline: The beta, finished.\n", 1))
EOF
grep -q '^tagline: The beta, finished.$' docs/guide/whats-new.md || fail "test setup: couldn't add the tagline"
git commit -q -am "What's New 9.0.0 tagline" && git push -q origin main
# The launch file's approved post becomes Discord's one release message, carried by the release commit (discord-announce.yml).
mkdir -p "$S/launch" && printf '{"line": "The beta, finished", "keywords": [], "post": "  SculptForge 9.0.0 is out.\\n\\nOne short text. "}\n' > "$S/launch/9.0.0.json"
SF_LAUNCH_DIR=$S/launch quiet scripts/release.sh 9.0.0 --rebuild --only bump
[ "$(git show HEAD:.github/announcements/release-9.0.0.md)" = "$(printf 'SculptForge 9.0.0 is out.\n\nOne short text.')" ] ||
    fail "stable bump: the release commit doesn't carry the launch post: $(git show HEAD:.github/announcements/release-9.0.0.md 2>&1)"
[ -z "$(git ls-tree -r --name-only v9.0.0-beta.1 .github/announcements | grep release-9 || true)" ] || fail "a beta wrote a public release post"
grep -qx 'set(SCULPTFORGE_PRERELEASE "")' CMakeLists.txt || fail "stable bump didn't clear the prerelease"
grep -q '^## \[9.0.0\] - ' CHANGELOG.md || fail "stable bump: no CHANGELOG [9.0.0]"
grep -qx 'version: 9.0.0' CITATION.cff || fail "stable bump: CITATION.cff not at 9.0.0"
[ -s fastlane/metadata/android/en-US/changelogs/9000000.txt ] && git ls-files --error-unmatch fastlane/metadata/android/en-US/changelogs/9000000.txt >/dev/null 2>&1 ||
    fail "stable bump: the Play notes (changelogs/9000000.txt) are not written and committed with the other bumped files"
grep -qF '<small>new in 9.0.0</small>' website/index.html || fail "stable bump: no home page card"
quiet scripts/release.sh 9.0.0 --only check
grep -q 'say 9.0.0 at' "$S/out.log" || fail "stable check after a beta: $(cat "$S/out.log")"
printf 'One\nTwo\nThree\n' >"$S/highlights.txt"
HIGHLIGHTS=$S/highlights.txt quiet scripts/release.sh 9.0.0 --only site
python3 - <<'EOF' || fail "stable site: wrong feed"
import json
feed = json.load(open("website/latest.json"))
assert feed["version"] == "9.0.0" and feed["highlights"] == ["One", "Two", "Three"], feed
assert "preview" not in feed.get("channels", {}), "the passed beta is still on the Preview channel"
# the beta's bump counted its member_request fragment; the stable release's feed carries it
assert feed.get("support", {}).get("member_requests_this_release") == 1, feed.get("support")
EOF

git push -q origin main

# --- build once, promote: 9.0.1 staged, then promoted ----------------------------------------------------------------
cat > changes/promote-test.md <<'EOF'
---
whats_new: **Promote test**: built once.
highlight: First highlight of 9.0.1
highlight: Second highlight of 9.0.1
highlight: Third highlight of 9.0.1
fixed: **Promote test**: built once.
tour: none (a test fixture)
---
EOF
python3 - <<'EOF'
p = "docs/guide/whats-new.md"
t = open(p, encoding="utf-8").read()
i = t.index("## Version 9.0.0")
open(p, "w", encoding="utf-8").write(t[:i] + "## Version 9.0.1\n\n```features\ndate: unreleased\ntagline: Built once.\n```\n\n" + t[i:])
EOF
sed 's/Promote test/Lost test/; /^highlight:/d' changes/promote-test.md > changes/lost-test.md # (a note the batch loses by mistake, below)
git add changes docs/guide/whats-new.md && git commit -q -m "9.0.1 notes" && git push -q origin main
# The merger's batch checkout (detached, main merged in); a stand-in merge queue lands it on staging and main.
cat > "$S/bin/mq" <<EOF
#!/usr/bin/env bash
echo "\$*" > "$S/mq.args"
cp "$S/home/Work/.sf/hold-main" "$S/hold-during-stage" # the stage holds main before it moves it
before_staging_push "\${@: -1}" || exit 1 # as the real queue does right before its push
git push -q origin "\${@: -1}:refs/heads/staging" "\${@: -1}:refs/heads/main"
EOF
chmod +x "$S/bin/mq"
git switch -q --detach
notes_main=$(git rev-parse HEAD)
git rm -q changes/lost-test.md && git commit -q -m "a batch that lost a note"
lost=$(git rev-parse HEAD)
# no go from input: the stage stops before the bump, the lock and hold-main; a file without input's line is no go
go=$HOME/Work/.sf/state/batch-go; mkdir -p "$go"; : > "$go/9.0.1"
MERGE_QUEUE=$S/bin/mq STAGE_WITH= scripts/release.sh 9.0.1 --stage >"$S/out.log" 2>&1 && fail "a stage ran without input's go"
grep -q 'no go for 9.0.1' "$S/out.log" || fail "no go: $(cat "$S/out.log")"
[ ! -e "$S/home/Work/.sf/hold-main" ] && [ ! -e "$S/mq.args" ] && [ "$(git rev-parse HEAD)" = "$lost" ] || fail "a refused stage left something behind"
echo 'input: test batch' > "$go/9.0.1"
# a red test of the release's words stops the stage before the push
MERGE_QUEUE=$S/bin/mq STAGE_WITH= STAGE_NOTES_TEST='exit 1' scripts/release.sh 9.0.1 --stage >"$S/out.log" 2>&1 && fail "red notes tests passed"
grep -q 'nothing was pushed' "$S/out.log" && [ ! -e "$S/mq.args" ] || fail "red notes tests: $(cat "$S/out.log")"
# the strict speed checks: red (1), NOT RUN on a busy PC (1 through ctest), nothing matched (5) and an unreachable PC (3) all stop it there
for rc in 1 3 5; do
    MERGE_QUEUE=$S/bin/mq STAGE_WITH= STAGE_TIMING_TEST="exit $rc" scripts/release.sh 9.0.1 --stage >"$S/out.log" 2>&1 && fail "a stage passed without green speed checks (exit $rc)"
    grep -q 'the strict speed checks are not green.*nothing was pushed' "$S/out.log" && [ ! -e "$S/mq.args" ] || fail "speed checks, exit $rc: $(cat "$S/out.log")"
done
# on the Mac: red (or an answer nobody can read) stops it as well
for cmd in "echo 'timing gate: RED: over the limit: x'; exit 1" "exit 1" "exit 0"; do
    MERGE_QUEUE=$S/bin/mq STAGE_WITH= STAGE_MAC_TIMING_TEST="$cmd" scripts/release.sh 9.0.1 --stage >"$S/out.log" 2>&1 && fail "a stage passed without a green or NOT RUN from the Mac ($cmd)"
    grep -q 'on the Mac for .*: RED.*nothing was pushed' "$S/out.log" && [ ! -e "$S/mq.args" ] || fail "speed checks on the Mac, $cmd: $(cat "$S/out.log")"
done
# the stage stops on the PC while the Mac still runs: the Mac's job is stopped with it, and said so
alive() { local s; s=$(sed 's/.*) //' "/proc/$1/stat" 2>/dev/null) && [ -n "$s" ] && [ "${s%% *}" != Z ]; } # an ended one nobody reaped (containers) is not
MERGE_QUEUE=$S/bin/mq STAGE_WITH= STAGE_TIMING_TEST="until [ -s $S/mac-child ]; do sleep 0.1; done; exit 1" STAGE_MAC_TIMING_TEST="sleep 120 & echo \$! > $S/mac-child; wait" \
    timeout 60 scripts/release.sh 9.0.1 --stage >"$S/out.log" 2>&1 && fail "a stage passed with a red PC beside a running Mac"
grep -q 'on the Mac for .*: NOT RUN (stopped, the stage ended first)' "$S/out.log" && ! alive "$(cat "$S/mac-child")" || fail "the Mac's job outlived its stage: $(cat "$S/out.log")"
[ -s "$go/9.0.1" ] && [ ! -e "$go/used/9.0.1" ] || fail "a stage that pushed nothing used input's go up"
MERGE_QUEUE=$S/bin/mq STAGE_WITH= STAGE_NOTES_TEST="touch $S/notes-ran" STAGE_TIMING_TEST="touch $S/timing-ran" \
    STAGE_MAC_TIMING_TEST="exit 3" scripts/release.sh 9.0.1 --stage >"$S/out.log" 2>&1 || fail "the stage: $(cat "$S/out.log")"
# an unreachable Mac lets it go on, says NOT RUN at the end too, and never green
[ "$(grep -c 'on the Mac for .*: NOT RUN (the Mac did not answer)' "$S/out.log")" = 2 ] && ! grep -q 'on the Mac.*green' "$S/out.log" || fail "an unreachable Mac: $(cat "$S/out.log")"
[ -e "$S/notes-ran" ] || fail "--stage didn't run the notes tests"
[ -e "$S/timing-ran" ] || fail "--stage didn't run the strict speed checks"
staged=$(git rev-parse HEAD)
[ ! -e "$go/9.0.1" ] && grep -q "^staged: $staged " "$go/used/9.0.1" || fail "the stage did not use input's go up: $(cat "$go/used/9.0.1" 2>&1)"
# T0's stale_tree on the bump: the note it folded in is named as removed on purpose (from the bump's own list), and only that one
[ "$(git log -1 --format=%b | grep '^Removed on purpose:')" = "Removed on purpose: changes/promote-test.md" ] || fail "the bump commit names: $(git log -1 --format=%B)"
python3 tools/ci/no_revert.py --stale "$lost" "$staged" >"$S/out.log" 2>&1 || fail "stale_tree refuses the bump's own deletions: $(cat "$S/out.log")"
python3 tools/ci/no_revert.py --stale "$notes_main" "$staged" >"$S/out.log" 2>&1 && fail "stale_tree passed a note lost by mistake"
grep -q 'changes/lost-test.md: deleted' "$S/out.log" || fail "the lost note isn't named: $(cat "$S/out.log")"
grep -q 'changes/promote-test.md' "$S/out.log" && fail "the folded note is refused too: $(cat "$S/out.log")"
[ "$(git -C "$S/origin.git" rev-parse staging)" = "$staged" ] || fail "--stage didn't put the bump on staging"
grep -q "^staging $staged\$" "$S/mq.args" || fail "--stage ran the merge queue as: $(cat "$S/mq.args")"
grep -q '^## \[9.0.1\]' CHANGELOG.md || fail "--stage: no CHANGELOG [9.0.1] in the staged commit"
# hold-main: set at the stage's start (who/why/since), still set after it (main stays the staged commit until the promote)
grep -q '^who: release.sh --stage 9.0.1 ' "$S/hold-during-stage" || fail "--stage set no hold-main before moving main: $(cat "$S/hold-during-stage" 2>&1)"
grep -q '^why: ' "$S/hold-during-stage" && grep -q '^since: ' "$S/hold-during-stage" || fail "hold-main lacks why/since"
HOLD=$S/home/Work/.sf/hold-main
[ -f "$HOLD" ] || fail "hold-main was lifted at the end of the stage"
# sitepush.sh (outside the repo: only where it exists) refuses while main is held, before it touches anything
if [ -x "$REAL_HOME/Work/.sf/sitepush.sh" ]; then
    SF_SITEPUSH_DRY=1 "$REAL_HOME/Work/.sf/sitepush.sh" "$PWD" >"$S/out.log" 2>&1 && fail "sitepush ran during a stage"
    grep -q 'main is held' "$S/out.log" || fail "sitepush: $(cat "$S/out.log")"
fi
# a stage that stops (merge queue red) leaves hold-main and says how to lift it
printf '#!/bin/sh\nexit 1\n' > "$S/bin/mq-red"; chmod +x "$S/bin/mq-red"
records=$(grep -c '^staged: ' "$go/used/9.0.1") # (mq-red never asks for the go, like the queue of a tag up to v0.16.22)
MERGE_QUEUE=$S/bin/mq-red STAGE_WITH= STAGE_NOTES_TEST='exit 3' STAGE_MAC_TIMING_TEST="echo 'timing gate: NOT RUN: 5.0 cores busy'; exit 1" \
    scripts/release.sh 9.0.1 --stage >"$S/out.log" 2>&1 && fail "a red staging passed"
[ "$(grep -c 'on the Mac for .*: NOT RUN (5.0 cores busy)' "$S/out.log")" = 2 ] || fail "a busy Mac wasn't named: $(cat "$S/out.log")"
[ -f "$HOLD" ] || fail "an aborted stage lifted hold-main"
[ "$(grep -c '^staged: ' "$go/used/9.0.1")" = $((records + 1)) ] || fail "a red stage with an older merge queue did not record its commit"
grep -q 'the PC is unreachable' "$S/out.log" || fail "an unreachable PC wasn't named: $(cat "$S/out.log")"
grep -q "hold-main stays set.*rm $HOLD" "$S/out.log" || fail "no lift message after an aborted stage: $(tail -5 "$S/out.log")"
# the hold functions: a hand-set hold is never replaced or lifted; another version's promote leaves ours; ours is lifted by its promote
holdfn() { # holdfn VERSION CALLS...
    local v=$1; shift
    V=$v SF_HOLD_MAIN=$HOLD bash -c "ok() { :; }; $(sed -n '/^HOLD_MAIN=/,/^# The stage.s EXIT trap/p' scripts/release.sh | sed '$d'); $*" 2>/dev/null
}
hold_save=$(cat "$HOLD")
printf 'who: the owner by hand\n' > "$HOLD"
holdfn 9.0.1 hold_main_set; holdfn 9.0.1 hold_main_lift
grep -q 'by hand' "$HOLD" || fail "a hand-set hold-main was replaced or lifted"
printf '%s\n' "$hold_save" > "$HOLD"
holdfn 9.0.2 hold_main_lift
[ -f "$HOLD" ] || fail "another version's promote lifted the 9.0.1 hold"
holdfn 9.0.1 hold_main_lift
[ ! -f "$HOLD" ] || fail "the 9.0.1 promote did not lift its hold"
# a landing's CI-window hold (scripts/merge-queue.sh staging, retro 40) is taken over by a stage, not kept as a hand-set one
printf 'who: merge-queue.sh staging abcd1234 (pid 1)\n' > "$HOLD"
holdfn 9.0.3 hold_main_set
grep -q '^who: release.sh --stage 9.0.3 ' "$HOLD" || fail "a stage did not take over a landing's hold-main: $(cat "$HOLD")"
rm -f "$HOLD"
git switch -q main && git merge -q --ff-only origin/main
quiet scripts/release.sh 9.0.1 --only bump # promoting: main already carries it
grep -q 'already carries 9.0.1' "$S/out.log" || fail "promote bump: $(cat "$S/out.log")"
SECRET_AT_REPO=1 scripts/release.sh 9.0.1 --only check >"$S/out.log" 2>&1 && fail "check passed with UPDATE_SIGNING_KEY at repository level"
grep -q 'UPDATE_SIGNING_KEY is a repository secret' "$S/out.log" || fail "no signing-key stop: $(cat "$S/out.log")"
quiet scripts/release.sh 9.0.1 --only check
STAGED_EVENT=workflow_dispatch scripts/release.sh 9.0.1 --only ci >"$S/out.log" 2>&1 && fail "ci accepted a dispatched staging run"
grep -q 'no Packages run on staging' "$S/out.log" || fail "dispatched run: $(cat "$S/out.log")"
STAGED_ACTOR=mallory scripts/release.sh 9.0.1 --only ci >"$S/out.log" 2>&1 && fail "ci accepted a stranger's staging run"
grep -q "can't be promoted: .*mallory" "$S/out.log" || fail "stranger's run: $(cat "$S/out.log")"
STAGED_ACTOR=mallory scripts/release.sh 9.0.1 --only tag >"$S/out.log" 2>&1 && fail "tag accepted a stranger's staging run"
git -C "$S/origin.git" rev-parse -q --verify v9.0.1 >/dev/null && fail "a refused promotion pushed the tag"
quiet scripts/release.sh 9.0.1 --only ci
grep -q "Packages run 77 built and tested 9.0.1" "$S/out.log" || fail "promote ci: $(cat "$S/out.log")"
mv "$go/used/9.0.1" "$go/away" # no tag without input's go either: a bump can reach main without --stage
scripts/release.sh 9.0.1 --only tag >"$S/out.log" 2>&1 && fail "tagged without input's go"
grep -q 'no go for 9.0.1' "$S/out.log" && ! git -C "$S/origin.git" rev-parse -q --verify refs/tags/v9.0.1 >/dev/null || fail "tag without a go: $(cat "$S/out.log")"
{ cat "$go/away"; echo "staged: $notes_main 2026-01-01 00:00"; } > "$go/used/9.0.1" # another commit was staged after this one
scripts/release.sh 9.0.1 --only tag >"$S/out.log" 2>&1 && fail "tagged a commit that is not the one staged last"
grep -q "was used for ${notes_main:0:8}" "$S/out.log" || fail "tag of an older stage: $(cat "$S/out.log")"
mv "$go/away" "$go/used/9.0.1"
quiet scripts/release.sh 9.0.1 --only tag
[ "$(git -C "$S/origin.git" rev-parse 'v9.0.1^{commit}')" = "$staged" ] || fail "v9.0.1 doesn't tag the staged commit"
# The headline check still asks the CMO (the stand-in got it, so nothing real did). It runs in the background.
for _ in $(seq 1 20); do grep -q 'pick the 9.0.1 headline' "$S/herdr.log" 2>/dev/null && break; sleep 0.5; done
grep -q '^agent prompt cmo pick the 9.0.1 headline' "$S/herdr.log" || fail "the CMO was not asked for the 9.0.1 headline: $(cat "$S/herdr.log" 2>&1)"

# --- a beta from a branch (--on-branch): its code is not on main, and nothing of it gets there --------------------------------
git -C "$S/origin.git" rev-parse main > "$S/main-before"
cat > "$S/preview-note.md" <<'EOF'
---
whats_new: **Preview test**: only for members.
highlight: Preview highlight
added: **Preview test**: only for members.
tour: none (a test fixture)
testers:
  - Any OS: try the preview.
---
EOF
beta() { scripts/release.sh 9.1.0-beta.1 --on-branch "$@" >"$S/out.log" 2>&1; }
scripts/release.sh 9.1.0 --on-branch --only status >"$S/out.log" 2>&1 && fail "--on-branch took a stable version"
for with in --stage --rebuild "--only bump --staged"; do
    # shellcheck disable=SC2086
    beta $with && fail "--on-branch went with $with"
    grep -q -- '--on-branch goes with none of' "$S/out.log" || fail "--on-branch $with: $(cat "$S/out.log")"
done
beta --only bump && fail "a branch beta bumped main"
grep -q 'not beta/9.1.0-beta.1' "$S/out.log" || fail "on main: $(cat "$S/out.log")"
# a version that isn't above the last stable one, and a branch without that release
git switch -q -c beta/9.0.1-beta.2
scripts/release.sh 9.0.1-beta.2 --on-branch --only bump >"$S/out.log" 2>&1 && fail "a beta of the version that is out passed"
grep -q 'not newer than the stable v9.0.1' "$S/out.log" || fail "an old version: $(cat "$S/out.log")"
git switch -q -c beta/9.1.0-beta.1 "$start"
beta --only bump && fail "a branch without the last stable release passed"
grep -q 'does not contain the last stable release v9.0.1' "$S/out.log" || fail "a trailing branch: $(cat "$S/out.log")"
git switch -q -C beta/9.1.0-beta.1 main
echo "new code" > packaging/preview-code.txt; mkdir -p changes; cp "$S/preview-note.md" changes/preview-test.md
git add packaging/preview-code.txt changes && git commit -q -m "the preview's code"
tested=$(git rev-parse HEAD)
lock=$(git rev-parse --git-common-dir)/sf-promoting; echo "1 1 9.0.2" > "$lock" # a stable release that promotes at the same time keeps its lock
beta --only bump || fail "branch bump: $(cat "$S/out.log")"
[ "$(cat "$lock")" = "1 1 9.0.2" ] || fail "a branch beta took the promote lock"
rm -f "$lock"
[ "$(git rev-parse HEAD^)" = "$tested" ] && grep -qx 'set(SCULPTFORGE_PRERELEASE "beta.1")' CMakeLists.txt || fail "branch bump: no beta commit on the branch"
[ -z "$(git -C "$S/origin.git" for-each-ref 'refs/heads/beta*')" ] || fail "branch bump pushed the branch"
beta --only check || fail "branch check: $(cat "$S/out.log")"
beta --only ci && fail "ci passed without a full matrix"
grep -q 'no green full matrix' "$S/out.log" || fail "no matrix: $(cat "$S/out.log")"
FULL_TREE=$(git rev-parse "$tested^{tree}"); export FULL_TREE
beta --only ci || fail "branch ci, the bump on a green commit: $(cat "$S/out.log")"
grep -q "full matrix passed on ${tested:0:8}" "$S/out.log" || fail "branch ci: $(cat "$S/out.log")"
beta --only tag && fail "a branch beta was tagged without input's go"
grep -q 'no go for 9.1.0-beta.1' "$S/out.log" || fail "no go: $(cat "$S/out.log")"
echo 'input: the beta' > "$go/9.1.0-beta.1"
export SF_PRIVATE_TREE=$S/bin/private
beta --only tag && fail "tagged without the private check"
grep -q 'missing or not executable' "$S/out.log" || fail "no private check: $(cat "$S/out.log")"
printf '#!/bin/sh\necho "PRIVATE: $3"; exit 7\n' > "$SF_PRIVATE_TREE"
beta --only tag && fail "tagged with a private check that can't run"
chmod +x "$SF_PRIVATE_TREE"
beta --only tag && fail "private code was tagged"
grep -q 'the private check refuses' "$S/out.log" || fail "private: $(cat "$S/out.log")"
bumped=$(git rev-parse HEAD)
echo "more code" >> packaging/preview-code.txt && git commit -q -am "code nobody tested"
for step in ci tag; do beta --only $step && fail "$step took code after the tested commit"; done
grep -q 'no green full matrix' "$S/out.log" || fail "untested code: $(cat "$S/out.log")"
git reset -q --hard "$bumped"
[ -s "$go/9.1.0-beta.1" ] || fail "a refused tag used input's go up"
printf '#!/bin/sh\nexit 0\n' > "$SF_PRIVATE_TREE"
beta --only tag || fail "branch tag: $(cat "$S/out.log")"
[ "$(git -C "$S/origin.git" rev-parse 'v9.1.0-beta.1^{commit}')" = "$bumped" ] && grep -q "^tagged: $bumped " "$go/used/9.1.0-beta.1" || fail "the tag is not the bumped commit"
[ "$(git -C "$S/origin.git" rev-parse main)" = "$(cat "$S/main-before")" ] || fail "a branch beta moved main"
[ -z "$(git -C "$S/origin.git" for-each-ref 'refs/heads/beta*')" ] || fail "the tag step pushed the branch"
unset FULL_TREE
echo "release.sh beta, promotion, build once, beta from a branch: ok"
