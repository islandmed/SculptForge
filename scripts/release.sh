#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Releases SculptForge X.Y.Z from main and brings every channel to it in lock step (docs/releasing.md).
# Build once, promote: the packages are built and tested once, on `staging`, carrying X.Y.Z; the release publishes
# exactly those files.
#
#   scripts/release.sh X.Y.Z --stage                     1. in the merger's batch checkout: the bump commit on top of the
#                     batch, then scripts/merge-queue.sh staging (STAGE_WITH, default '~/Work/.sf/t1.sh .', runs here
#                     beside CI); main fast-forwards to it and packages.yml builds X.Y.Z on the push to staging
#   HIGHLIGHTS=notes.txt scripts/release.sh X.Y.Z --yes   2. on main: promotes. Checks main is the staged commit, waits for
#                     and checks staging's Packages run (tools/release/staged_run.py), tags that exact commit; release.yml
#                     verifies checksums and attestations, smoke-tests, signs and publishes; then site, feed, packages
#   scripts/release.sh X.Y.Z --rebuild --yes             the old way (fallback): bump pushed to main, the release builds
#                     its packages from the tag (about 40 minutes more)
#   HIGHLIGHTS=f scripts/release.sh X.Y.Z --stage --hotfix vX.Y.W <sha>...   a HOTFIX (docs/releasing.md "Hotfix"): X.Y.Z = the last tag
#                     vX.Y.W + 1; the picked commits (already on main) are cherry-picked -x onto hotfix/X.Y.Z from that tag,
#                     tools/release/hotfix_eligible.py allows only iOS/Android shell, UI, strings, docs and site files, T0 full,
#                     then staging CI + Packages as always; only the PC suite is skipped, and main does not move.
#                     Promote: scripts/release.sh X.Y.Z --yes --hotfix (from that checkout; tags the hotfix head, then
#                     merges hotfix/X.Y.Z into main with --no-ff so the tag is on main)
#   scripts/release.sh X.Y.Z --from site                  resume at a step (after fixing what stopped it)
#   scripts/release.sh X.Y.Z --only replies              one step
#   scripts/release.sh X.Y.Z --only bump --staged        the bump commit only, not pushed (what --stage does first;
#                     RELEASE=X.Y.Z ~/Work/.sf/merge-batch.sh uses it before its own staging run)
#   scripts/release.sh X.Y.Z-beta.N --yes  a beta (also -rc.N): a members-only pre-release in the private repository
#                     sculptforge/sculptforge-insiders, announced in #members (see "Betas" below and docs/releasing.md)
#   scripts/release.sh X.Y.Z-beta.N --on-branch --yes  the same beta from the branch beta/X.Y.Z-beta.N instead of main (docs/releasing.md
#                     "A beta from a branch"): the bump is committed there, the tag carries it, main is never touched
#   scripts/release.sh X.Y.Z-beta.N --on-branch --public --yes  a beta for everybody: a pre-release in the public repository
#                     (never `latest`, no feed); its words are packaging/public-beta-notes.md (docs/releasing.md "A public beta")
#   HIGHLIGHTS=file   the update feed's 3-5 highlight lines (1-5 for a point release X.Y.Z, Z>0), one per line (default: the version's highlight: lines in
#                     What's New and the note fragments, tools/release/assemble_notes.py X.Y.Z --highlights)
#   (the home page's What's New area is written by tools/guide/build_site.py from docs/guide/whats-new.md: the
#   version's ```features block, its tagline and pictures; CARD is no longer used)
#
# Steps: bump check ci tag prep release site aur brew scoop winget omarchy replies sitelive social ideas status (--stage: bump stage)
# prep runs beside the Release build (the tag started it): what needs the tag but none of its assets (AUR PKGBUILD from the source
# tarball, the Omarchy PR bump, the reply drafts, the release card). Anything that points users at a download (the feed and home
# page, AUR/Homebrew/Scoop/winget publishing, the social post) still waits for the published assets; sitelive (the Website
# deploy of the feed, ~10 minutes) runs after the package steps, before the social post.
# bump sets every version file and rebuilds the guide (--stage: committed in the batch; --rebuild: pushed to main;
# promoting: only checks main already has it); check then verifies everything the later steps need, so a release
# either stops in seconds before the tag or runs through to the end.
# Each step looks at the live state first and skips what is already done, so running it again is always safe.
# When something is wrong it stops and prints the fix; fix it, then run again with --from <that step>.
# It never posts issue replies: it writes drafts (release-replies-X.Y.Z.md) that sfmonitor reads and posts.
# Betas (a member perk): steps bump check ci tag release status. bump sets CMakeLists.txt to X.Y.Z with
# SCULPTFORGE_PRERELEASE "beta.N" (the app says "X.Y.Z Beta N"; CHANGELOG, CITATION, metainfo and the home page stay
# at the stable release). release.yml publishes the beta in the private repository $INSIDERS_REPO (members are
# invited by hand) and posts it in #members; nothing public: no GitHub pre-release here, no update feed entry, no
# site, AUR, Homebrew, Scoop, Omarchy, winget or issue replies. The stable release later is plain scripts/release.sh X.Y.Z,
# which clears the prerelease.
# Needs: gh logged in as islandmed (gh auth status), git, curl, python3, sha256sum (or shasum); run it from a clean
# checkout of main. Pushes to main and the tag are made here, so only the release coordinator runs it, after
# the owner's "ship it" for this version.
set -euo pipefail

REPO=islandmed/SculptForge
INSIDERS_REPO=sculptforge/sculptforge-insiders # members' betas (release.yml publishes there with INSIDERS_REPO_TOKEN)
MEMBER_ENV=member-release
AUTHOR_NAME=islandmed
AUTHOR_EMAIL=232726012+islandmed@users.noreply.github.com # never a personal address in outside repos
# The AUR push (step aur) is on once this file exists on the releasing machine (packaging/arch/SUBMIT.md makes it).
AUR_FLAG=${AUR_FLAG:-$HOME/Work/.sf/aur-publish}
AUR_REPO=ssh://aur@aur.archlinux.org/sculptforge.git
# Scoop (step scoop): packaging/scoop/sculptforge.json is the manifest; our own bucket gets a copy once this repository exists
# (ScoopInstaller/Extras, once it accepts the manifest, updates itself from checkver/autoupdate).
SCOOP_BUCKET=islandmed/scoop-sculptforge
OMARCHY_PR=1800
STEPS=(bump check ci tag prep release site aur brew scoop winget omarchy replies sitelive social ideas status)

red() { printf '\033[1;31m%s\033[0m\n' "$*" >&2; }
say() { printf '\033[1m== %s\033[0m\n' "$*"; }
ok() { printf '   ok: %s\n' "$*"; }
# resume STEP: the exact command that continues at STEP, with this run's HIGHLIGHTS, BUILD_DIR and --yes (a stopped
# release is one the owner already said ship it for; without --yes, step tag would stop again at "not confirmed").
resume() {
    printf '%s%sscripts/release.sh %s%s --from %s --yes' "${HIGHLIGHTS_GIVEN:+HIGHLIGHTS=$HIGHLIGHTS_GIVEN }" \
        "${BUILD_DIR:+BUILD_DIR=$BUILD_DIR }" "$V" "${MODE_FLAG:-}" "$1"
}
# die "what is wrong" "the exact fix"
die() {
    red "STOPPED at step '$CURRENT': $1"
    printf '   fix: %s\n' "$2" >&2
    printf '   then: %s\n' "$(resume "$CURRENT")" >&2
    exit 1
}
sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
# lockretry CMD...: CMD again once, 3 s later, when it failed only on a git lock another worktree held (0.11.9: a batch
# merge's MERGE_RR.lock stopped the site step). Its output goes to stderr.
lockretry() {
    local out rc
    out=$("$@" 2>&1) && rc=0 || rc=$?
    if [ $rc -ne 0 ] && grep -Eq '\.lock.*: File exists|Unable to create .*\.lock' <<<"$out"; then
        echo "   a git lock was held (another worktree?): trying again in 3 s" >&2
        sleep 3
        out=$("$@" 2>&1) && rc=0 || rc=$?
    fi
    [ -z "$out" ] || printf '%s\n' "$out" >&2
    return $rc
}
commit() { lockretry git -c user.name="$AUTHOR_NAME" -c user.email="$AUTHOR_EMAIL" commit -q "$@"; }
gitp() { lockretry git -c credential.helper= -c credential.helper='!gh auth git-credential' "$@"; }
confirm() {
    [ -n "${YES:-}" ] && return 0
    read -r -p "$1 [y/N] " a
    [ "$a" = y ] || [ "$a" = Y ]
}

ARGS=("$@")
V=${1:-}
[[ "$V" =~ ^([0-9]+\.[0-9]+\.[0-9]+)(-((beta|rc)\.[0-9]+))?$ ]] ||
    { echo "usage: scripts/release.sh X.Y.Z[-beta.N|-rc.N] [--stage | --rebuild] [--from STEP | --only STEP] [--yes] [--staged]"; exit 2; }
BASE=${BASH_REMATCH[1]} PRE=${BASH_REMATCH[3]} # 0.11.0-beta.1: BASE 0.11.0, PRE beta.1; a stable release: PRE ""
[ -z "$PRE" ] || STEPS=(bump check ci tag release status)
RELEASE_REPO=$REPO; [ -z "$PRE" ] || RELEASE_REPO=$INSIDERS_REPO # where release.yml publishes this version
shift
FROM=bump ONLY= STAGED= MODE=promote MODE_FLAG= HOTFIX= HOT_TAG= HOT_SHAS=() ONBRANCH= PUBLIC=
while [ $# -gt 0 ]; do
    case $1 in
        --from) FROM=$2; shift 2 ;;
        --only) ONLY=$2; shift 2 ;;
        --yes) YES=1; shift ;;
        --staged) STAGED=1; shift ;;
        --on-branch) ONBRANCH=1; shift ;;
        --public) PUBLIC=1; shift ;;
        --stage) [ $MODE = promote ] || { echo "--stage and --rebuild exclude each other"; exit 2; }; MODE=stage MODE_FLAG=" --stage" STAGED=1 STEPS=(bump stage); shift ;;
        --hotfix) HOTFIX=1; shift
            if [[ ${1:-} =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]; then HOT_TAG=$1; shift; fi
            while [ $# -gt 0 ] && [[ $1 != -* ]]; do HOT_SHAS+=("$1"); shift; done ;;
        --rebuild) [ $MODE = promote ] || { echo "--stage and --rebuild exclude each other"; exit 2; }; MODE=rebuild MODE_FLAG=" --rebuild"; shift ;;
        *) echo "unknown argument $1"; exit 2 ;;
    esac
done
# --on-branch: a beta whose code isn't on main (12-23: the members' preview of the new brush work). It has no staged packages, so
# release.yml builds them from the tag, as with --rebuild. It never pushes main and takes neither lock: a stable release may run beside it.
if [ -n "$ONBRANCH" ]; then
    [ -n "$PRE" ] || { echo "--on-branch is for a beta (X.Y.Z-beta.N): a stable release is main's"; exit 2; }
    [ $MODE = promote ] && [ -z "$HOTFIX$STAGED" ] || { echo "--on-branch goes with none of --stage, --staged, --rebuild, --hotfix"; exit 2; }
    MODE=rebuild MODE_FLAG=" --on-branch"
fi
# --public: that beta is a pre-release in the public repository instead of the members' one. release.yml decides by the tagged commit's
# packaging/public-beta-notes.md, so the flag and the file must agree (public_agrees): neither alone publishes anything in public.
if [ -n "$PUBLIC" ]; then
    [ -n "$ONBRANCH" ] || { echo "--public goes with --on-branch (a public beta is tagged on its own branch)"; exit 2; }
    RELEASE_REPO=$REPO MODE_FLAG+=" --public"
fi
# --hotfix: the same release from a branch of the last tag (hotfix/X.Y.Z), never a beta, never --rebuild, a patch bump only.
if [ -n "$HOTFIX" ]; then
    [ -z "$PRE" ] || { echo "--hotfix is for a stable X.Y.Z, not a beta"; exit 2; }
    [ $MODE != rebuild ] || { echo "--hotfix and --rebuild exclude each other (a hotfix promotes the packages staging built)"; exit 2; }
    [ "${BASE##*.}" != 0 ] || { echo "--hotfix: $V is a minor or major release (patch 0): use the full train"; exit 2; }
    prev=${BASE%.*}.$((${BASE##*.} - 1))
    [ -z "$HOT_TAG" ] || [ "$HOT_TAG" = "v$prev" ] ||
        { echo "--hotfix: $V must follow the last tag v$prev in the same X.Y (given $HOT_TAG): a minor or major release takes the full train"; exit 2; }
    HOT_TAG=v$prev
    if [ $MODE = stage ]; then
        [ "$FROM" != bump ] || [ -n "$ONLY" ] || FROM=pick
        [ ${#HOT_SHAS[@]} -gt 0 ] || [ "${ONLY:-$FROM}" != pick ] ||
            { echo "usage: scripts/release.sh $V --stage --hotfix $HOT_TAG <sha>... (commits already on main, in order)"; exit 2; }
    else
        [ ${#HOT_SHAS[@]} -eq 0 ] || { echo "--hotfix <sha>... goes with --stage (the picks are made there); promoting takes just --hotfix"; exit 2; }
        STEPS=(bump check ci tag merge prep release site aur brew scoop winget omarchy replies sitelive social ideas status)
    fi
    [ $MODE != stage ] || STEPS=(pick bump stage)
    MODE_FLAG+=" --hotfix" # (resume names the picks too: step pick needs them again)
    [ ${#HOT_SHAS[@]} -eq 0 ] || MODE_FLAG+=" $HOT_TAG ${HOT_SHAS[*]}"
    # The script re-runs from a copy: the hotfix checkout is a branch of an older tag, and switching to it (or, promoting, to the
    # merged main) rewrites scripts/release.sh under the running bash. The eligibility tool is copied from the invoking checkout too:
    # the policy that judges a hotfix is the current one, not the old tag's.
    if [ -z "${SF_RELEASE_REEXEC:-}" ]; then
        self=$(mktemp -d)
        cp "$0" "$self/release.sh"
        mkdir "$self/tools"
        for f in hotfix_eligible.py paperwork_only.py; do cp "$(git rev-parse --show-toplevel)/tools/release/$f" "$self/tools/" 2>/dev/null || true; done
        mkdir -p "$self/ci" && cp "$(git rev-parse --show-toplevel)/tools/ci/site_lane.txt" "$self/ci/" 2>/dev/null || true
        SF_RELEASE_REEXEC=$self exec bash "$self/release.sh" "${ARGS[@]}"
    fi
fi
[[ " ${STEPS[*]} " == *" ${ONLY:-$FROM} "* ]] || { echo "unknown step ${ONLY:-$FROM}; steps: ${STEPS[*]}"; exit 2; }
[ -z "$STAGED" ] || [ "$ONLY" = bump ] || [ $MODE = stage ] || { echo "--staged goes with --only bump (the later steps run on main after it lands)"; exit 2; }
T=v$V
TODAY=$(date +%F)
CURRENT=setup
# HIGHLIGHTS may be relative to where the script was started; the script works from the top of the checkout.
case ${HIGHLIGHTS:-} in ''|/*) ;; *) HIGHLIGHTS=$PWD/$HIGHLIGHTS ;; esac
HIGHLIGHTS_GIVEN=${HIGHLIGHTS:-} # preflight may fill HIGHLIGHTS with a file of its own; resume names only this one
work=$(mktemp -d)
cd "$(git rev-parse --show-toplevel)"
HOT_TOOLS=
if [ -n "${SF_RELEASE_REEXEC:-}" ]; then # the invoking checkout's eligibility tool (see --hotfix above); the running script's own copy can go
    mv "$SF_RELEASE_REEXEC" "$work/hotfix" && rm -rf "$SF_RELEASE_REEXEC"
    HOT_TOOLS=$work/hotfix/tools
fi
# Promoting holds main still: the next batch may stage meanwhile (CI, packages, T1), and only its last move, main's
# fast-forward (scripts/merge-queue.sh staging), waits for this lock, so the steps after the tag see this version's
# main (docs/design/release-lanes.md §3). Per machine (the git common dir: releases and batches run in the main checkout
# and its worktrees on one machine). "pid start-time version": a crashed promote's lock, or its pid reused by another
# process (a different start time), doesn't count.
PROMOTE_LOCK="$(git rev-parse --git-common-dir)/sf-promoting"
# Staging holds main the same way while it runs (sf-staging, same format): the queue's auto-merges and site-lane pushes
# wait for it, so a green stage doesn't end in "main moved" (0.11.14: a queue.html edit restarted the stage).
STAGING_LOCK="$(git rev-parse --git-common-dir)/sf-staging"
# Releases go out in batches (owner 12-21): no stage and no new tag of any version, hotfixes and betas too, without input's go for that
# version. The go is a file input writes, one line "input: <why>"; nobody else writes it. A stage asks before the locks and hold-main, step
# tag again (a bump landed with --only bump --staged, or a beta, never went through --stage). SF_BATCH_GO: the folder (tests).
# A go is good for one staged commit (12-22: a second cut of 0.16.22 started from a go its stage had already used). Right before the push
# to staging it moves to used/X.Y.Z and gets "staged: <sha> <date>"; a restage appends, nothing is ever overwritten. The commit staged
# last may be staged again and tagged with that record; any other commit needs a new go. Without a stage the tag uses the go up
# ("tagged: <sha>"). Input withdraws a go by deleting the file, used or not.
BATCH_GO=${SF_BATCH_GO:-$HOME/Work/.sf/state/batch-go}
go_unused() { grep -qE '^input: *[^ ]' "$BATCH_GO/$V" 2>/dev/null; }
go_last() { sed -nE 's/^(staged|tagged): ([0-9a-f]{40,64})( .*)?$/\2/p' "$BATCH_GO/used/$V" 2>/dev/null | tail -1 || true; } # the commit the used go stands for
go_refuse() { # go_refuse SHA
    local last
    last=$(go_last)
    if [ -n "$last" ]; then
        printf '%s\n' "no go for $V at ${1:0:8}: input's go was used for ${last:0:8} ($BATCH_GO/used/$V), and another commit needs a new one" \
            "  stage or tag ${last:0:8} itself, or ask input for a new go ($BATCH_GO/$V)" >&2
    else
        printf '%s\n' "no go for $V: releases go out in batches, when input says so ($BATCH_GO/$V is missing or has no \"input: <why>\" line; input withdraws a go by deleting it, there or in used/)" \
            "  approved branches keep landing on main without a release; ask input (a crash, lost work, a security hole or a store blocker can't wait)" >&2
    fi
}
# go_use SHA WORD: uses the go up for SHA (WORD: staged or tagged). Fails, with the reason, when there is none for SHA or it can't be written down.
# merge-queue.sh calls it through before_staging_push, so it prints and returns, never exits.
go_use() {
    local used="$BATCH_GO/used/$V" new
    if go_unused; then
        new="$used.new.$$"
        { mkdir -p "$BATCH_GO/used" && mv "$BATCH_GO/$V" "$new" && { [ ! -s "$used" ] || [ -z "$(tail -c1 "$used")" ] || echo >> "$used"; } &&
            cat "$new" >> "$used" && { [ -z "$(tail -c1 "$used")" ] || echo >> "$used"; } && rm -f "$new"; } ||
            { echo "input's go for $V could not be moved to $used: fix that folder$([ ! -e "$new" ] || echo ", then mv $new $BATCH_GO/$V")" >&2; return 1; }
    elif [ "$(go_last)" != "$1" ]; then
        go_refuse "$1"; return 1
    fi
    printf '%s: %s %s\n' "$2" "$1" "$(date '+%F %H:%M')" >> "$used" && [ "$(go_last)" = "$1" ] ||
        { echo "$used could not be written: ${1:0:8} is not on record as $2" >&2; return 1; }
}
before_staging_push() { go_use "$1" staged; } # exported to scripts/merge-queue.sh
# go_landed SHA: while an earlier version was promoted, main got its paperwork, and the queue landed SHA merged with that (checked there:
# paperwork only). Main, which the promote tags, is then that merge: on record too, after the same check. A branch landed on top is refused.
go_landed() {
    local c
    git fetch -q origin main && c=$(git rev-parse origin/main) || { echo "origin/main could not be read" >&2; return 1; }
    [ "$c" != "$1" ] && [ "$(git rev-parse -q --verify "$c^1")" = "$1" ] && git rev-parse -q --verify "$c^2" >/dev/null || return 0
    python3 tools/release/paperwork_only.py --post-tag "$1" "$c" >&2 ||
        { echo "main ${c:0:8} is a merge on the staged ${1:0:8} that brings more than release paperwork (above)" >&2; return 1; }
    printf 'staged: %s %s (%s + the paperwork main got meanwhile)\n' "$c" "$(date '+%F %H:%M')" "${1:0:8}" >> "$BATCH_GO/used/$V" && [ "$(go_last)" = "$c" ] ||
        { echo "$BATCH_GO/used/$V could not be written" >&2; return 1; }
}
stage_go() { # before the locks: an unused go, or a restage of the commit staged last (go_use asks again at the push)
    local head
    if go_unused; then echo "   go for $V: $(grep -m1 -E '^input: ' "$BATCH_GO/$V")"; return; fi
    head=$(git rev-parse HEAD)
    [ -z "$HOTFIX" ] || head=$(git rev-parse -q --verify "refs/heads/hotfix/$V" || echo "$head")
    [ "$(go_last)" = "$head" ] || { go_refuse "$head"; exit 2; }
    echo "   go for $V: used for ${head:0:8}, which is staged again"
}
tag_go() { # tag_go SHA: the commit staged last, or an unused go for a commit that was never staged and then replaced
    if [ "$(go_last)" = "$1" ]; then echo "   go for $V: used for ${1:0:8}"; return; fi
    go_unused && ! grep -qE "^staged: $1( |\$)" "$BATCH_GO/used/$V" 2>/dev/null || { go_refuse "$1"; exit 2; }
    echo "   go for $V: $(grep -m1 -E '^input: ' "$BATCH_GO/$V")"
}
[ $MODE != stage ] || stage_go
if [ $MODE != stage ] && [ -z "$STAGED$ONBRANCH" ]; then
    echo "$$ $(cut -d' ' -f22 /proc/$$/stat 2>/dev/null || echo 0) $V" > "$PROMOTE_LOCK"
    trap 'rm -rf "$work"; [ "$(cut -d" " -f1 "$PROMOTE_LOCK" 2>/dev/null)" = $$ ] && rm -f "$PROMOTE_LOCK"' EXIT
elif [ $MODE = stage ]; then
    echo "$$ $(cut -d' ' -f22 /proc/$$/stat 2>/dev/null || echo 0) $V" > "$STAGING_LOCK"
    trap 'stage_exit $?' EXIT
else
    trap 'rm -rf "$work"' EXIT
fi

# hold-main (~/Work/.sf/hold-main): the one file sitepush.sh and queue-merge.sh check before they move main. --stage sets it at
# its start and keeps it past the stage (main is the staged commit until the promote tags it: a site push between the two
# restarted the 0.14.1 stage 13:29 -> 14:16); the promote that finishes (--yes, run to its last step) lifts it. A hold someone else
# set by hand (no "who: release.sh" line) is never replaced or lifted here. SF_HOLD_MAIN overrides the path (tests).
HOLD_MAIN=${SF_HOLD_MAIN:-$HOME/Work/.sf/hold-main}
hold_is_release() { grep -q '^who: release.sh' "$HOLD_MAIN" 2>/dev/null; }
hold_is_queue() { grep -q '^who: merge-queue.sh staging' "$HOLD_MAIN" 2>/dev/null; } # a landing's CI-window hold: the stage takes it over
hold_main_set() {
    if [ -e "$HOLD_MAIN" ] && ! hold_is_release && ! hold_is_queue; then
        echo "   hold-main: already set by hand ($(head -1 "$HOLD_MAIN" 2>/dev/null)); left as it is, lift it yourself after the promote" >&2
        return 0
    fi
    mkdir -p "$(dirname "$HOLD_MAIN")"
    printf 'who: release.sh --stage %s (pid %s, %s@%s)\nwhy: SculptForge %s is staged or staging: main must not move until it is promoted and verified\nsince: %s\nlift: scripts/release.sh %s --yes lifts it when the promote is done; abandoned stage: rm %s\n' \
        "$V" "$$" "$(id -un)" "$(hostname -s 2>/dev/null || echo host)" "$V" "$(date '+%F %H:%M')" "$V" "$HOLD_MAIN" > "$HOLD_MAIN.$$" &&
        mv "$HOLD_MAIN.$$" "$HOLD_MAIN"
}
# Lifted only when it is this release's own hold (a stage of another version, or a hand-set hold, stays).
hold_main_lift() {
    hold_is_release && grep -q "^who: release.sh --stage $V " "$HOLD_MAIN" || return 0
    rm -f "$HOLD_MAIN" && ok "hold-main lifted: main is free again (site pushes and the queue may move it)"
}
# The stage's EXIT trap: frees its lock; a stage that did not finish leaves hold-main in place and says how to lift it.
stage_exit() {
    local rc=$1
    rm -rf "$work"
    [ -z "${MAC_TIMING_SHA:-}" ] || tools/release/mac_timing.sh abort "$MAC_TIMING_SHA" | sed 's/^/   /' >&2 # (a stage that died before its verdict)
    [ "$(cut -d" " -f1 "$STAGING_LOCK" 2>/dev/null)" = $$ ] && rm -f "$STAGING_LOCK"
    if [ "$rc" != 0 ] && [ -z "$HOTFIX" ] && hold_is_release; then
        printf '\033[1;31m%s\033[0m\n' "hold-main stays set (main must not move under an unfinished stage of $V): fix it and run the stage again; to give up on $V: rm $HOLD_MAIN" >&2
    fi
    return 0
}
[ $MODE != stage ] || [ -n "$HOTFIX" ] || hold_main_set # (a hotfix stage never moves main: only the staging lock)

# --- helpers that steps share -------------------------------------------------------------------------------------

on_main() {
    if [ -n "$HOTFIX" ]; then on_hotfix; return; fi
    if [ -n "$ONBRANCH" ]; then on_beta_branch; return; fi
    [ "$(git rev-parse --abbrev-ref HEAD)" = main ] || die "this checkout is on $(git rev-parse --abbrev-ref HEAD)" "git switch main (or run from the main worktree)"
    [ -z "$(git status --porcelain --untracked-files=no)" ] || die "uncommitted changes" "commit or stash them first (git status)"
    git fetch -q origin main --tags
    git merge -q --ff-only origin/main 2>/dev/null || die "main has diverged from origin/main" "git log --oneline origin/main...main, then rebase or reset"
}
# --on-branch: this checkout is on beta/X.Y.Z-beta.N. It contains the last stable release and has a higher version (a beta of the same
# version counts as older: the app would offer its members the stable one, without what the beta is for).
on_beta_branch() {
    local last
    [ "$(git rev-parse --abbrev-ref HEAD)" = "beta/$V" ] || die "this checkout is on $(git rev-parse --abbrev-ref HEAD), not beta/$V" "git switch -c beta/$V <the tested commit> (in a worktree of its own)"
    [ -z "$(git status --porcelain --untracked-files=no)" ] || die "uncommitted changes" "commit or stash them first (git status)"
    git fetch -q origin main --tags
    last=$(git tag -l 'v[0-9]*.[0-9]*.[0-9]*' | grep -xE 'v[0-9]+\.[0-9]+\.[0-9]+' | sort -V | tail -1)
    [ -n "$last" ] || return 0
    [ "$last" != "v$BASE" ] && [ "$(printf '%s\n' "$last" "v$BASE" | sort -V | tail -1)" = "v$BASE" ] ||
        die "$V is not newer than the stable $last: the app would offer members $last instead" "take a higher version"
    git merge-base --is-ancestor "$last" HEAD || die "beta/$V does not contain the last stable release $last" "git merge $last"
}
# public_agrees: --public and the notes file of this very version, both or neither.
public_agrees() {
    local first
    first=$(git show HEAD:packaging/public-beta-notes.md 2>/dev/null | head -1 || true)
    if [ -n "$PUBLIC" ]; then
        [ "$first" = "<!-- public beta $V -->" ] || die "packaging/public-beta-notes.md is not this beta's (its first line must be: <!-- public beta $V -->)" "write the notes the owner has approved below that line, commit them on beta/$V"
        [ -n "$(git show HEAD:packaging/public-beta-notes.md | tail -n +2 | tr -d '[:space:]')" ] || die "packaging/public-beta-notes.md has no text" "write the notes the owner has approved, commit"
        # These words may change after the matrix (paperwork_only.py), so they are read here: placeholders, and the trademark check.
        ! git show HEAD:packaging/public-beta-notes.md | grep -nE '\b(TODO|TBD|FIXME|XXX|OWNER)\b|\{\{' >"$work/notes-left" ||
            die "packaging/public-beta-notes.md still has a placeholder: $(head -1 "$work/notes-left")" "finish the notes, commit"
        python3 tools/check_marks.py >"$work/marks" 2>&1 || die "tools/check_marks.py: $(head -3 "$work/marks" | cut -c1-200 | paste -sd'|')" "reword it (docs/legal/trademarks.md), commit"
    else
        [ "$first" != "<!-- public beta $V -->" ] || die "packaging/public-beta-notes.md makes $V a PUBLIC beta, but --public is missing" "run it with --on-branch --public, or remove that file from beta/$V for a members' beta"
    fi
}
# branch_ci SHA: the full matrix of ci.yml passed on SHA's tree, or on a commit before it on this branch that SHA differs from only by
# release paperwork (the bump, or the merge of a stable tag whose code the branch had already). Prints "<commit> <run>".
branch_ci() {
    local sha=$1 c out
    for c in "$sha" $(git rev-list --first-parent -n 8 "$sha~1" 2>/dev/null); do
        [ "$c" = "$sha" ] || python3 tools/release/paperwork_only.py "$c" "$sha" >/dev/null 2>&1 || return 1
        out=$(REPO=$REPO python3 tools/ci/full_reuse.py --sha "$c" --repo "$REPO" 2>/dev/null) && { echo "${c:0:8} $(head -1 <<<"$out")"; return 0; }
    done
    return 1
}
# --hotfix: this checkout is on hotfix/X.Y.Z, a branch of the last tag. Until step merge has landed it on main it is NOT main (the
# steps up to merge work on it as it is); after it, this branch is main's tip (step merge moved it there) and on_main's fast-forward
# keeps it so, which is all the lockstep steps need: they commit on it and push HEAD:main like any release's.
on_hotfix() {
    [ "$(git rev-parse --abbrev-ref HEAD)" = "hotfix/$V" ] || die "this checkout is on $(git rev-parse --abbrev-ref HEAD), not hotfix/$V" "git switch hotfix/$V (the worktree the --stage made it in)"
    [ -z "$(git status --porcelain --untracked-files=no)" ] || die "uncommitted changes" "commit or stash them first (git status)"
    git fetch -q origin main --tags
    git fetch -q origin staging 2>/dev/null || true
    if git merge-base --is-ancestor HEAD origin/main; then
        git merge -q --ff-only origin/main 2>/dev/null || die "main is not a fast-forward of the merged hotfix" "git log --oneline origin/main...HEAD"
        return
    fi
    case $CURRENT in bump|check|ci|tag|merge) return ;; esac
    die "hotfix/$V is not on main yet" "$(resume merge)"
}
push_main() {
    [ -z "$ONBRANCH" ] || die "a beta from a branch never pushes main" "this is a fault in scripts/release.sh: report it"
    gitp push -q origin HEAD:main || die "push to main refused" "git pull --rebase origin main, check the result, run again"
}
# min_assets: the fewest assets a finished release has. A stable release has about 46; a beta 28 (no store or package
# extras; 0.12.14-beta.1 stopped at the stable floor of 30, so its APKs went on by hand); a public beta 8: six files, sums, signature.
min_assets() { if [ -n "${PUBLIC:-}" ]; then echo 8; elif [ -n "$PRE" ]; then echo 26; else echo 30; fi; }
release_ready() {
    gh release view "$T" -R "$RELEASE_REPO" --json assets -q '.assets[].name' > "$work/assets" 2>/dev/null ||
        die "no GitHub release $T yet" "run the earlier steps: $(resume tag)"
    grep -qx SHA256SUMS.txt "$work/assets" || die "release $T has no SHA256SUMS.txt (unfinished)" "re-run the Release workflow: gh workflow run release.yml -R $REPO --ref $T -f tag=$T"
    # One-click update (src/core/SelfUpdate.h): once the app has a key, every release must carry the signature.
    if grep -q 'kUpdatePublicKeyHex = "[0-9a-f]\{64\}"' src/core/SelfUpdate.h 2>/dev/null; then
        grep -qx SHA256SUMS.txt.sig "$work/assets" || die "release $T has no SHA256SUMS.txt.sig: apps can't update to it in one click" "check the UPDATE_SIGNING_KEY secret, then re-run the Release workflow: gh workflow run release.yml -R $REPO --ref $T -f tag=$T"
    fi
    # install/install.sh and install.ps1 (served from raw main) fetch from releases/latest: every name must be here (#159).
    # Not for a beta: it is never releases/latest of the public repository, and its files carry the base version's names
    # (0.12.13-beta.1 stopped here, so its APKs had to go on by hand).
    [ -z "$PRE" ] || return 0
    local out
    out=$(python3 tools/release/check_install_assets.py --version "$V" --assets "$work/assets" 2>&1) ||
        die "$out" "fix the asset names in install/ (site lane, merges at once) or re-run the Release workflow if an upload is missing"
}
# Downloads one release asset and checks it against SHA256SUMS.txt with a checksum computed here. Prints the sum.
asset_sha() {
    [ -f "$work/SHA256SUMS.txt" ] || gh release download "$T" -R "$REPO" -p SHA256SUMS.txt -D "$work" >/dev/null
    gh release download "$T" -R "$REPO" -p "$1" -D "$work" --clobber >/dev/null
    local mine listed
    mine=$(sha256 "$work/$1")
    listed=$(awk -v f="$1" '$2 == f || $2 == "*"f { print $1 }' "$work/SHA256SUMS.txt")
    [ "$mine" = "$listed" ] || die "$1: computed $mine, SHA256SUMS.txt says ${listed:-nothing}" "investigate before publishing anything; re-run the Release workflow if an upload was cut short"
    echo "$mine"
}
tarball_sha() {
    curl -fsSL "https://github.com/$REPO/archive/refs/tags/$T.tar.gz" -o "$work/src.tar.gz" ||
        die "can't download the $T source tarball" "check that the tag is pushed: git ls-remote origin $T"
    sha256 "$work/src.tar.gz"
}
# server_error < log: the log shows an HTTP 5xx answer (curl, git, uv, flatpak-builder, FetchContent phrasings).
server_error() {
    grep -Eiq '(HTTP/[0-9.]+|HTTP status code|status code:?|error:|returned error:|response code) ?5[0-9]{2}\b|\b50[234] (Gateway Time-?out|Bad Gateway|Service Unavailable)\b'
}
# gh_watch ID: waits for a run to finish through ~/Work/.sf/gh-wait.sh (the ci-status branch by git, else one cached conditional API
# read shared by every agent; 11-11 per-agent polls used the whole 5000-call hourly budget and blocked 0.12.6). Exit 0 = success.
gh_watch() {
    if [ -x "$HOME/Work/.sf/gh-wait.sh" ]; then "$HOME/Work/.sf/gh-wait.sh" "$1" "$REPO"; else gh run watch "$1" -R "$REPO" --exit-status -i 120; fi
}
# run_failed_where ID: "job: step; job: step" for the failed jobs ("(runner/setup)": died before any step failed, e.g. runner lost).
run_failed_where() {
    gh run view "$1" -R "$REPO" --json jobs -q '[.jobs[] | select(.conclusion=="failure" or .conclusion=="cancelled") | .name as $j | ([.steps[]? | select(.conclusion=="failure") | .name] | (if length==0 then ["(runner/setup)"] else . end)[] | "\($j): \(.)")] | join("; ")' 2>/dev/null
}
# flaky_note TEST WHERE: TEST failed, then passed on the stage's one rerun. One line here and one row in ~/Work/.sf/logs/flaky.md (the
# stage summary reads them back); the second rerun of a test within 7 days puts it at the top of that file for a fix owner.
flaky_note() {
    local rep
    echo "   flaky: $1 passed on rerun ($2)" >&2
    rep=$(python3 "$PWD/tools/release/flaky_log.py" add --log "$HOME/Work/.sf/logs/flaky.md" \
        --test "$1" --where "$2" --sha "$(git rev-parse --short HEAD 2>/dev/null)" --version "${V:-}" 2>/dev/null) || return 0
    [ -z "$rep" ] || echo "   $rep: now at the top of ~/Work/.sf/logs/flaky.md for a fix owner" >&2
}
# infra_rerun ID KIND WHERE NAMES: the one rerun of a failed run's failed jobs (KIND setup|test; NAMES = the tests that failed first),
# logged in ~/Work/.sf/logs/infra-retries.log. After a test rerun: green = every name logged by flaky_note; red again = named, not flaky.
infra_rerun() {
    local id=$1 kind=$2 where=$3 names=$4 n1 t log=$HOME/Work/.sf/logs/infra-retries.log
    echo "   run $id failed in a $kind step (${where:-unknown}${names:+; failed first: $(tr '\n' ' ' <<<"$names")}): rerunning its failed jobs once" >&2
    mkdir -p "$(dirname "$log")" && printf '%s\trelease.sh\t%s\t%s\trerun\t%s\n' "$(date '+%F %H:%M')" "$id" "$V" "$kind: $where" >> "$log"
    n1=$("$HOME/Work/.sf/gh-wait.sh" --lines "$id" 2>/dev/null || echo 0)
    gh run rerun "$id" --failed -R "$REPO" >/dev/null 2>&1 || return 1
    sleep 20
    SF_GH_WAIT_SKIP=${n1:-0} gh_watch "$id" >/dev/null 2>&1 || true
    [ $kind = test ] || return 0
    if [ "$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion 2>/dev/null)" = success ]; then
        for t in ${names:-unnamed-test-step}; do flaky_note "$t" "CI run $id, job rerun"; done
    else
        echo "   still red after the rerun, so not flaky: $(gh run view "$id" -R "$REPO" --log-failed 2>/dev/null | grep -oE '(FAILED|TIMEOUT): [A-Za-z0-9_:.-]+' | sort -u | tr '\n' ' ')" >&2
    fi
}
# infra_retry ID: after a FAILED run, when a setup step broke (apt, network, DNS, checkout, cache, runner lost), the failed log shows an
# HTTP 5xx / DNS error, or a test step failed: rerun its failed jobs ONCE (infra_rerun), wait for the rerun. Returns 0 when it
# reran (read the conclusion again), 1 when the failure is not retried (INFRA_WHERE says where it failed).
infra_retry() {
    local id=$1
    INFRA_WHERE=$(run_failed_where "$id")
    # A cancelled run was stopped on purpose (someone, or a newer push): never rerun it.
    [ "$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion 2>/dev/null)" = cancelled ] && { INFRA_WHERE="cancelled: $INFRA_WHERE"; return 1; }
    # A test that crashed is red whatever a retry says (tools/test/run.py's CRASHED line): a rerun could only hide it.
    local crashed; crashed=$(gh run view "$id" -R "$REPO" --log-failed 2>/dev/null | sed -nE 's/.*CRASHED: ([^ ]+ \(.+\)): crashed, .*: RED.*/\1/p' | sort -u | paste -sd, -) || true
    [ -z "$crashed" ] || { INFRA_WHERE="crashed: $crashed; $INFRA_WHERE"; return 1; }
    if grep -Eiq '(^|: )(Set up|Install|Download|Run actions/|Configure cache|Compiler cache|Initialize|Complete job|\(runner/setup\))' <<<"$INFRA_WHERE" ||
       gh run view "$id" -R "$REPO" --log-failed 2>/dev/null | grep -Eiq 'Temporary failure (in name )?resolving|Could not resolve|Failed to fetch|Unable to connect|Connection (timed out|reset)|runner .*lost|lost communication|shutdown signal' ||
       gh run view "$id" -R "$REPO" --log-failed 2>/dev/null | server_error; then
        infra_rerun "$id" setup "$INFRA_WHERE" "" || return 1
        return 0
    fi
    # A test step failed (run.py already reran the failed tests inside the job): the job's one rerun, then red naming the test.
    if grep -Eq ': Test' <<<"$INFRA_WHERE"; then
        infra_rerun "$id" test "$INFRA_WHERE" "$(gh run view "$id" -R "$REPO" --log-failed 2>/dev/null |
            grep -oE 'rerunning [0-9]+ failed test\(s\) once: .*' | sed 's/^[^:]*: //' | tr ' ' '\n' | sort -u)" || return 1
        return 0
    fi
    return 1
}
# Successful run of a workflow on a push to main for a commit; waits for one in progress. The third argument is how
# many 10-second tries a just-pushed commit's run gets to appear (default 1).
wait_run() {
    local wf=$1 sha=$2 tries=${3:-1} id="" status conclusion rerun_done=""
    while :; do
        id=$(gh run list -R "$REPO" -w "$wf" -c "$sha" -e push -b main -L 1 --json databaseId -q '.[0].databaseId')
        tries=$((tries - 1))
        if [ -n "$id" ] || [ "$tries" -le 0 ]; then break; fi
        sleep 10
    done
    [ -n "$id" ] || return 1
    status=$(gh run view "$id" -R "$REPO" --json status -q .status)
    if [ "$status" != completed ]; then
        echo "   waiting for $wf run $id ..." >&2
        gh_watch "$id" >/dev/null || true
    fi
    conclusion=$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion)
    # A job that died in a setup step (apt mirror DNS 11-11, a GitHub/CDN 5xx 0.11.1: seven 504s in Packages) is rerun once, then judged.
    if [ "$conclusion" = failure ] && [ -z "$rerun_done" ] && infra_retry "$id"; then
        rerun_done=1
        conclusion=$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion)
    fi
    [ "$conclusion" = success ] ||
        die "$wf run $id on $sha: $conclusion, failed: $(run_failed_where "$id") (https://github.com/$REPO/actions/runs/$id)" \
            "fix it on a branch, merge to main, then start again from step check (or re-run the run if it was a runner hiccup: gh run rerun $id --failed -R $REPO)"
    echo "$id"
}
# ci_reused SHA: prints "<ancestor> <run id>" when SHA differs from a main commit with a successful CI push run only by
# release paperwork (the bump commit: tools/release/paperwork_only.py checks the exact files and lines), so its CI
# stands for SHA and the release doesn't wait 20 minutes for the same answer. Fails safe: anything else, keep waiting.
# The same rule is in release.yml (job locate), which then promotes SHA's own Packages run.
ci_reused() {
    local sha=$1 c id
    for c in $(git rev-list --first-parent -n 8 "$sha~1" 2>/dev/null); do
        python3 tools/release/paperwork_only.py "$c" "$sha" >/dev/null 2>&1 || return 1
        id=$(gh run list -R "$REPO" -w ci.yml -c "$c" -e push -b main -L 1 --json databaseId -q '.[0].databaseId' 2>/dev/null)
        [ -n "$id" ] || continue
        if [ "$(gh run view "$id" -R "$REPO" --json status -q .status)" != completed ]; then
            echo "   waiting for ci.yml run $id on ${c:0:8} (the commit before the bump) ..." >&2
            gh_watch "$id" >/dev/null 2>&1 || true
        fi
        [ "$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion)" = success ] && { echo "${c:0:8} $id"; return 0; }
    done
    return 1
}
# t1_reused SHA: prints the commit before the bump whose full suite t1.sh logged green (T1_GREEN, "date<TAB>sha<TAB>green"
# lines) when SHA differs from it only by release paperwork. Fails safe: no log, no entry, anything else changed: run T1.
T1_GREEN=${SF_T1_GREEN:-$HOME/Work/.sf/t1/green.tsv}
t1_reused() {
    local sha=$1 c
    [ -f "$T1_GREEN" ] || return 1
    for c in $(git rev-list --first-parent -n 8 "$sha~1" 2>/dev/null); do
        python3 tools/release/paperwork_only.py "$c" "$sha" >/dev/null 2>&1 || return 1
        awk -F'\t' -v s="$c" '$2 == s && $3 == "green" { found = 1 } END { exit !found }' "$T1_GREEN" && { echo "$c"; return 0; }
    done
    return 1
}
# wait_live URL TEXT SECONDS: true once the live page contains TEXT. Pages deploys lag, so it polls every 15 s.
# grep reads the whole page: grep -q would close the pipe early and curl would fail under pipefail.
wait_live() {
    local end=$((SECONDS + $3))
    while :; do
        curl -fsSL "$1?$(date +%s)" 2>/dev/null | grep -F -- "$2" >/dev/null && return 0
        [ "$SECONDS" -lt "$end" ] || return 1
        sleep 15
    done
}
# gh_file OWNER/REPO PATH [REF]: a file's contents from GitHub ("" when it can't be read).
gh_file() { gh api "repos/$1/contents/$2${3:+?ref=$3}" -q .content 2>/dev/null | base64 -d 2>/dev/null || true; }

# bumped: CMakeLists.txt (and for a stable release CHANGELOG) already say this version: step bump has been made.
bumped() {
    grep -q "^project(SculptForge VERSION ${BASE//./\\.}[ )]" CMakeLists.txt && prerelease_is "$PRE" &&
        { [ -n "$PRE" ] || grep -q "^## \[${V//./\\.}\]" CHANGELOG.md; }
}
# staged_run SHA [--wait]: the id of the Packages run that this release may promote (tools/release/staged_run.py:
# a push to staging or main by islandmed for SHA or a commit with the same build-input key (tools/release/build_key.py),
# successful (or only its Python wheels jobs did not succeed), at most SF_STAGED_MAX_DAYS (7) days old, artifacts present). Its exit status: 0 found, 3 there is no
# such run, 1 none may be promoted (why in $work/staged.err).
staged_run() {
    python3 tools/release/staged_run.py --repo "$REPO" --sha "$1" --actors "$AUTHOR_NAME" --max-days "${SF_STAGED_MAX_DAYS:-7}" \
        ${2:+"$2"} 2>"$work/staged.err"
}
stage_fix() { echo "stage $V: in the merger's batch checkout, scripts/release.sh $V --stage (bump, staging, main), then $(resume ci); or build from the tag instead: ${1:-$(MODE_FLAG=" --rebuild" resume bump)}"; }

# --- preconditions: what the steps after the tag need, checked before anything is tagged --------------------------

# The home page's "new in X.Y.Z" card in #whats-new and the announcement bar for X.Y.Z (the one place the page says the
# release news; the section lede carries no tagline), written by build_site.py (step bump) from
# the version's ```features block in whats-new.md, which needs a date and a tagline.
card_ok() { grep -qF "<small>new in $V</small>" website/index.html && grep -qF "class=\"news-bar\" data-version=\"$V\"" website/index.html; }
features_ok() { awk -v v="## Version $BASE" '$0==v{f=1;next} f&&/^## /{exit} f' docs/guide/whats-new.md | grep '^tagline: .' >/dev/null; }
card_fix="give '## Version $V' in docs/guide/whats-new.md a \`\`\`features block (date: unreleased, tagline: ..., highlight: ..., cards), commit, push main, run again"
feed_done() { grep -qF "\"version\": \"$V\"" website/latest.json; }
# headline_check: the launch headline the CMO picked for this version (~/Work/.sf/launch.py headline: state/launch/X.Y.Z.json,
# {"line", "keywords"}) must show in what the release publishes: HIGHLIGHTS line 1 (Discord post, latest.json lead) and the What's
# New tagline (site bar, README). Every keyword, case-insensitive. Warnings only, never a failed stage (0.12.7 led with the wrong story).
# notes_names_check: the launch headline, README's "New in" line and HIGHLIGHTS name only what this release's CHANGELOG and
# What's New sections name (tools/release/notes_names.py). 0.13.1: a fix pulled after the headline was written still
# led the GitHub release and the README; a pull now stops the release here until the lines say what ships.
notes_names_check() {
    local f=${SF_LAUNCH_DIR:-$HOME/Work/.sf/state/launch}/$BASE.json out
    [ -n "$PRE" ] && return 0
    local close=${SF_CLOSE_ON_RELEASE:-$HOME/Work/.sf/issues/close-on-release.tsv}
    out=$(python3 tools/release/notes_names.py "$BASE" --launch "$f" ${HIGHLIGHTS:+--highlights "$HIGHLIGHTS"} --close "$close" 2>&1) ||
        die "what the release says up front names what it doesn't carry:
$(sed 's/^/     /' <<<"$out")" "fix the line (the CMO's $f via launch.py headline, README.md's New in line, or HIGHLIGHTS), or the note / close-on-release row for an issue, then $(resume "${STEP:-check}")"
}

headline_check() {
    local f=${SF_LAUNCH_DIR:-$HOME/Work/.sf/state/launch}/$V.json kws k line tag miss said
    if [ ! -f "$f" ]; then
        printf '   WARNING: no launch headline for %s (%s missing): the CMO picks it with launch.py headline %s "..." KEYWORD...\n' "$V" "$f" "$V"
        # In the background, not under timeout(1): macOS has none, and a stuck herdr must not hold the stage.
        { herdr agent prompt cmo "pick the $V headline: ~/Work/.sf/launch.py headline $V \"<one line>\" KEYWORD... (the release stage is running)" >/dev/null 2>&1 & } 2>/dev/null || true
        return 0
    fi
    kws=$(python3 -c 'import json,sys; print("\n".join(json.load(open(sys.argv[1])).get("keywords", [])))' "$f" 2>/dev/null) ||
        { printf '   WARNING: %s is not valid launch JSON ({"line", "keywords"})\n' "$f"; return 0; }
    if [ -n "${HIGHLIGHTS:-}" ] && [ -f "$HIGHLIGHTS" ]; then line=$(grep -m1 '[^[:space:]]' "$HIGHLIGHTS" || true)
    else line=$(python3 tools/release/assemble_notes.py "$BASE" --highlights 2>/dev/null | grep -m1 '[^[:space:]]' || true); fi
    tag=$(awk -v v="## Version $BASE" '$0==v{f=1;next} f&&/^## /{exit} f&&/^tagline:/{sub(/^tagline: */,""); print; exit}' docs/guide/whats-new.md || true)
    said=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1])).get("line", ""))' "$f" 2>/dev/null || true)
    while IFS= read -r k; do
        [ -n "$k" ] || continue
        miss=""
        grep -qiF -- "$k" <<<"$line" || miss="HIGHLIGHTS line 1"
        grep -qiF -- "$k" <<<"$tag" || miss="${miss:+$miss and }the What's New tagline"
        [ -z "$miss" ] || printf '   WARNING: launch keyword "%s" (headline "%s") is missing from %s\n' "$k" "$said" "$miss"
    done <<<"$kws"
    return 0
}
prerelease_is() { grep -qx "set(SCULPTFORGE_PRERELEASE \"$1\")" CMakeLists.txt; }
# HIGHLIGHTS names a file of 3-5 non-empty lines; a point release (X.Y.Z, Z>0) may have 1-2 (retro 0.14.4: a one-fix extra
# train had to be padded to 3).
highlights_min() { [ "${BASE##*.}" = 0 ] && echo 3 || echo 1; }
highlights_ok() {
    local n
    [ -n "${HIGHLIGHTS:-}" ] && [ -f "$HIGHLIGHTS" ] || return 1
    n=$(grep -c '[^[:space:]]' "$HIGHLIGHTS" || true)
    [ "$n" -ge "$(highlights_min)" ] && [ "$n" -le 5 ]
}
highlights_fix="write $(highlights_min)-5 one-line highlights (what users get) to a file and run again with HIGHLIGHTS=that-file"
# The words people write for What's New: the guide section and (after step bump wrote it) the UI test's pin to it.
words_ok() {
    python3 tools/check_marks_media.py >/dev/null 2>&1 || die "an image or video shows a mark: $(python3 tools/check_marks_media.py 2>/dev/null | grep -v '^check_marks_media:' | head -3)" "swap in a clean capture from current main (python3 tools/check_marks_media.py lists them), commit, push main"
    python3 tools/release/assemble_notes.py --check >/dev/null || die "a note fragment in changes/ doesn't parse: $(python3 tools/release/assemble_notes.py --check 2>&1)" "fix it (changes/README.md has the format), commit, push main"
    grep -q "^## Version ${BASE//./\\.}\$" docs/guide/whats-new.md || grep -qs '^whats_new:' changes/*.md ||
        die "docs/guide/whats-new.md has no '## Version $BASE'" "write that section at the top (Help > What's New shows it), commit, push main"
    i18n_ok
    # Numbers still waiting for a measurement are written {{NAME}}; none may ship.
    local ph
    ph=$(grep -Hn '{{[A-Z0-9_]*}}' docs/guide/whats-new.md CHANGELOG.md changes/*.md ${HIGHLIGHTS:+"$HIGHLIGHTS"} 2>/dev/null | head -5 || true)
    [ -z "$ph" ] || die "unfilled placeholders: $ph" "put the measured numbers in (or drop those lines), commit, push main"
    # Every performance figure in the words must match the release's bench row (perfcheck.py --text). 0.14.7: "past 300 million triangles"
    # in a What's New FIX line was found by the post-promote lockstep, a whole release too late: check it where the words are checked.
    local pcf=$HOME/Work/.sf/perfcheck.py pwords pout
    if [ -f "$pcf" ]; then
        pwords=$(awk -v v="## Version $BASE" '$0==v{f=1;next} f&&/^## /{exit} f' docs/guide/whats-new.md)$'\n'
        if [ -n "${HIGHLIGHTS:-}" ] && [ -f "$HIGHLIGHTS" ]; then pwords+=$(cat "$HIGHLIGHTS")
        else pwords+=$(python3 tools/release/assemble_notes.py "$BASE" --highlights 2>/dev/null || true); fi
        pout=$(printf '%s\n' "$pwords" | python3 -I "$pcf" --text - 2>&1) ||
            die "perfcheck.py --text: What's New / highlights carry a figure no bench row backs: $(head -3 <<<"$pout" | cut -c1-200 | paste -sd'|')" "reword those lines (no figure, or the current bench row's), commit, push main, run again"
    else
        printf '\033[1;33m   warning: %s\033[0m\n' "$pcf is missing: the performance figures in What's New and the highlights were NOT checked against the bench row (retro 24)" >&2
    fi
    [ "${1:-}" = bump ] || python3 tools/release/pin_whats_new_test.py "$BASE" --check >/dev/null ||
        die "tests/ui/whats_new.sfui isn't pinned to $BASE's What's New" "run step bump (it pins it): $(resume bump)"
}
# The release writes its news into the home page, which is served in ten more languages: their strings are part of the
# words (12-14: 0.16.14's news showed in English on all ten). A hotfix only warns: it is not held for translations.
i18n_ok() {
    local out
    [ -z "$PRE" ] && [ -f tools/brand/site_i18n.py ] || return 0
    out=$(python3 -I tools/brand/site_i18n.py --release "$BASE" 2>&1) && return 0
    if [ -n "$HOTFIX" ]; then
        printf '\033[1;33m   warning: the translated home pages will show English:\n%s\033[0m\n' "$out" >&2
        return 0
    fi
    die "the translated home pages would show English once this release is written into them:
$(sed 's/^/     /' <<<"$out")" "add each string to tools/brand/site_i18n/<language>.json (sohelp.py translate drafts them), commit, push main (site lane: sitepush.sh), run again"
}
# build_guide: writes website/guide (and the home page) the way the site publishes it. A stable release's commit becomes the tag,
# so its own docs are the guide (--docs-ref WORKTREE); a beta never reaches the site (it is a tag of the private repository), so
# its site stays what plain build_site.py writes (the newest stable tag's docs + the errata), which main's sitegate rebuilds.
build_guide() {
    if [ -n "$PRE" ]; then python3 tools/guide/build_site.py >/dev/null
    else python3 tools/guide/build_site.py --docs-ref WORKTREE >/dev/null
    fi
}
# errata_beta_ok: a file named in docs/guide/ERRATA.txt is on the public site with the worktree's whole text, and a beta keeps the list (only a
# stable bump empties it). So a beta stops here, before its bump writes anything, when such a file would change: by this branch, or by
# the note fragments the bump folds in. Both lists count, this checkout's and main's. Not with --on-branch: that beta never reaches main.
errata_beta_ok() {
    [ -n "$PRE" ] && [ -z "$ONBRANCH" ] || return 0
    local live p notes bad=
    live=$({ cat docs/guide/ERRATA.txt 2>/dev/null || true; git show origin/main:docs/guide/ERRATA.txt 2>/dev/null || true; } |
        sed -E 's/#.*//; s/^[[:space:]]+//; s/[[:space:]]+$//; /^$/d' | sort -u)
    [ -n "$live" ] || return 0
    notes=$(python3 tools/release/assemble_notes.py "$BASE" 2>&1) || die "$notes" "fix that fragment in changes/, commit, push main"
    while IFS= read -r p; do
        p=docs/guide/$p
        if ! git diff --quiet origin/main HEAD -- "$p"; then bad="$bad $p (its text here isn't main's)"
        elif grep -qxF "$p: would change" <<<"$notes"; then bad="$bad $p (the notes in changes/ go into it)"; fi
    done <<<"$live"
    [ -z "$bad" ] || die "docs/guide/ERRATA.txt puts these files on the public site at once, so this beta's text would go live with them:$bad" \
        "release the stable version first (it empties the list), or take the file's line out of docs/guide/ERRATA.txt on main: its page then shows the last stable release's text again, without the correction"
}
# The guide's own check (links, images, characters, the What's New tagline), run before the bump touches anything: CI's
# guide_site test runs it an hour into a stage (0.14.0: a colon in the tagline). --out keeps it from rewriting website/guide.
guide_ok() {
    local out
    out=$(python3 tools/guide/build_site.py --check --docs-ref WORKTREE --out "$work/guide-check" 2>&1) ||
        die "the guide check fails (CI's guide_site test would): $(grep -v '^wrote ' <<<"$out" | head -5)" "fix docs/guide (what-new tagline: the headline and up to 2 short items, no 'X: verb' colon chains), commit, push main"
    rm -rf "$work/guide-check"
}
# UI scale / DPI (#87): the Windows manifest still asks for per-monitor DPI v2 (a grep: nothing is built), and the "dpi"
# UI tests (100-200 %, a display-scale event) pass. Those run in ci.yml's suite (Linux and Windows), and step ci does not
# tag without CI green on this commit, or on the main commit it differs from only by release paperwork (ci_reused): CI's
# result for the same SHA is the check, not a second build on this machine ("if it's built clean in CI, what are we
# doing here", owner 11-09). Only --rebuild (the old path: the bump goes straight to main and CI reuses the commit
# before it, which never saw the bump's files) still builds, in BUILD_DIR (default build, the coordinator's tree), to
# run the dpi tests and what the bump changed.
dpi_ok() {
    local b=${BUILD_DIR:-build} heavy=(nice -n 19 ionice -c3)
    [ -x "$HOME/Work/.sf/heavy.sh" ] && heavy=("$HOME/Work/.sf/heavy.sh") # one heavy job machine-wide
    grep -q '<dpiAwareness[^>]*>PerMonitorV2' packaging/windows/sculptforge.manifest 2>/dev/null &&
        grep -q 'packaging/windows/sculptforge.manifest' CMakeLists.txt ||
        die "the Windows build no longer declares per-monitor DPI v2" "restore packaging/windows/sculptforge.manifest and its target_sources line in CMakeLists.txt (git log -p -- packaging/windows)"
    if [ "$MODE" != rebuild ] || [ -n "$ONBRANCH" ]; then
        ok "Windows manifest declares PerMonitorV2; the UI scale tests (label dpi) are in CI's suite, which step ci waits for (nothing built here)"
        return
    fi
    [ -f "$b/CTestTestfile.cmake" ] || die "no build tree at $b for the DPI UI tests" "cmake -S . -B $b -DCMAKE_BUILD_TYPE=Release, or run again with BUILD_DIR=<your build>"
    "${heavy[@]}" cmake --build "$b" --target sculptforge -j3 >/dev/null || die "the app doesn't build in $b" "cmake --build $b --target sculptforge and fix the error"
    SDL_APP_ID=sculptforge-agent "${heavy[@]}" ctest --test-dir "$b" -L dpi --output-on-failure >"$b/release-dpi.log" 2>&1 ||
        die "the UI scale / DPI tests fail (ctest -L dpi; log: $b/release-dpi.log)" "fix them on a branch, merge to main, run again from step check"
    # What the bump changed (What's New, guide, notes) is tested here, on the bumped tree: step ci may reuse the CI
    # result of the commit before the bump (ci_reused), which never saw these files.
    local re green
    if green=$(git rev-list --first-parent -n 1 --grep '^Release \|^Beta ' --invert-grep HEAD 2>/dev/null) && [ -n "$green" ]; then
        re=$(python3 tools/test/impacted.py --build "$b" --base "$green" 2>/dev/null || true)
        if [ -n "$re" ] && [ "$re" != . ]; then
            "${heavy[@]}" cmake --build "$b" -j3 >/dev/null || die "the build in $b fails" "cmake --build $b and fix the error"
            SDL_APP_ID=sculptforge-agent "${heavy[@]}" ctest --test-dir "$b" -R "$re" --output-on-failure >"$b/release-bump.log" 2>&1 ||
                die "the tests of what the bump changed fail (ctest -R '$re'; log: $b/release-bump.log)" "fix the notes or the guide, commit, run again from step check"
            ok "the bump's own tests pass on the bumped tree ($re)"
        fi
    fi
    ok "UI scale tests (100-200 %, display-scale event) pass; Windows manifest declares PerMonitorV2"
}
# Everything the steps after the tag need that doesn't depend on the release existing. The home page card is
# checked through the features block until bump writes it.
preflight() {
    local mode=${1:-} t auth pr state owner branch pk out
    for t in git gh curl python3 base64 awk; do command -v "$t" >/dev/null || die "$t is not installed" "install $t"; done
    command -v sha256sum >/dev/null || command -v shasum >/dev/null || die "no sha256sum or shasum" "install coreutils"
    auth=$(gh auth status 2>&1 || true)
    grep -q "account $AUTHOR_NAME" <<<"$auth" || die "gh is not logged in as $AUTHOR_NAME" "gh auth login (or gh auth switch -u $AUTHOR_NAME)"
    words_ok "$mode"
    [ "$mode" != bump ] || guide_ok
    local gallery rc=0
    gallery=$(python3 tools/brush-gallery/check_published.py 2>/dev/null) || rc=$?
    [ $rc -ne 2 ] || die "$(head -1 <<<"$gallery")" "check the network and gh auth status, then run again"
    [ $rc -eq 0 ] || die "the public gallery (islandmed/sculptforge-brushes) differs from tools/brush-gallery/repo: $(head -3 <<<"$gallery")" "copy tools/brush-gallery/repo into a clone of it, commit, push its main"
    # Credits: every @handle in the notes is a GitHub account; a Discord-only requester is "name on Discord", no @.
    local credits; rc=0
    credits=$(python3 tools/release/check_credits.py 2>&1) || rc=$?
    [ $rc -ne 2 ] || die "$credits" "check the network and gh auth status, then run again"
    [ $rc -eq 0 ] || die "a credited @handle isn't a GitHub account: $credits" "fix the spelling, or for a Discord-only requester write \"thanks name on Discord\" (no @) in that changes/ file and the highlights, commit, run again"
    # The quick tour: every note that tells users something names the slide it changed (or why none), and the slide list agrees.
    out=$(python3 -I tools/release/check_tour.py 2>&1) || die "the quick tour is out of step: $out" "edit the slide (src/app/QuickTour.cpp, docs/guide/quick-tour.md) and give the note tour: <slide id> (or tour: none (reason)), commit, push main"
    grep -q '^set(SCULPTFORGE_PRERELEASE "[a-z0-9.]*")$' CMakeLists.txt ||
        die "CMakeLists.txt lost its set(SCULPTFORGE_PRERELEASE \"\") line that step bump sets" "restore it under project() (git log -p CMakeLists.txt), commit"
    python3 -c 'import json, sys; json.load(open(sys.argv[1]))' website/latest.json 2>/dev/null || die "website/latest.json is not valid JSON" "fix it, commit"
    # The apt/dnf signing subkey expires after 2 years (docs/design/package-repos.md): stop 120 days ahead, while
    # there is time for the renewed key to reach users before the old date.
    if [ -f website/sculptforge.asc ]; then
        local kexp
        command -v gpg >/dev/null || die "gpg is not installed (it checks website/sculptforge.asc's expiry)" "install gnupg"
        kexp=$(gpg --batch --with-colons --show-keys website/sculptforge.asc 2>/dev/null |
            awk -F: '$1 == "sub" && $2 !~ /[rei]/ && $12 ~ /s/ {print ($7 == "" ? 9999999999 : $7)}' | sort -n | tail -1)
        [ -n "$kexp" ] && [ "$kexp" -gt $(($(date +%s) + 120 * 86400)) ] ||
            die "the apt/dnf signing subkey in website/sculptforge.asc expires ${kexp:+on $(date -d "@$kexp" +%F)}${kexp:-(none valid)}" "the owner: ~/Work/.sf/repo-key.sh --extend (in their terminal); then copy ~/Work/.sf/secrets/repo-key/sculptforge.asc to website/sculptforge.asc, commit, push main"
    fi
    # The members' publishing path: release.yml's actions pinned to commit SHAs, INSIDERS_REPO_TOKEN only in the
    # member-release environment (docs/releasing.md, "Secrets").
    out=$(python3 tools/release/check_workflows.py 2>&1) || die "the release workflows aren't locked down: $out" "fix .github/workflows (docs/releasing.md, \"Secrets\"), commit, push main"
    # The update signing key: only in the protected environments (deployments from tags v*), never at repository
    # level, where every workflow on every branch (staging's packages included) could read it.
    if [ "$mode" != bump ]; then
        local env=release
        [ -z "$PRE" ] || [ -n "$PUBLIC" ] || env=$MEMBER_ENV
        gh secret list -R "$REPO" >"$work/secrets" 2>/dev/null || die "can't list the repository's secrets" "gh auth status (the owner's account)"
        ! grep -q '^UPDATE_SIGNING_KEY\b' "$work/secrets" ||
            die "UPDATE_SIGNING_KEY is a repository secret: any workflow on any branch could read it" \
                "the owner moves it (the PEM from Drive \"SculptForge keys\"): gh secret set UPDATE_SIGNING_KEY --env release -R $REPO < key.pem (member-release has it already), then gh secret delete UPDATE_SIGNING_KEY -R $REPO"
        gh secret list --env "$env" -R "$REPO" 2>/dev/null | grep '^UPDATE_SIGNING_KEY\b' >/dev/null ||
            die "the $env environment has no UPDATE_SIGNING_KEY: release.yml couldn't sign SHA256SUMS.txt" \
                "the owner sets it (the PEM from Drive \"SculptForge keys\"): gh secret set UPDATE_SIGNING_KEY --env $env -R $REPO < key.pem"
    fi
    [ -z "$PRE" ] || [ "$mode" = bump ] || public_agrees
    if [ -n "$PUBLIC" ]; then # a beta for everybody: this repository, environment release (checked above); nothing of the site, no packages
        ok "What's New $BASE is ready; $V becomes a public pre-release in $REPO (no feed, site, store or package step)"
        return
    fi
    if [ -n "$PRE" ]; then # a beta: members only, through the private repository; nothing of the site, no packages
        gh secret list --env member-release -R "$REPO" 2>/dev/null | grep '^INSIDERS_REPO_TOKEN\b' >/dev/null ||
            die "the member-release environment has no INSIDERS_REPO_TOKEN, so release.yml can't publish the beta to $INSIDERS_REPO" \
                "the owner pastes it (fine-grained token, resource owner ${INSIDERS_REPO%%/*}, only $INSIDERS_REPO, Contents: read and write): wl-paste -n | gh secret set INSIDERS_REPO_TOKEN --env member-release -R $REPO"
        # Exact name: a moved repository's old path still answers through GitHub's redirect.
        [ "$(gh repo view "$INSIDERS_REPO" --json nameWithOwner -q .nameWithOwner 2>/dev/null)" = "$INSIDERS_REPO" ] ||
            die "can't see $INSIDERS_REPO (or it moved)" "gh auth status: log in as an owner of ${INSIDERS_REPO%%/*}; if it moved, set INSIDERS_REPO in scripts/release.sh"
        ok "What's New $BASE is ready and $INSIDERS_REPO takes the beta (a beta has no site, package or reply steps)"
        return
    fi
    # site (bump writes the home page's card from the features block)
    card_ok || features_ok || die "docs/guide/whats-new.md: Version $V has no \`\`\`features block with a tagline" "$card_fix"
    if ! feed_done; then
        if [ -z "${HIGHLIGHTS:-}" ]; then # the version's highlight lines (What's New features block + note fragments)
            HIGHLIGHTS=$(mktemp)
            python3 tools/release/assemble_notes.py "$BASE" --highlights >"$HIGHLIGHTS"
            highlights_ok || HIGHLIGHTS=
        fi
        highlights_ok || die "HIGHLIGHTS must name a file with $(highlights_min)-5 highlight lines for the update feed (now: '${HIGHLIGHTS:-unset}')" "$highlights_fix"
        # Every credit in them is copied from a note of the batch (a credit typed from memory names the wrong person).
        out=$(python3 tools/release/check_credits.py --highlights "$HIGHLIGHTS" --version "$BASE" 2>&1) ||
            die "$out" "write each credit exactly as that branch's changes/ note does (or fix the note), run again"
    fi
    python3 -c 'import json, sys; json.load(open(sys.argv[1]))' website/latest.json 2>/dev/null || die "website/latest.json is not valid JSON" "fix it, commit"
    grep -q '"softwareVersion": "[0-9.]*"' website/index.html && grep -Eq 'Version [0-9]+\.[0-9]+\.[0-9]+\. All builds' website/index.html ||
        die "website/index.html lost the softwareVersion or 'Version X.Y.Z. All builds' text that step site updates" "restore both (git log -p website/index.html), commit"
    # aur
    pk=packaging/arch/PKGBUILD
    grep -q '^pkgver=' "$pk" && grep -q '^pkgrel=' "$pk" && grep -Eq "^sha256sums=\('[0-9a-f]{64}'" "$pk" ||
        die "$pk lacks the pkgver=, pkgrel= or sha256sums=('<64 hex>' line that step aur rewrites" "restore them, commit"
    # .SRCINFO names the same version, release and source checksum (the full comparison is CI's, arch.yml)
    for f in pkgver pkgrel; do
        grep -qx "$(printf '\t%s = %s' "$f" "$(sed -n "s/^$f=//p" "$pk")")" packaging/arch/.SRCINFO ||
            die "packaging/arch/.SRCINFO's $f differs from the PKGBUILD's" "(cd packaging/arch && makepkg --printsrcinfo > .SRCINFO), commit"
    done
    grep -qF "$(printf '\tsha256sums = %s' "$(sed -n "s/^sha256sums=('\([0-9a-f]*\)'.*/\1/p" "$pk")")" packaging/arch/.SRCINFO ||
        die "packaging/arch/.SRCINFO's source checksum differs from the PKGBUILD's" "(cd packaging/arch && makepkg --printsrcinfo > .SRCINFO), commit"
    if [ -f "$AUR_FLAG" ]; then
        GIT_SSH_COMMAND="ssh -o BatchMode=yes -o ConnectTimeout=15" git ls-remote "$AUR_REPO" >/dev/null 2>&1 ||
            die "the AUR doesn't accept this machine's SSH key ($AUR_REPO), and $AUR_FLAG turns the AUR push on" "ssh -T aur@aur.archlinux.org to see why (key in My Account on aur.archlinux.org), or remove $AUR_FLAG to skip the AUR"
    fi
    # brew
    [ -x tools/publish/setup-channels.sh ] || die "tools/publish/setup-channels.sh is missing or not executable" "git checkout origin/main -- tools/publish/setup-channels.sh"
    gh_file islandmed/homebrew-tap Casks/sculptforge.rb | grep '^ *version "' >/dev/null ||
        die "can't read Casks/sculptforge.rb in islandmed/homebrew-tap" "check gh auth status and that the tap exists (YES=1 tools/publish/setup-channels.sh brew sets it up)"
    # scoop
    python3 - <<'PY' || die "packaging/scoop/sculptforge.json is not a valid manifest (version, 64bit url + 64-hex hash + extract_dir, bin, shortcuts, checkver, autoupdate)" "restore it from origin/main, commit"
import json, re
m = json.load(open("packaging/scoop/sculptforge.json", encoding="utf-8"))
a = m["architecture"]["64bit"]
assert re.fullmatch(r"[0-9a-f]{64}", a["hash"]) and a["url"].endswith("windows-x86_64.zip") and a["extract_dir"]
assert m["persist"] == "bin\\data", "the portable .zip keeps its data in bin\\data (portable.txt): Scoop must persist it across updates"
assert m["version"] in a["url"] and m["bin"] and m["shortcuts"] and m["checkver"] and m["autoupdate"]["architecture"]["64bit"]["hash"]["url"]
PY
    # omarchy
    pr=$(gh pr view "$OMARCHY_PR" -R omacom/omarchy-pkgs --json state,headRepositoryOwner,headRefName \
        -q '.state + " " + .headRepositoryOwner.login + " " + .headRefName' 2>/dev/null || true)
    read -r state owner branch <<<"$pr" || true
    [ "$state" = OPEN ] || die "omacom/omarchy-pkgs#$OMARCHY_PR is ${state:-unreadable}" "if it merged, open a version-bump PR for pkgbuilds/omasculpt/PKGBUILD there and set OMARCHY_PR in this script; if it was closed, ask the owner"
    gh_file "$owner/omarchy-pkgs" pkgbuilds/omasculpt/PKGBUILD "$branch" | grep -E "^sha256sums=\('[0-9a-f]{64}'" >/dev/null ||
        die "the Omarchy PKGBUILD on $owner/omarchy-pkgs $branch has no sha256sums=('<64 hex>' line" "fix it on that branch"
    ok "What's New, home page card, highlights, PKGBUILD, Homebrew tap and Omarchy PR #$OMARCHY_PR are ready"
}

# --- steps --------------------------------------------------------------------------------------------------------

# --hotfix helpers. hotfix_check: tools/release/hotfix_eligible.py (the invoking checkout's copy: the policy is today's) on the cumulative
# diff of the last tag to HEAD; its last line is the record ("hotfix: PC suite skipped (eligible: N files, all allowlisted)").
hotfix_check() {
    local tool=tools/release/hotfix_eligible.py out rc=0
    [ -f "$HOT_TOOLS/hotfix_eligible.py" ] && tool=$HOT_TOOLS/hotfix_eligible.py
    out=$(python3 -I "$tool" "$HOT_TAG" HEAD 2>&1) || rc=$?
    [ $rc = 0 ] || die "$out" "a hotfix may only touch the iOS/Android shell, UI, strings, docs and site files: put this fix on the full train (the batch checkout's scripts/release.sh X.Y.Z --stage), or drop the offending commit from the picks"
    HOTFIX_LINE=$(tail -1 <<<"$out")
}
# timing_skipped: true when hotfix_eligible.py said this diff may skip the PC suite. Its answer decides, never the --hotfix flag: a hotfix
# it does not clear in these words (one that runs the full PC suite, say) runs the strict speed checks too.
timing_skipped() { [ -n "$HOTFIX" ] && [[ ${HOTFIX_LINE:-} == "hotfix: PC suite skipped (eligible: "* ]]; }
hotfix_on_branch() {
    [ "$(git rev-parse --abbrev-ref HEAD)" = "hotfix/$V" ] || die "this checkout is on $(git rev-parse --abbrev-ref HEAD), not hotfix/$V" "git switch hotfix/$V"
}
HOTFIX_STATE=${SF_HOTFIX_STATE:-$HOME/Work/.sf/state/hotfix}
# step pick (--stage --hotfix): hotfix/X.Y.Z from the last tag, then each sha cherry-picked -x in the given order. Every sha must
# already be on origin/main (it went through the normal flow: T0, READY, rows); a conflict is refused (nothing is resolved by hand).
# Run again after a stop: the picks already made are skipped (their "(cherry picked from commit <sha>)" line is how they are told).
step_pick() {
    local s full br="hotfix/$V" done_log
    [ -z "$(git status --porcelain --untracked-files=no)" ] || die "uncommitted changes" "commit or stash them first (git status)"
    git fetch -q origin main --tags
    git rev-parse -q --verify "refs/tags/$HOT_TAG^{commit}" >/dev/null || die "no tag $HOT_TAG" "git fetch --tags; a hotfix follows the last release tag"
    ! git rev-parse -q --verify "refs/tags/$T^{commit}" >/dev/null || die "$T is already tagged" "the next hotfix is $BASE's successor: scripts/release.sh ${BASE%.*}.$((${BASE##*.} + 1)) --stage --hotfix v$BASE <sha>..."
    git cat-file -e "$HOT_TAG:tools/release/hotfix_eligible.py" 2>/dev/null ||
        die "$HOT_TAG predates hotfix support (no tools/release/hotfix_eligible.py, and its release.yml can't promote a staging-tested commit)" "this one takes the full train; hotfixes start from the first release that has this"
    for s in "${HOT_SHAS[@]}"; do
        full=$(git rev-parse -q --verify "$s^{commit}") || die "no commit $s" "git fetch origin main"
        git merge-base --is-ancestor "$full" origin/main || die "$s is not on origin/main" "a hotfix picks only what already landed on main (T0, READY, rows); land it first, or use the full train"
        [ "$(git rev-list --parents -n1 "$full" | wc -w)" = 2 ] || die "$s is a merge or root commit" "pick the fix's own (squashed) commit"
    done
    if git rev-parse -q --verify "refs/heads/$br" >/dev/null; then
        git switch -q "$br"
    else
        git switch -q -c "$br" "$HOT_TAG"
        ok "$br from $HOT_TAG ($(git rev-parse --short HEAD))"
    fi
    done_log=$(git log --format=%B "$HOT_TAG..HEAD")
    for s in "${HOT_SHAS[@]}"; do
        full=$(git rev-parse "$s^{commit}")
        if grep -qF "(cherry picked from commit $full)" <<<"$done_log"; then ok "${full:0:8} already picked"; continue; fi
        if ! lockretry git -c user.name="$AUTHOR_NAME" -c user.email="$AUTHOR_EMAIL" cherry-pick -x "$full" >/dev/null; then
            git cherry-pick --abort >/dev/null 2>&1 || git reset -q --hard HEAD
            die "cherry-pick -x of ${full:0:8} ($(git log -1 --format=%s "$full" | cut -c1-60)) does not apply clean on $(git rev-parse --short HEAD) ($HOT_TAG + $(git rev-list --count "$HOT_TAG..HEAD") pick(s))" \
                "nothing is resolved by hand: it depends on code the last release doesn't have, so it takes the full train (or pick what it needs first, in order)"
        fi
        ok "picked ${full:0:8} $(git log -1 --format=%s "$full" | cut -c1-60)"
    done
    hotfix_check
    ok "$HOTFIX_LINE"
}

# Sets every version file to X.Y.Z, rebuilds the guide and the home page's What's New area, pushes main (--staged:
# commits on top of the checked-out batch and pushes nothing; scripts/merge-queue.sh staging lands it).
step_bump() {
    if [ $MODE = promote ] && [ -z "$STAGED" ]; then # the bump was staged with the packages: main must already have it
        on_main
        bumped || die "main is not at $V yet: the bump goes through staging with the packages it names" "$(stage_fix)"
        ok "main $(git rev-parse --short HEAD) already carries $V (staged)"
        return
    fi
    if [ -n "$STAGED" ]; then
        [ -z "$(git status --porcelain --untracked-files=no)" ] || die "uncommitted changes" "commit them first (git status)"
        git fetch -q origin main --tags
        if [ -n "$HOTFIX" ]; then
            hotfix_on_branch
            git merge-base --is-ancestor "$HOT_TAG" HEAD || die "HEAD does not contain $HOT_TAG" "run the picks first: $(resume pick)"
        else
            git merge-base --is-ancestor origin/main HEAD || die "HEAD does not contain origin/main" "merge origin/main into the batch first"
        fi
    else
        on_main
    fi
    preflight bump
    errata_beta_ok
    local out
    # A beta's #testers checklist comes from the fragments, so it is written before they go (step status names it).
    # Outside the checkout: the bump runs in the batch checkout, the promote (status) in the main checkout.
    if [ -n "$PRE" ] && ls changes/*.md 2>/dev/null | grep -v '/README.md$' >/dev/null; then
        mkdir -p "$(dirname "$(testers_file)")"
        python3 tools/release/assemble_notes.py "$BASE" --testers >"$(testers_file)"
    fi
    # Members' requests among the fragments, counted before they go: the feed step writes it to latest.json
    # (support.member_requests_this_release). Added to what an earlier bump (a beta's) kept; no fragments, no change.
    local mr=""
    if ls changes/*.md 2>/dev/null | grep -v '/README.md$' >/dev/null; then
        mr=$(python3 tools/release/assemble_notes.py "$BASE" --member-requests) || die "$mr" "fix that fragment in changes/, commit, push main"
    fi
    # Note fragments (changes/<branch>.md) into CHANGELOG [Unreleased] and What's New X.Y.Z; the fragments go.
    out=$(python3 tools/release/assemble_notes.py "$BASE" --apply 2>&1) || die "$out" "fix that fragment in changes/, commit, push main"
    # The notes this bump folded in and deleted, by its own list: named in the commit, so tools/ci/no_revert.py --stale (T0 on the
    # bump) doesn't read a note main just got as a stale tree. Only these: a note lost some other way is still refused.
    local folded
    folded=$(sed -n 's/^\(changes\/.*\.md\): deleted$/\1/p' <<<"$out" | tr '\n' ' ')
    if [ -n "$mr" ]; then
        mkdir -p "$(dirname "$(member_requests_file)")"
        echo $(( mr + $(cat "$(member_requests_file)" 2>/dev/null || echo 0) )) >"$(member_requests_file)"
    fi
    grep -q 'written' <<<"$out" && echo "$out" | sed 's/^/   notes: /'
    # The What's New UI test checks the guide's newest three sections: pinned here to this version's.
    out=$(python3 tools/release/pin_whats_new_test.py "$BASE" 2>&1) || die "$out" "fix docs/guide/whats-new.md (its newest section must be '## Version $BASE'), commit, push main"
    [ -n "$out" ] && echo "   pinned: $out"
    out=$(python3 - "$BASE" "$TODAY" "$PRE" <<'PY'
import re, sys
v, today, pre = sys.argv[1:]
ev = re.escape(v)
new = {}

def load(p):
    return new[p] if p in new else open(p, encoding="utf-8").read()

def fail(msg):
    print(msg)
    sys.exit(1)

def sub1(p, t, pat, rep):
    t2, n = re.subn(pat, rep, t, count=1, flags=re.M)
    if not n:
        fail(f"{p}: no line matching {pat}")
    return t2

p = "CMakeLists.txt"; t = load(p)
if not re.search(rf"^project\(SculptForge VERSION {ev}\b(?!\.)", t, re.M):
    t = new[p] = sub1(p, t, r"^(project\(SculptForge VERSION )[0-9]+(?:\.[0-9]+)*", rf"\g<1>{v}")
if f'set(SCULPTFORGE_PRERELEASE "{pre}")' not in t:  # a beta sets it, the stable release clears it
    new[p] = sub1(p, t, r'^set\(SCULPTFORGE_PRERELEASE "[^"]*"\)$', f'set(SCULPTFORGE_PRERELEASE "{pre}")')
if pre:  # a beta: CITATION, metainfo, CHANGELOG, What's New's date and the home page wait for the stable release
    for p, t in new.items():
        open(p, "w", encoding="utf-8").write(t)
        print(p)
    sys.exit(0)

p = "CITATION.cff"; t = load(p)
if not re.search(rf"^version: {ev}$", t, re.M):
    t = sub1(p, t, r"^version: .*$", f"version: {v}")
    new[p] = sub1(p, t, r"^date-released: .*$", f"date-released: {today}")

p = "packaging/rez/package.py"; t = load(p)
if not re.search(rf'^version = "{ev}"', t, re.M):
    new[p] = sub1(p, t, r'^version = ".*"', f'version = "{v}"')

p = "packaging/linux/org.sculptforge.SculptForge.metainfo.xml"; t = load(p)
if f'<release version="{v}"' not in t:
    new[p] = sub1(p, t, r"^([ \t]*)<releases>[ \t]*\n", rf'\g<0>\g<1>  <release version="{v}" date="{today}"/>\n')

# What's New: the version's ```features block gets its release date (it says "date: unreleased" until then).
p = "docs/guide/whats-new.md"; t = load(p)
m = re.search(rf"^## Version {ev}\n\n```features\ndate: unreleased$", t, re.M)
if m:
    new[p] = t[:m.start()] + m.group(0).replace("date: unreleased", f"date: {today}") + t[m.end():]

p = "CHANGELOG.md"; t = load(p)
if not re.search(rf"^## \[{ev}\]", t, re.M):
    m = re.search(r"^## \[Unreleased\][^\n]*\n", t, re.M)
    if not m:
        fail(f"{p} has no '## [Unreleased]' section to release")
    nxt = re.search(r"^## \[", t[m.end():], re.M)
    body = t[m.end():m.end() + nxt.start()] if nxt else t[m.end():]
    if not body.strip():
        fail(f"{p}: [Unreleased] is empty, so there is nothing to release as {v}")
    new[p] = t[:m.start()] + f"## [Unreleased]\n\n## [{v}] - {today}\n" + t[m.end():]

p = "website/index.html"; t = load(p)  # "What's new in X.Y" and the hero badge
mm = ".".join(v.split(".")[:2])
t = re.sub(r"(<h2>What's new in )[0-9.]+(</h2>)", rf"\g<1>{mm}\g<2>", t, count=1)
t = re.sub(r'(class="new-badge"[^>]*><span>New in )[0-9.]+(</span>)', rf"\g<1>{mm}\g<2>", t, count=1)
new[p] = t

for p, t in new.items():  # written only after every check passed, so a failure leaves the tree clean
    open(p, "w", encoding="utf-8").write(t)
    print(p)
PY
) || die "$out" "fix that file by hand (CHANGELOG entries and What's New are written by people), commit, push main"
    [ -n "$out" ] && echo "$out" | sed 's/^/   set: /'
    # The app's compiled credits (Help > About, the card's fallback count) from the site's live copy, which the
    # onboarding script keeps current between releases (website/members-live.json; no file: left as they are).
    python3 tools/guide/build_site.py --app-credits >/dev/null || die "build_site.py --app-credits failed" "fix website/members-live.json, $(resume bump)"
    # The site's guide is the last tag's docs (build_site.py --docs-ref, default); this commit becomes that tag, so it is built from
    # the worktree, and the errata (ERRATA.txt: guide files published early) are in the tag now, so the list is emptied.
    # A beta (retro 147: 0.16.16-beta.1 put the unreleased What's New into 8 website pages, main's sitegate went red) leaves the site
    # as the plain build_site.py writes it: the last stable tag's docs plus the errata, which stay listed (the stable tag is not this one).
    [ -n "$PRE" ] || [ ! -f docs/guide/ERRATA.txt ] || sed -i '/^[[:space:]]*[^#[:space:]]/d' docs/guide/ERRATA.txt
    build_guide # the guide, and the home page's What's New area for $V (not a beta's)
    [ -n "$PRE" ] || card_ok || die "website/index.html has no 'new in $V' card after build_site.py" "$card_fix"
    [ ! -f docs/guide/ERRATA.txt ] || git add docs/guide/ERRATA.txt
    # The Play notes of this release (retro 120: 0.16.5's tag had no changelogs/16005.txt and the Play run stopped at the guard):
    # made from the CHANGELOG section written above and committed with the other bumped files, so the tag carries them.
    [ -n "$PRE" ] || { python3 -I tools/android/fastlane_changelog.py "$V" >/dev/null && git add fastlane/metadata/android/en-US/changelogs; } ||
        die "tools/android/fastlane_changelog.py $V failed (the Play release notes)" "fix the CHANGELOG entry, commit, $(resume bump)"
    # Discord's one release message (discord-announce.yml): the launch file's approved "post", carried by the release commit. No file or
    # no post: the workflow uses the highlights.
    local lf=${SF_LAUNCH_DIR:-$HOME/Work/.sf/state/launch}/$V.json rp=.github/announcements/release-$V.md
    if [ -z "$PRE" ] && [ -f "$lf" ]; then
        python3 -I - "$lf" "$rp" <<'PY' || die "$lf: its post can't be written to $rp" "fix the launch file, $(resume bump)"
import json, pathlib, sys
post = str(json.load(open(sys.argv[1], encoding="utf-8")).get("post") or "").strip()
if post:
    out = pathlib.Path(sys.argv[2])
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(post + "\n", encoding="utf-8")
PY
        [ ! -f "$rp" ] || git add "$rp"
    fi
    git add CMakeLists.txt CITATION.cff packaging/rez/package.py packaging/linux/org.sculptforge.SculptForge.metainfo.xml CHANGELOG.md website/index.html docs/guide/whats-new.md
    git add website/founding.json docs/supporters.txt
    [ ! -f README.md ] || git add README.md # build_site.py rewrites its "New in" line (a sparse test checkout has no README)
    git add -A changes tests/ui/whats_new.sfui
    git add -A website/guide website/sitemap.xml # build_site.py writes both (a new guide page is a new sitemap line)
    if git diff --cached --quiet; then
        ok "every version file already says $V and the guide is built"
        return
    fi
    if [ -n "$PRE" ]; then
        commit -m "Beta $V: CMake version $BASE $PRE, notes, guide" ${folded:+-m "Removed on purpose: ${folded% }"}
    else
        commit -m "Release $V: version files, CHANGELOG section, guide" ${folded:+-m "Removed on purpose: ${folded% }"}
    fi
    if [ -n "$STAGED" ]; then
        ok "version files at $V, guide rebuilt, committed $(git rev-parse --short HEAD) (not pushed: scripts/merge-queue.sh staging HEAD lands it)"
        return
    fi
    if [ -n "$ONBRANCH" ]; then
        ok "version files at $V, committed on beta/$V $(git rev-parse --short HEAD) (nothing pushed: the tag will carry it)"
        return
    fi
    push_main
    ok "version files at $V, guide rebuilt, pushed main $(git rev-parse --short HEAD)"
}

# The stage summary's line: tests that passed on a rerun in this stage (rows flaky_note wrote for $V).
stage_flaky_summary() {
    local f=$HOME/Work/.sf/logs/flaky.md n t
    n=$({ [ -f "$f" ] && grep -E "^\| 20[0-9-]+ \| .* \| ${V//./\\.} \|$" "$f" | cut -d'|' -f3 | sort -u | tr -d ' ' | tr '\n' ' '; } || true)
    [ -z "$n" ] || printf '   %s\n' "passed on rerun in this stage: $n(~/Work/.sf/logs/flaky.md)"
    # A recurring one (2+ reruns in 7 days, the file's "Fix owner needed" list) is said out loud, so the release owner sees it.
    for t in $n; do
        sed -n "s/^- \*\*${t}\*\*: \([0-9]*\) reruns in 7 days.*/REPEAT flaky: ${t} (\1 in 7 days)/p" "$f" | sed 's/^/   /'
    done
    return 0
}
# --stage: the batch with the bump on top goes through staging (CI there, STAGE_WITH here); main fast-forwards to it
# and packages.yml builds the packages of X.Y.Z on the push to staging, which the release then promotes.
# signing_line RUN: the notice the Windows job of packages.yml leaves (check-run annotation "Windows signing"): "Windows: signed
# (SignPath, <subject>)", "Windows: partly signed (...)", "Windows: unsigned (<why>)" or "Windows: test-signed (...)"; empty if none.
signing_line() {
    local jid
    jid=$(gh run view "$1" -R "$REPO" --json jobs -q '.jobs[] | select(.name | contains("Windows x64")) | .databaseId' 2>/dev/null | head -1)
    [ -z "$jid" ] || gh api "repos/$REPO/check-runs/$jid/annotations" -q '.[] | select(.title == "Windows signing") | .message' 2>/dev/null | head -1
}
# signing_state RUN: prints that line. Fails only on the test certificate (never in a release; verify_staged.py refuses it too).
# With SIGNING=signpath an unsigned or partly signed run still ships (SignPath approval not given within SIGNPATH_TIMEOUT, never a
# stuck train): a warning here, and step status puts it in the release checklist.
signing_state() {
    local line want
    line=$(signing_line "$1" || true)
    want=$(gh variable get SIGNING -R "$REPO" 2>/dev/null || true)
    ok "${line:-Windows: signing state unknown (no note in the Windows job: its packages were reused from an earlier run?)}"
    case "$line" in "Windows: test-signed"*) return 1 ;; esac # SignPath's self-signed test certificate never goes into a release
    [ "$want" != signpath ] || case "$line" in "Windows: signed"*) ;; *)
        printf '   warning: %s\n' "$V's Windows packages are not fully signed (above): they ship as they are; the release checklist (step status) says so" ;; esac
}
# signpath_watch RUN: with SIGNING=signpath, while RUN (Packages on staging, or Release from a tag with --rebuild) runs, wakes input
# once per SignPath request its Windows job starts (the binaries, then the installer): the release policy waits for the
# maintainer's approval in SignPath (as hello@) up to SIGNPATH_TIMEOUT (default 30 min), then that part ships unsigned. One API
# read every 90 s, only while RUN is in progress; started in the background next to gh_watch and stopped after it.
signpath_watch() {
    local run=$1 org mins seen="" step until
    [ "$(gh variable get SIGNING -R "$REPO" 2>/dev/null || true)" = signpath ] || return 0
    org=$(gh variable get SIGNPATH_ORGANIZATION_ID -R "$REPO" 2>/dev/null || true)
    mins=$(( $(gh variable get SIGNPATH_TIMEOUT -R "$REPO" 2>/dev/null || echo 1800) / 60 ))
    while :; do
        step=$(gh run view "$run" -R "$REPO" --json status,jobs -q 'if .status == "completed" then "DONE" else
            (.jobs[] | select(.name | contains("Windows x64")) | .steps[]? | select(.status == "in_progress" and (.name | startswith("Signing - SignPath signs"))) | .name) end' 2>/dev/null | head -1) || step=""
        [ "$step" = DONE ] && return 0
        if [ -n "$step" ] && ! grep -qxF "$step" <<<"$seen"; then
            seen+="$step"$'\n'
            until=$(date -d "+$mins min" +%H:%M 2>/dev/null || date -v+"${mins}"M +%H:%M 2>/dev/null || echo "in $mins min")
            herdr agent prompt input "SignPath approval needed for SculptForge $V (${step#Signing - SignPath signs }): approve the request waiting in https://app.signpath.io/Web/$org/SigningRequests as hello@ by $until, else that part of $V's Windows build ships unsigned (run https://github.com/$REPO/actions/runs/$run)" >/dev/null 2>&1 || true
            echo "   SignPath: ${step#Signing - SignPath signs } waits for approval (until $until); input was woken" >&2
        fi
        sleep 90
    done
}
NOTES_TESTS='discord_announce|android_fastlane_changelog|guide_|ui_whats_new|ui_guide|ui_quick_tour|ui_touch_dismiss|ui_touch_phone_cards|release_|tour_|marks'
step_stage() {
    local sha c with=${STAGE_WITH-}
    sha=$(git rev-parse HEAD)
    bumped || die "HEAD ${sha:0:8} is not at $V" "run the bump first: $(resume bump)"
    headline_check
    STEP=stage notes_names_check
    local reused="" hot=()
    if [ -n "$HOTFIX" ]; then
        # The one gate a hotfix skips is the PC suite (the merge queue's --with t1). Everything else runs, on the hotfix head itself:
        # the allowlist again (the bump is in the diff now), T0 full, then staging's full CI + Packages. The reuse of an earlier
        # run (t1_reused, ci_reused) is for a batch with its bump on top: a hotfix head was never on main, so it has none.
        hotfix_on_branch
        hotfix_check
        with="" hot=(--hotfix)
        ok "$HOTFIX_LINE"
        local t0=${SF_HOTFIX_T0:-$HOME/Work/.sf/t0-ci.sh}
        [ -x "$t0" ] || die "$t0 is missing" "T0 full has to run on the hotfix head (SF_T0_FULL=1 SF_T0_NOMERGE=1 $t0 .)"
        echo "   T0 full on the hotfix head ${sha:0:8} (the branch as it is: never merged with main) ..." >&2
        SF_T0_FULL=1 SF_T0_NOMERGE=1 SF_T0_NO_WINCI=1 "$t0" . || die "T0 full is not green on ${sha:0:8} (output above)" "fix it on main, pick the fix too (a new --stage --hotfix run), or take the full train"
        ok "T0 full green on ${sha:0:8}"
    else
        [ -n "${STAGE_WITH+x}" ] || { [ -x "$HOME/Work/.sf/t1.sh" ] && with="$HOME/Work/.sf/t1.sh ."; }
        # The full suite runs once, on the batch (docs/testing-flow.md "Areas"): t1.sh logged that commit green, and the bump
        # on top only adds paperwork (as CI's reuse, ci_reused), so the PC doesn't run the whole suite a second time.
        if [ -n "$with" ] && [ -z "${SF_T1_FORCE:-}" ] && c=$(t1_reused "$sha"); then
            ok "T1: ${sha:0:8} only adds release paperwork to ${c:0:8}, whose full suite passed on the PC (tools/release/paperwork_only.py): reused"
            with=""
        fi
        # Likewise the full CI on staging: the batch's own run passed (and main's push CI reused it), so the bump commit that only
        # adds paperwork doesn't dispatch a second one. The staging push still happens: it starts the Packages run.
        if [ -z "${SF_T1_FORCE:-}" ] && reused=$(ci_reused "$sha"); then
            ok "CI: ${sha:0:8} only adds release paperwork to ${reused%% *}, whose CI run ${reused##* } passed: no second full run on staging"
        else
            reused=""
        fi
    fi
    # The strict speed checks on our own Mac, beside all the PC does (a slowdown can show on macOS alone, and no hosted runner judges speed).
    # Red stops the stage. A Mac that is asleep, busy or not through in time does not: it is reported as NOT RUN, never as green, and the
    # stage never waits for it (tools/release/mac_timing.sh). STAGE_MAC_TIMING_TEST: another command, or empty for none, as STAGE_NOTES_TEST.
    local mac=""
    if ! timing_skipped && [ -n "${STAGE_MAC_TIMING_TEST-${STAGE_WITH-default}}" ]; then
        mac=1 MAC_TIMING_SHA=$sha; tools/release/mac_timing.sh start "$sha" "$V"
    fi
    # The tests that read the release's own words, on the PC before anything is pushed: 0.16.20's one What's New card broke a UI test and
    # the stage said so only after 100 minutes of CI. Also when the full PC suite is reused above (that run had the notes unwritten).
    # A hotfix ran T0 full on its head. STAGE_NOTES_TEST: another command, or empty for none; an empty STAGE_WITH (tests) means none
    # too, a STAGE_WITH that names a suite does not. An unreachable PC (exit 3) goes on.
    local notes=${STAGE_NOTES_TEST-} nrc=0
    if [ -z "${STAGE_NOTES_TEST+x}" ] && [ -n "${STAGE_WITH-default}" ] && [ -z "$HOTFIX" ] && [ -x "$HOME/Work/.sf/pc.sh" ]; then
        notes="$HOME/Work/.sf/pc.sh . -R '^($NOTES_TESTS)'"
    fi
    if [ -n "$notes" ]; then
        echo "   the release's own words first: $notes" >&2
        SF_PC_PRIO=1 bash -c "$notes" || nrc=$?
        [ $nrc = 0 ] || [ $nrc = 3 ] || die "a test of What's New, the guide or the release notes failed (above); nothing was pushed" "fix the text or the test in the batch, then $(resume stage)"
        [ $nrc = 0 ] && ok "What's New, guide and release tests passed on ${sha:0:8}" || printf '   warning: %s\n' "the PC is unreachable: What's New, guide and release tests run with the full suite"
    fi
    # The strict speed checks on the PC, alone (docs/testing-flow.md "Timing gate"), for this very commit: a reused suite above does not
    # cover them. Red, a busy PC (NOT RUN) and an unreachable one all stop here: no release without one real run. Only a hotfix whose
    # diff hotfix_eligible.py itself cleared of the PC suite skips them (timing_skipped). STAGE_TIMING_TEST: another command, or empty
    # for none, as STAGE_NOTES_TEST.
    local timing=${STAGE_TIMING_TEST-} trc=0
    if timing_skipped; then
        timing=""; ok "strict speed checks skipped: hotfix_eligible.py found no engine code in this hotfix (every file is on its allowlist)"
    elif [ -z "${STAGE_TIMING_TEST+x}" ] && [ -n "${STAGE_WITH-default}" ]; then
        timing="SF_PC_HOST=sfwin SF_NO_CACHE=1 $HOME/Work/.sf/pc.sh . -L '^timing\$'"
    fi
    if [ -n "$timing" ]; then
        echo "   the strict speed checks: $timing" >&2
        SF_PC_PRIO=1 bash -c "$timing" || trc=$?
        [ $trc = 0 ] || die "the strict speed checks are not green on ${sha:0:8} (above: RED, NOT RUN on a busy PC, or the PC did not answer); nothing was pushed" "RED: fix the slowdown, never the limit. NOT RUN: quiet the PC, then $(resume stage)"
        ok "strict speed checks green on ${sha:0:8} (the PC, alone)"
    fi
    # The Mac's verdict before anything is pushed when it is there by now, else right after the PC suite, before main moves (red = red there).
    if [ -n "$mac" ]; then
        if [ -z "$with" ] || tools/release/mac_timing.sh done; then
            mac=$(tools/release/mac_timing.sh collect "$sha") || die "$mac; nothing was pushed" "a slowdown: fix it, never the limit; then $(resume stage)"
            printf '   %s\n' "$mac"
        else with="{ $with; } && tools/release/mac_timing.sh collect $sha"; fi
    fi
    # The release's own suite goes first on the PC (pc.sh priority lane), not behind benches (0.11.14 waited for one).
    # A failed staging CI run gets one rerun of its failed jobs (merge-queue.sh wait_ci calls the exported infra_retry); a PC test that
    # failed, then passed on run.py's rerun is logged below. Red twice stays red, named.
    export REPO V; export -f infra_retry infra_rerun flaky_note run_failed_where server_error gh_watch
    local mq_rc=0 t
    # Input's go is used up by the merge queue right before its push (before_staging_push): what stops earlier has used nothing.
    # A hotfix checkout has its base tag's merge-queue.sh, and up to v0.16.22 that one never asks: the go is used up here, before it pushes.
    local mq=${MERGE_QUEUE:-scripts/merge-queue.sh}
    if grep -q before_staging_push "$mq"; then
        export BATCH_GO; export -f before_staging_push go_use go_unused go_last go_refuse
    else
        go_use "$sha" staged || die "${sha:0:8} has no go from input, or it could not be written down (above); nothing was pushed" "$(resume stage)"
    fi
    SF_STAGE_CI_REUSED=$reused SF_PC_PRIO=1 "$mq" staging ${hot[@]+"${hot[@]}"} ${with:+--with "$with"} "$sha" || mq_rc=$?
    export -n BATCH_GO; export -fn before_staging_push go_use go_unused go_last go_refuse
    local why   # (run.py: "flaky: NAME passed after retry (<the first failure's line>)")
    for t in $(sed -n 's/^flaky: \([^ ]*\).*/\1/p' "/tmp/merge-queue-with-${sha:0:8}.log" 2>/dev/null | sort -u); do
        why=$(sed -n "s/^flaky: $t passed after retry (\(.*\))\$/\1/p" "/tmp/merge-queue-with-${sha:0:8}.log" 2>/dev/null | head -1 | tr '|' '/')
        flaky_note "$t" "PC suite, rerun${why:+: $why}"; done
    stage_flaky_summary
    [ -z "$mac" ] || tools/release/mac_timing.sh report "$sha" | sed 's/^/   /'
    [ $mq_rc = 0 ] || die "staging ${sha:0:8} is red, or main moved (above)" "fix the batch (main moved: merge origin/main), then $(resume bump)"
    [ "$(go_last)" = "$sha" ] || go_use "$sha" staged || die "${sha:0:8} is not on record as staged with input's go (above)" "$(resume stage)"
    [ -n "$HOTFIX" ] || go_landed "$sha" || die "main's commit is not on record as staged with input's go (above)" "fix what it names, then $(resume stage)"
    if [ -n "$HOTFIX" ]; then
        ok "staging is the hotfix head ${sha:0:8} ($V); main did not move; packages.yml is building its packages on the staging push"
        mkdir -p "$HOTFIX_STATE" && printf 'version: %s\nsha: %s\nbase: %s\npicks: %s\nrecord: %s\nstaged: %s\n' \
            "$V" "$sha" "$HOT_TAG" "$(git log --format=%B "$HOT_TAG..HEAD" | sed -n 's/^(cherry picked from commit \([0-9a-f]*\))$/\1/p' | cut -c1-12 | tr '\n' ' ')" \
            "$HOTFIX_LINE" "$(date '+%F %H:%M')" > "$HOTFIX_STATE/$V.txt" || true
    else
        ok "main is the staged ${sha:0:8} ($V); packages.yml is building its packages on the staging push"
    fi

    # The staging push's Packages run builds what --yes will promote, the macOS .dmg included (deployment target 11:
    # 0.11.10's std::to_chars(float) passed CI and failed only there, noticed by hand). Wait for it here.
    local id="" tries=30 failed
    while [ -z "$id" ] && [ "$tries" -gt 0 ]; do
        id=$(gh run list -R "$REPO" -w packages.yml -c "$sha" -b staging -e push -L 1 --json databaseId -q '.[0].databaseId')
        tries=$((tries - 1))
        [ -n "$id" ] || sleep 10
    done
    if [ -z "$id" ] && [ -n "$HOTFIX" ]; then # (a hotfix has no --rebuild: its packages are the staging run's, or nothing)
        die "no Packages run on the staging push of ${sha:0:8} after 5 minutes" "gh run list -R $REPO -w packages.yml -L 3 shows why; start it (gh workflow run packages.yml -R $REPO --ref staging) or push staging again, then $(resume stage)"
    fi
    if [ -z "$id" ]; then # main is already the staged commit, so stopping helps nobody: promote with --rebuild (0.11.14)
        printf '   warning: %s\n' "no Packages run on the staging push of ${sha:0:8} after 5 minutes (gh run list -R $REPO -w packages.yml -L 3 shows why): promote by building from the tag instead"
        echo "   next, on main: ${HIGHLIGHTS_GIVEN:+HIGHLIGHTS=$HIGHLIGHTS_GIVEN }$(MODE_FLAG=" --rebuild" resume bump)"
        return 0
    fi
    echo "   waiting for Packages run $id on staging (every platform's package) ..." >&2
    local sw
    signpath_watch "$id" & sw=$!
    gh_watch "$id" >/dev/null 2>&1 || true
    kill "$sw" 2>/dev/null || true
    if [ "$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion)" != success ]; then
        infra_retry "$id" || true # a setup-step flake: rerun once (logged); a second failure is reported below with job and step
    fi
    if [ "$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion)" != success ]; then
        failed=$(run_failed_where "$id")
        die "Packages on staging failed (${failed:-see the run}): https://github.com/$REPO/actions/runs/$id" \
            "fix it on top of ${sha:0:8} ($([ -n "$HOTFIX" ] && echo "staging is there" || echo "main is already there")), then $(resume stage)"
    fi
    ok "Packages run $id built every package for ${sha:0:8}"
    signing_state "$id" || die "the Windows packages of run $id carry SignPath's TEST certificate (never in a release)" "see the Windows job's summary (https://github.com/$REPO/actions/runs/$id); fix the signing setup, then $(resume stage)"
    if [ -n "$HOTFIX" ]; then
        echo "   next, from this checkout (hotfix/$V): ${HIGHLIGHTS_GIVEN:+HIGHLIGHTS=$HIGHLIGHTS_GIVEN }scripts/release.sh $V --yes --hotfix (promotes that run's packages, tags ${sha:0:8}, merges it into main)"
        echo "   $HOTFIX_LINE (recorded in $HOTFIX_STATE/$V.txt); main did not move"
        return 0
    fi
    echo "   next, on main: ${HIGHLIGHTS_GIVEN:+HIGHLIGHTS=$HIGHLIGHTS_GIVEN }scripts/release.sh $V --yes (promotes that run's packages)"
    echo "   hold-main stays set until that promote has finished (site pushes and the queue wait)"
}

step_check() {
    on_main
    preflight
    local bump="run step bump: scripts/release.sh $V --only bump (it sets every version file)"
    [ $MODE = rebuild ] || bump=$(stage_fix "scripts/release.sh $V --rebuild --only bump, then $(MODE_FLAG=" --rebuild" resume check)")
    grep -q "^project(SculptForge VERSION ${BASE//./\\.}[ )]" CMakeLists.txt || die "CMakeLists.txt is not at $BASE" "$bump"
    prerelease_is "$PRE" || die "CMakeLists.txt's SCULPTFORGE_PRERELEASE is not \"$PRE\"" "$bump"
    if [ -n "$PRE" ]; then
        build_guide # a beta's site is the last stable tag's guide: what the bump committed
        [ -z "$(git status --porcelain -- website/guide website/index.html)" ] ||
            die "website/guide is not rebuilt from docs/guide, or the home page changed (a beta leaves it alone)" "$bump"
        if git rev-parse -q --verify "refs/tags/$T" >/dev/null && [ "$(git rev-list -n1 "$T")" != "$(git rev-parse HEAD)" ]; then
            die "$T already tags $(git rev-list -n1 "$T"), not main's $(git rev-parse --short HEAD)" "if that is the beta, continue: $(resume release); if not, use the next number ($BASE-${PRE%.*}.$((${PRE##*.} + 1)))"
        fi
        ok "CMakeLists.txt says $BASE $PRE and the guide is built at $(git rev-parse --short HEAD)"
        dpi_ok
        return
    fi
    grep -q "^project(SculptForge VERSION ${V//./\\.}[ )]" CMakeLists.txt || die "CMakeLists.txt is not at $V" "$bump"
    grep -q "^## \[${V//./\\.}\]" CHANGELOG.md || die "CHANGELOG.md has no '## [$V] - date' section" "$bump"
    STEP=check notes_names_check
    # The Play notes (retro 82: 0.15.8's came out as three bare "• Android" lines): no note line may be only a label.
    python3 tools/android/fastlane_changelog.py "$V" --check || die "the Play release notes for $V are missing or out of date (fastlane/.../changelogs)" "$bump"
    python3 tools/android/fastlane_changelog.py "$V" --lint || die "the Play release notes for $V have a line with no text" "fix tools/android/fastlane_changelog.py or the CHANGELOG entry, commit, push main"
    grep -qF "<release version=\"$V\"" packaging/linux/org.sculptforge.SculptForge.metainfo.xml || die "metainfo has no <release version=\"$V\">" "$bump"
    grep -qx "version: $V" CITATION.cff || die "CITATION.cff is not at $V" "$bump"
    grep -qx "version = \"$V\"" packaging/rez/package.py || die "packaging/rez/package.py is not at $V" "$bump"
    ! grep -qv '^[[:space:]]*\(#\|$\)' docs/guide/ERRATA.txt 2>/dev/null || die "docs/guide/ERRATA.txt still lists files (they are in the tag now)" "$bump"
    python3 tools/guide/build_site.py --docs-ref WORKTREE >/dev/null # this commit becomes the tag: its docs are the guide
    [ -z "$(git status --porcelain -- website/guide)" ] || die "website/guide is not rebuilt from docs/guide" "$bump"
    if git rev-parse -q --verify "refs/tags/$T" >/dev/null && [ "$(git rev-list -n1 "$T")" != "$(git rev-parse HEAD)" ] &&
        { [ -z "$HOTFIX" ] || ! git merge-base --is-ancestor "$T" HEAD; }; then # (a hotfix after step merge: the tag is main's ancestor)
        die "$T already tags $(git rev-list -n1 "$T"), not main's $(git rev-parse --short HEAD)" "if that is the release, continue: $(resume release); if not, pick the next version"
    fi
    ok "version files, CHANGELOG, What's New, metainfo and guide say $V at $(git rev-parse --short HEAD)"
    dpi_ok
}

step_ci() {
    local sha
    sha=$(git rev-parse HEAD)
    if git rev-parse -q --verify "refs/tags/$T" >/dev/null; then ok "$T is tagged: CI was checked before tagging"; return; fi
    local green
    if [ -n "$HOTFIX" ]; then # the hotfix head was never on main: its CI is the full run the stage dispatched on staging
        local cid
        cid=$(gh run list -R "$REPO" -w ci.yml -b staging -e workflow_dispatch -c "$sha" -s success -L 1 --json databaseId -q '.[0].databaseId' 2>/dev/null || true)
        [ -n "$cid" ] || die "no successful full CI run on staging for ${sha:0:8}" "stage it (that is what runs it): $(MODE_FLAG=" --stage --hotfix" resume stage)"
        ok "CI: staging's full run $cid passed for ${sha:0:8}"
    elif [ -n "$ONBRANCH" ]; then
        green=$(branch_ci "$sha") || die "no green full matrix for ${sha:0:8} (nor for a commit it differs from only by release paperwork)" "run the tested commit through t0-ci.sh (its push asks the private check), push its branch, then: gh workflow run ci.yml -R $REPO --ref <branch> -f full=true"
        ok "CI: the full matrix passed on ${green%% *} (${green#* })"
    elif green=$(ci_reused "$sha"); then
        ok "CI: ${sha:0:8} only adds release paperwork to ${green%% *}, whose CI run ${green##* } passed (tools/release/paperwork_only.py): reused"
    else
        # bump may have pushed a moment ago: give the run 3 minutes to appear
        wait_run ci.yml "$sha" 18 >/dev/null || die "no CI run on main for $sha after 3 minutes" "push main first (git push origin main), or check Actions, then run again"
        ok "CI passed on $sha"
    fi
    if [ $MODE = rebuild ]; then
        echo "   note: --rebuild: the Release workflow builds the packages from the tag (about 40 min)"
        return
    fi
    local run rc=0
    echo "   the Packages run that built ${sha:0:8}'s build inputs (waits while it runs) ..."
    run=$(staged_run "$sha" --wait) || rc=$?
    case $rc in
        0) ok "Packages run $run built and tested $V for ${sha:0:8}: the release promotes exactly its packages"
           sed 's/^ *//' "$work/staged.err" | grep '^run .* built ' | sed 's/^/   /' || true ;;
        3) die "no Packages run on staging or main for ${sha:0:8} or its build inputs" "$(stage_fix)" ;;
        *) die "the Packages runs for ${sha:0:8} can't be promoted: $(tail -1 "$work/staged.err")" \
               "a failed run that was a runner hiccup: gh run rerun <id> --failed -R $REPO, then $(resume ci); otherwise $(stage_fix)" ;;
    esac
}

step_tag() {
    if gh api "repos/$REPO/git/ref/tags/$T" >/dev/null 2>&1; then ok "$T is already pushed"; return; fi
    local sha
    sha=$(git rev-parse HEAD)
    tag_go "$sha"
    if [ -n "$HOTFIX" ]; then # the tag goes on exactly the staged hotfix head, which is staging (main did not move)
        git fetch -q origin staging || die "no staging branch on origin" "$(stage_fix)"
        [ "$sha" = "$(git rev-parse origin/staging)" ] || die "HEAD ${sha:0:8} is not origin/staging $(git rev-parse --short origin/staging)" "staging moved (a train staged since?): stage the hotfix again: $(MODE_FLAG=" --stage --hotfix" resume stage)"
        [ "$(sed -n 's/^sha: //p' "$HOTFIX_STATE/$V.txt" 2>/dev/null)" = "$sha" ] ||
            die "no record that ${sha:0:8} passed the hotfix stage ($HOTFIX_STATE/$V.txt)" "stage it first: $(MODE_FLAG=" --stage --hotfix" resume stage)"
        staged_run "$sha" >/dev/null || die "${sha:0:8} has no promotable Packages run: $(tail -1 "$work/staged.err")" "$(stage_fix)"
        echo "   $(sed -n 's/^record: //p' "$HOTFIX_STATE/$V.txt")"
    elif [ -n "$ONBRANCH" ]; then # (--from tag skips the steps before it, so they are asked again; the tag publishes the branch's history)
        on_beta_branch
        bumped || die "beta/$V does not say $V" "$(resume bump)"
        branch_ci "$sha" >/dev/null || die "no green full matrix for ${sha:0:8}" "$(resume ci)"
        local pt=${SF_PRIVATE_TREE:-$HOME/Work/.sf/private-tree.sh} why
        [ -x "$pt" ] || die "$pt is missing or not executable: a branch's whole history can't be tagged unchecked" "restore it (cto)"
        why=$("$pt" . "$sha" "beta/$V" 2>&1) || die "the private check refuses ${sha:0:8}: $why" "nothing private goes into a public tag (cto)"
        public_agrees
    elif [ $MODE = promote ]; then # the tag goes on exactly the staged commit, which main is
        git fetch -q origin main
        [ "$sha" = "$(git rev-parse origin/main)" ] || die "HEAD ${sha:0:8} is not origin/main $(git rev-parse --short origin/main)" "git switch main && git merge --ff-only origin/main; if main moved past the staged commit, stage again: $(stage_fix)"
        staged_run "$sha" >/dev/null || die "${sha:0:8} has no promotable Packages run: $(tail -1 "$work/staged.err")" "$(stage_fix)"
    fi
    confirm "Tag $T at $(git log -1 --format='%h %s' "$sha") and push it? This publishes SculptForge $V$([ -z "$PRE" ] || { [ -n "$PUBLIC" ] && echo " for EVERYBODY, as a pre-release in $REPO" || echo " for members, in $INSIDERS_REPO"; })." ||
        die "not confirmed" "run again and answer y (or YES=1) once the owner has said ship it for $V"
    [ "$(go_last)" = "$sha" ] || go_use "$sha" tagged || die "input's go for $V could not be used up (above)" "fix it, then $(resume tag)"
    git rev-parse -q --verify "refs/tags/$T" >/dev/null || git tag "$T" "$sha"
    gitp push -q origin "$T" || die "pushing $T failed" "git push origin $T (check gh auth status)"
    ok "pushed $T"
}

# release_body_headline: the launch headline as the first line of the GitHub release body, from the CMO's
# ~/Work/.sf/state/launch/X.Y.Z.json ("line", optional "lede" and "link"): "**<line>.** <lede> [How it works](<link>?utm...)".
# Skipped when the file or "line" is missing or the body already leads with it; a failure only warns, never fails the release.
release_body_headline() {
    local f=${SF_LAUNCH_DIR:-$HOME/Work/.sf/state/launch}/$V.json first body
    [ -f "$f" ] || return 0
    first=$(python3 - "$f" "$BASE" <<'PY' 2>/dev/null || true
import json, sys
try:
    d = json.load(open(sys.argv[1]))
    line = str(d.get("line") or "").strip().rstrip(".")
    if line:
        out = f"**{line}.**"
        if str(d.get("lede") or "").strip():
            out += " " + str(d["lede"]).strip()
        link = str(d.get("link") or "").strip()
        if link:
            base, hash_, frag = link.partition("#")
            utm = "utm_source=github&utm_campaign=" + sys.argv[2].replace(".", "")
            out += f" [How it works]({base}{'&' if '?' in base else '?'}{utm}{hash_}{frag})"
        print(out)
except Exception:
    pass
PY
)
    [ -n "$first" ] || return 0
    body=$(gh release view "$T" -R "$RELEASE_REPO" --json body -q .body 2>/dev/null) || return 0
    case $(grep -m1 '[^[:space:]]' <<<"$body" || true) in "${first%%\*\* *}"**) return 0 ;; esac
    { printf '%s\n\n%s\n' "$first" "$body" > "$work/body.md" && gh release edit "$T" -R "$RELEASE_REPO" --notes-file "$work/body.md" >/dev/null 2>&1; } ||
        printf '   WARNING: could not put the launch headline at the top of the %s release body\n' "$T"
    return 0
}

# step merge (--hotfix): the tagged hotfix head goes into main with a merge commit (parents: main, the hotfix head), so the tag is an ancestor of
# main, main has the bump (version files, CHANGELOG section, What's New, fragments gone) and the next train is X.Y.(Z+1). The picked commits
# are on main already; merge-tree applies only what the hotfix branch changed since the last tag. It must add nothing but release paperwork to
# main (tools/release/paperwork_only.py): a difference in code means a pick that main has since changed. Then this checkout's branch moves to
# main's tip (the steps after it commit and push as on main). A conflict is not resolved here: it stops, and the tag stays.
step_merge() {
    on_hotfix
    git rev-parse -q --verify "refs/tags/$T^{commit}" >/dev/null || die "$T is not tagged" "run the earlier steps: $(resume tag)"
    if git merge-base --is-ancestor HEAD origin/main; then ok "hotfix/$V ($(git rev-parse --short HEAD)) is on main already"; return; fi
    [ "$(git rev-list -n1 "$T")" = "$(git rev-parse HEAD)" ] || die "$T tags $(git rev-parse --short "$T"), not this checkout's $(git rev-parse --short HEAD)" "git switch hotfix/$V at the tagged commit"
    local tree merged
    tree=$(git merge-tree --write-tree --no-messages origin/main HEAD) ||
        die "hotfix/$V conflicts with main ($(git rev-parse --short origin/main)): the tag is out, main doesn't have its bump yet" \
            "merge $T into a branch of origin/main by hand (git switch -c merge-$V origin/main; git merge --no-ff $T; fix; push it to main), then $(resume prep)"
    merged=$(git -c user.name="$AUTHOR_NAME" -c user.email="$AUTHOR_EMAIL" commit-tree "$tree" -p origin/main -p HEAD \
        -m "Merge hotfix/$V into main: $T is on main, with its bump" -m "The picked commits were on main already (cherry-picked -x); this brings the release paperwork.") || die "git commit-tree failed" "check git status"
    python3 -I tools/release/paperwork_only.py origin/main "$merged" ||
        die "merging hotfix/$V would change more than release paperwork on main (above): a pick differs from what main has" "look at git diff origin/main ${merged:0:8}, merge by hand as above, then $(resume prep)"
    gitp push -q origin "$merged:refs/heads/main" || die "push to main refused (main moved?)" "run again: $(resume merge)"
    git reset -q --hard "$merged"
    ok "main is ${merged:0:8}: hotfix/$V merged (--no-ff), $T is its ancestor; next train is ${BASE%.*}.$((${BASE##*.} + 1))"
}

# prep: runs the moment the tag is pushed, while release.yml builds and publishes (22-37 min): everything that needs the tag but
# none of the release's assets. The release card goes to main (its Website run deploys the guide from the new tag early); the
# AUR PKGBUILD, the Omarchy PR bump and the reply drafts use the source tarball and the CHANGELOG. Each is soft here: a flake in
# one never holds the wait for the Release run, and its own step later does the same work again and stops loudly if it still fails.
# Nothing here points users at a download: no feed, no home page text, no AUR/Homebrew/Scoop/winget publish, no social post.
step_prep() {
    on_main
    release_card
    if ! git diff --cached --quiet; then
        commit -m "Website: release card for $V"
        push_main
        ok "pushed the release card"
    fi
    (aur_prepare) || red "   prep: the AUR PKGBUILD failed (step aur retries it after the release)"
    (omarchy_prepare) || red "   prep: the Omarchy PR bump failed (step omarchy retries it after the release)"
    (replies_draft) || red "   prep: the reply drafts failed (step replies retries them after the release)"
}

# release_run: the newest Release run of the commit the tag names NOW. A tag that was moved (a beta tagged again) still lists the old
# commit's failed run first until GitHub has started the new one.
release_run() {
    local at
    at=$(git rev-parse "$T^{commit}") || return 0
    gh run list -R "$REPO" -w release.yml -b "$T" -L 10 --json databaseId,headSha -q "[.[] | select(.headSha == \"$at\")][0].databaseId // empty"
}
step_release() {
    local assets
    assets=$(gh release view "$T" -R "$RELEASE_REPO" --json assets -q '.assets[].name' 2>/dev/null || true)
    if grep -qx SHA256SUMS.txt <<<"$assets"; then
        ok "release $T is published"
    else
        local id=""
        for _ in $(seq 30); do
            id=$(release_run)
            [ -n "$id" ] && break
            sleep 10
        done
        [ -n "$id" ] || die "no Release run for $T after 5 minutes" "gh workflow run release.yml -R $REPO --ref $T -f tag=$T"
        echo "   waiting for Release run $id (https://github.com/$REPO/actions/runs/$id) ..."
        local sw=""
        [ $MODE != rebuild ] || { signpath_watch "$id" & sw=$!; } # --rebuild: the packages (and their signing) are built in this run
        gh_watch "$id" >/dev/null 2>&1 ||
            { infra_retry "$id" && [ "$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion)" = success ]; } ||
            die "Release run $id failed: $(run_failed_where "$id") (https://github.com/$REPO/actions/runs/$id)" \
                "read the failed job; a runner hiccup: gh run rerun $id --failed -R $REPO; a real bug: fix on main, delete the tag (git push origin :$T; git tag -d $T) and release $V again from step check"
        [ -z "$sw" ] || kill "$sw" 2>/dev/null || true
    fi
    release_ready
    local n
    n=$(wc -l < "$work/assets")
    [ "$n" -ge "$(min_assets)" ] || die "release $T has only $n assets" "re-run the Release workflow: gh workflow run release.yml -R $REPO --ref $T -f tag=$T"
    ok "$n assets, SHA256SUMS.txt included"
    release_body_headline
    release_apk
}

# release_apk: a release's Android APKs (arm64-v8a + x86_64, signed with the permanent Android key by android.yml's job android-release-sign,
# which waits for the owner's approval of the android-release deployment: scripts/android-verify.sh checks every APK against the pin in
# scripts/android-cert.sha256 before anything is uploaded, and a mismatch uploads nothing. A machine without apksigner (the laptop) accepts
# the signing job's own VERIFIED-SHA256SUMS instead, checked byte for byte: apk_verify_by_run) go onto the
# release from the android.yml run of the tagged commit. OFF BY DEFAULT: no sideload .apk goes anywhere (owner 12-05 22:50: Android ships
# only through Google Play; the public .apk files were deleted from the releases that day, ~/Work/.sf/state/owner-oks.md). ONE switch turns
# it back on, for when the .apk carries the membership gate (slice 3): SF_APK_PUBLISH=1, and then only the members' release on
# $INSIDERS_REPO, for a stable release and a beta alike, never the public release. The build and signing jobs (android.yml, the Play
# bundle) are not affected. Fails soft: no run, a failed run, an expired artifact or a failed upload is a WARNING, and the
# release ships without APKs (scripts/release.sh $V --only release adds them later). A red Android run gets one rerun of its failed
# jobs (infra_retry: Maven Central answers shared CI IPs with 429 now and then, 0.14.1 and 0.14.2). Every case that ships without APKs
# is LOUD: red, marked in $work/apk-missing, repeated by step_status, and the script exits 1 after its last step (the rest of the
# train still runs: the release itself is fine). The last thing it does is count: each target release must list both APKs and
# SHA256SUMS-android.txt, else the same loud stop. SHA256SUMS.txt (signed) is left alone; the APKs' sums are SHA256SUMS-android.txt.
apk_missing() {
    red "   WARNING: $* (a release is missing its Android APKs until: $(resume release | sed 's/ --from release/ --only release/'): --from would re-run the site and feed steps and roll latest.json back on an older tag)"
    printf '%s\n' "$*" >> "$work/apk-missing"
}
# apk_lacks REPO: the Android assets release $T on REPO still lacks, one per line (nothing = complete: both APKs and the sums).
apk_lacks() {
    local names
    names=$(gh release view "$T" -R "$1" --json assets -q '.assets[].name' 2>/dev/null || true)
    grep -qE '^SculptForge-.*-android-arm64-v8a.*\.apk$' <<<"$names" || echo "the arm64-v8a APK"
    grep -qE '^SculptForge-.*-android-x86_64.*\.apk$' <<<"$names" || echo "the x86_64 APK"
    grep -qx 'SHA256SUMS-android.txt' <<<"$names" || echo "SHA256SUMS-android.txt"
}
# apk_have_signer: an apksigner this machine can run (the lookup of scripts/android-verify.sh: $APKSIGNER, the newest build-tools under
# $ANDROID_HOME, PATH); $SF_ANDROID_VERIFY (a test's stand-in for the whole check) counts as one.
apk_have_signer() {
    local s=${APKSIGNER:-}
    [ -z "${SF_ANDROID_VERIFY:-}" ] || return 0
    if [ -z "$s" ] && [ -n "${ANDROID_HOME:-}" ] && [ -d "$ANDROID_HOME/build-tools" ]; then
        s=$ANDROID_HOME/build-tools/$(ls "$ANDROID_HOME/build-tools" | sort -V | tail -1)/apksigner
    fi
    [ -n "$s" ] || s=$(command -v apksigner || true)
    [ -n "$s" ] && [ -x "$s" ]
}
# apk_run_why ID EVENT SHA BRANCH JOB: why Actions run ID is not a run to trust (nothing printed = trusted): it is android.yml's own
# run (the workflow path; gh run view has no such field, the API does), of that event, of that commit (SHA empty: any) and branch/tag,
# and its job JOB concluded success.
apk_run_why() {
    local id=$1 ev=$2 want=$3 br=$4 job=$5 p="" e="" sh="" b="" j
    IFS=$'\t' read -r p e sh b <<<"$(gh api "repos/$REPO/actions/runs/$id" -q '[.path, .event, .head_sha, .head_branch] | @tsv' 2>/dev/null || true)" || true
    p=${p%%@*}
    [ "$p" = .github/workflows/android.yml ] || { echo "run $id is the workflow \"${p:-unknown}\", not .github/workflows/android.yml"; return 0; }
    [ "$e" = "$ev" ] || { echo "run $id is a \"${e:-unknown}\" run, not \"$ev\""; return 0; }
    [ -z "$want" ] || [ "$sh" = "$want" ] || { echo "run $id is of commit ${sh:0:8}, not ${want:0:8}"; return 0; }
    [ "$b" = "$br" ] || { echo "run $id is of \"${b:-unknown}\", not \"$br\""; return 0; }
    j=$(gh run view "$id" -R "$REPO" --json jobs -q ".jobs[] | select(.name == \"$job\") | .conclusion" 2>/dev/null | head -1 || true)
    [ "$j" = success ] || echo "the job \"$job\" of run $id is \"${j:-missing}\""
    return 0
}
# apk_manifest_why MANIFEST PIN APK...: why these APKs are not what the signing job verified (nothing printed = they are): the manifest
# is only `<sha256>  <name>.apk` lines and ONE `cert <pin>` line, the cert is PIN, the listed names are exactly the APKs, every hash matches.
apk_manifest_why() {
    local m=$1 pin=$2 f h bad listed have; shift 2
    [ -s "$m" ] || { echo "there is no VERIFIED-SHA256SUMS"; return 0; }
    bad=$(grep -vE '^([0-9a-f]{64}  [A-Za-z0-9._+-]+\.apk|cert [0-9a-f]{64})$' "$m" | head -1 || true)
    [ -z "$bad" ] || { echo "VERIFIED-SHA256SUMS has a line that is neither a checksum nor the cert: \"${bad:0:80}\""; return 0; }
    [ "$(grep -c '^cert ' "$m" || true)" = 1 ] || { echo "VERIFIED-SHA256SUMS does not have exactly one cert line"; return 0; }
    [ "$(sed -n 's/^cert //p' "$m")" = "$pin" ] || { echo "the certificate in VERIFIED-SHA256SUMS is not the pin of $T (scripts/android-cert.sha256)"; return 0; }
    have=$(for f in "$@"; do basename "$f"; done | sort)
    [ -z "$(printf '%s\n' "$have" | uniq -d)" ] || { echo "two downloaded APKs have the same name"; return 0; }
    listed=$(grep -v '^cert ' "$m" | cut -c67- | sort)
    [ "$listed" = "$have" ] || { echo "the APKs are not the listed ones (unlisted: $(comm -13 <(printf '%s\n' "$listed") <(printf '%s\n' "$have") | paste -sd' ' -); missing: $(comm -23 <(printf '%s\n' "$listed") <(printf '%s\n' "$have") | paste -sd' ' -))"; return 0; }
    for f in "$@"; do
        h=$(sha256 "$f")
        grep -qx "$h  $(basename "$f")" "$m" || { echo "$(basename "$f") does not match its checksum in VERIFIED-SHA256SUMS"; return 0; }
    done
    return 0
}
# apk_redispatch_verify OLD PRE: the tag's latest verify run OLD was cancelled or timed out (a cancelled one says nothing about the APKs:
# 0.15.0 and 0.14.8, 11-30): dispatch ONE new verify_tag run, wait on it (gh_watch), and leave its id in vid (apk_verify_by_run's local)
# when it succeeded; anything else is apk_missing with its URL and return 1. A run that concluded "failure" never gets here: that can be
# a bad signature or a certificate mismatch, for a person to read.
apk_redispatch_verify() {
    local old=$1 pre=$2 new="" c
    echo "   the verify run $old of $T was \"cancelled\" or timed out (nothing about the APKs): dispatching a new one once ..."
    if ! gh workflow run android.yml -R "$REPO" --ref main -f "verify_tag=$T" >/dev/null 2>&1; then
        apk_missing "$pre the verify run $old of $T did not finish and a new one could not be started: gh workflow run android.yml -R $REPO --ref main -f verify_tag=$T, then scripts/release.sh $V --only release; nothing uploaded"
        return 1
    fi
    for _ in $(seq 1 ${SF_APK_POLLS:-30}); do
        new=$(gh run list -R "$REPO" -w android.yml -e workflow_dispatch -b main -L 20 --json databaseId,displayTitle \
            -q ".[] | select(.displayTitle == \"Verify signed APKs of $T\") | .databaseId" 2>/dev/null | head -1 || true)
        { [ -n "$new" ] && [ "$new" != "$old" ]; } && break
        new=""
        sleep "${SF_APK_POLL_S:-10}"
    done
    [ -n "$new" ] || { apk_missing "$pre the new verify run of $T did not appear (after $old): gh run list -R $REPO -w android.yml -e workflow_dispatch; then scripts/release.sh $V --only release; nothing uploaded"; return 1; }
    gh_watch "$new" >/dev/null 2>&1 || true
    c=$(gh run view "$new" -R "$REPO" --json conclusion -q .conclusion 2>/dev/null || true)
    [ "$c" = success ] || { apk_missing "$pre the new verify run $new of $T is \"${c:-unfinished}\" (https://github.com/$REPO/actions/runs/$new): nothing uploaded"; return 1; }
    vid=$new
}
# apk_verify_by_run RUN SHA DIR APK...: the check when this machine has no apksigner (the laptop has no Java): RUN, the tag's android.yml
# run, must be a push run of the tag's commit whose job "Sign the release APKs" succeeded, and the APKs must be byte for byte what its
# VERIFIED-SHA256SUMS lists (android-verify.sh ran in that job, so the manifest exists only for verified bytes). A tag from before the
# manifest has none: the manifest of a "Verify signed APKs of $T" run (android.yml workflow_dispatch verify_tag, on main) is accepted
# instead, the same way, and one is started when none exists. Sets apk_how; returns 1 after apk_missing REFUSED.
apk_verify_by_run() {
    local id=$1 sha=$2 dir=$3 pin why m="$3/release/VERIFIED-SHA256SUMS" vid vrow src=$1 pre="REFUSED: no apksigner on this machine and"
    shift 3
    pin=$(git show "$T:scripts/android-cert.sha256" 2>/dev/null | tr -d ' :\n\r' | tr 'A-F' 'a-f' || true)
    [ "${#pin}" -eq 64 ] || { apk_missing "$pre $T has no scripts/android-cert.sha256 pin to check against: nothing uploaded"; return 1; }
    why=$(apk_run_why "$id" push "$sha" "$T" "Sign the release APKs")
    [ -z "$why" ] || { apk_missing "$pre $why: nothing uploaded"; return 1; }
    if [ ! -s "$m" ]; then
        vrow=$(gh run list -R "$REPO" -w android.yml -e workflow_dispatch -b main -L 20 --json databaseId,status,conclusion,displayTitle \
            -q ".[] | select(.displayTitle == \"Verify signed APKs of $T\") | \"\(.databaseId) \(.status) \(.conclusion)\"" 2>/dev/null | head -1 || true)
        case "$vrow" in
            "") if gh workflow run android.yml -R "$REPO" --ref main -f "verify_tag=$T" >/dev/null 2>&1; then
                    apk_missing "$pre $T was built before VERIFIED-SHA256SUMS: started the verify run (gh run list -R $REPO -w android.yml -e workflow_dispatch); nothing uploaded, run scripts/release.sh $V --only release in about 5 minutes"
                else
                    apk_missing "$pre $T was built before VERIFIED-SHA256SUMS: gh workflow run android.yml -R $REPO --ref main -f verify_tag=$T, then scripts/release.sh $V --only release; nothing uploaded"
                fi
                return 1 ;;
            *" completed success") vid=${vrow%% *} ;;
            *" completed cancelled"|*" completed timed_out") apk_redispatch_verify "${vrow%% *}" "$pre" || return 1 ;; # (never "failure": a person reads that one)
            *" completed "*) apk_missing "$pre the verify run ${vrow%% *} of $T did not succeed (https://github.com/$REPO/actions/runs/${vrow%% *}): nothing uploaded"; return 1 ;;
            *) apk_missing "$pre the verify run ${vrow%% *} of $T is still going (https://github.com/$REPO/actions/runs/${vrow%% *}): nothing uploaded, run scripts/release.sh $V --only release when it is done"; return 1 ;;
        esac
        why=$(apk_run_why "$vid" workflow_dispatch "" main "Verify the tag's signed APKs")
        [ -z "$why" ] || { apk_missing "$pre $why: nothing uploaded"; return 1; }
        rm -rf "$dir/verified"
        gh run download "$vid" -R "$REPO" -n "sculptforge-android-verified-$T" -D "$dir/verified" >/dev/null 2>&1 ||
            { apk_missing "$pre no VERIFIED-SHA256SUMS from the verify run $vid of $T: nothing uploaded"; return 1; }
        m="$dir/verified/VERIFIED-SHA256SUMS"; src=$vid
    fi
    why=$(apk_manifest_why "$m" "$pin" "$@")
    [ -z "$why" ] || { apk_missing "$pre $why (run $src): nothing uploaded; look at the run before anything else"; return 1; }
    apk_how="verified by run $src's signing job (VERIFIED-SHA256SUMS: every APK matches, the pin is ours)"
}
# apk_publish_r2 APK SHA256HEX: SF_APK_PUBLISH=1 (off by default; SF_SKIP_APK still wins, it never gets here): also put the VERIFIED arm64-v8a members' APK
# in the member sign-in service's R2 bucket (services/member-worker: android/SculptForge-android-arm64-v8a.apk = APK_OBJECT, metadata
# version = $V; /v1/apk serves it to members through a 5-minute link). R2's S3 API with curl --aws-sigv4, no wrangler and no Cloudflare
# login: the key is an R2 API token for that ONE bucket (Object Read & Write only) in ~/Work/.sf/secrets/r2-member-apk.env (0600:
# R2_ACCOUNT_ID, R2_ACCESS_KEY_ID, R2_SECRET_ACCESS_KEY; $SF_R2_ENV overrides the path). The key lives only in a 0600 curl config file
# made in a subshell with xtrace off (never argv, never echoed). SHA256HEX is the SHA-256 of the APK the verification accepted (the same bytes:
# apk_verify_by_run checked them against the signing job's manifest): the PUT carries x-amz-checksum-sha256 (base64; R2 refuses a body
# that does not match) and x-amz-meta-sha256 (hex). Afterwards HEAD the object: Content-Length, x-amz-meta-version and x-amz-meta-sha256 must
# match. A missing file, a failed PUT or a failed check is apk_missing (loud, a marker) and never stops the train.
apk_publish_r2() {
    local apk=$1 want=$2 b64 envf=${SF_R2_ENV:-$HOME/Work/.sf/secrets/r2-member-apk.env} key=android/SculptForge-android-arm64-v8a.apk
    local bucket=sculptforge-member-apk cfg hdr size got ver sum why
    why="the members' APK was not put in R2 (bucket $bucket): that download keeps the previous release's APK"
    [ -r "$envf" ] || { apk_missing "$why: no $envf (an R2 token for that bucket, Object Read & Write only)"; return 0; }
    cfg=$(mktemp "$work/r2cfg.XXXXXX") && hdr=$(mktemp "$work/r2hdr.XXXXXX") || { apk_missing "$why: no temp file in $work"; return 0; }
    # shellcheck disable=SC1090
    if ! ( set +x; . "$envf" 2>/dev/null || exit 1
           [[ "${R2_ACCOUNT_ID:-}" =~ ^[0-9a-f]{32}$ && "${R2_ACCESS_KEY_ID:-}" =~ ^[A-Za-z0-9]+$ && "${R2_SECRET_ACCESS_KEY:-}" =~ ^[A-Za-z0-9/+=_-]+$ ]] || exit 1
           umask 077
           printf '%s\n' "user = \"$R2_ACCESS_KEY_ID:$R2_SECRET_ACCESS_KEY\"" 'aws-sigv4 = "aws:amz:auto:s3"' \
               "url = \"https://$R2_ACCOUNT_ID.r2.cloudflarestorage.com/$bucket/$key\"" 'header = "x-amz-content-sha256: UNSIGNED-PAYLOAD"' > "$cfg" ) 2>/dev/null; then
        rm -f "$cfg" "$hdr"
        apk_missing "$why: $envf is unreadable or does not hold R2_ACCOUNT_ID (32 hex), R2_ACCESS_KEY_ID and R2_SECRET_ACCESS_KEY"
        return 0
    fi
    size=$(wc -c < "$apk" | tr -d ' ')
    b64=$([[ "$want" =~ ^[0-9a-f]{64}$ ]] && python3 -c 'import sys,base64;print(base64.b64encode(bytes.fromhex(sys.argv[1])).decode())' "$want" 2>/dev/null || true)
    [[ "$want" =~ ^[0-9a-f]{64}$ && -n "$b64" && "$(sha256 "$apk")" = "$want" ]] || { rm -f "$cfg" "$hdr"; apk_missing "$why: the APK does not have the SHA-256 the verification accepted"; return 0; }
    if ! ( set +x; curl -sS --fail --retry 2 --max-time 900 -K "$cfg" -H "x-amz-meta-version: $V" -H "x-amz-meta-sha256: $want" -H "x-amz-checksum-sha256: $b64" -T "$apk" -o /dev/null ) 2>/dev/null; then
        rm -f "$cfg" "$hdr"; apk_missing "$why: the PUT failed"; return 0
    fi
    if ! ( set +x; curl -sS --fail --retry 2 --max-time 60 -K "$cfg" -I -o "$hdr" ) 2>/dev/null; then
        rm -f "$cfg" "$hdr"; apk_missing "$why: the object could not be read back (HEAD)"; return 0
    fi
    got=$(tr -d '\r' < "$hdr" | awk -F': *' 'tolower($1) == "content-length" {print $2}' | tail -1)
    ver=$(tr -d '\r' < "$hdr" | awk -F': *' 'tolower($1) == "x-amz-meta-version" {print $2}' | tail -1)
    sum=$(tr -d '\r' < "$hdr" | awk -F': *' 'tolower($1) == "x-amz-meta-sha256" {print $2}' | tail -1)
    rm -f "$cfg" "$hdr"
    if [ "$got" != "$size" ] || [ "$ver" != "$V" ] || [ "$sum" != "$want" ]; then
        apk_missing "$why: it reads back as $got bytes, version \"$ver\", sha256 \"$sum\" (expected $size, \"$V\", $want)"; return 0
    fi
    ok "the members' APK is in R2 ($bucket/$key, $size bytes, version $V, sha256 ${want:0:12}...)"
}
release_apk() {
    rm -f "$work/apk-missing"
    # Off unless SF_APK_PUBLISH=1 (the one switch, see the comment above); SF_SKIP_APK=1 (the merger's 0.15.7 switch) forces it off even then.
    if [ -n "${SF_SKIP_APK:-}" ] || [ "${SF_APK_PUBLISH:-0}" != 1 ]; then # (a loud-but-green line, not a warning)
        ok "Android APKs: skipped (Android ships through Google Play only; SF_APK_PUBLISH=1 puts the signed APKs on the members' release again)"
        return 0
    fi
    [ -z "$PRE" ] || [ "$RELEASE_REPO" = "$INSIDERS_REPO" ] || return 0
    local a64= sha id c dir="$work/apk" abi f n=0 apk_how sums r lack targets=() todo=()
    rm -f "$work/apk-missing"
    if [ -z "$PRE" ]; then # stable: the members' release on $INSIDERS_REPO (made here when missing); never the public one
        if ! gh release view "$T" -R "$INSIDERS_REPO" >/dev/null 2>&1; then
            gh release create "$T" -R "$INSIDERS_REPO" --title "SculptForge $V for Android (members)" \
                --notes "SculptForge $V for Android, for members: the arm64-v8a APK for phones and tablets, x86_64 for emulators. Please report problems in #members." >/dev/null 2>&1 ||
                { apk_missing "could not create $T on $INSIDERS_REPO: $V ships without Android APKs there"; }
        fi
        targets=("$INSIDERS_REPO")
    else
        targets=("$RELEASE_REPO")
    fi
    for r in "${targets[@]}"; do [ -z "$(apk_lacks "$r")" ] || todo+=("$r"); done
    if [ "${#todo[@]}" -eq 0 ]; then ok "the Android APKs are already on ${targets[*]} $T"; return 0; fi
    sha=$(git rev-parse "$T^{commit}" 2>/dev/null) || { apk_missing "no APKs on $T: $T is not a commit here"; return 0; }
    id=$(gh run list -R "$REPO" -w android.yml -b "$T" -c "$sha" -L 1 --json databaseId -q '.[0].databaseId' 2>/dev/null || true)
    if [ -z "$id" ]; then # (0.13.1: a re-stage made a commit no Android run had built; the members' release came out empty)
        echo "   no Android run for ${sha:0:8}: starting android.yml on $T ..."
        gh workflow run android.yml -R "$REPO" --ref "$T" >/dev/null 2>&1 || true
        for _ in $(seq 1 ${SF_APK_POLLS:-30}); do
            id=$(gh run list -R "$REPO" -w android.yml -b "$T" -c "$sha" -L 1 --json databaseId -q '.[0].databaseId' 2>/dev/null || true)
            [ -n "$id" ] && break
            sleep "${SF_APK_POLL_S:-10}"
        done
        if [ -z "$id" ]; then
            apk_missing "no Android run for ${sha:0:8} even after starting one: the release ships without APKs; gh workflow run android.yml -R $REPO --ref $T"
            return 0
        fi
    fi
    # (the signing job waits for the owner's click on the android-release deployment: never hold the release on it)
    for _ in $(seq 1 ${SF_APK_RUN_POLLS:-40}); do
        [ "$(gh run view "$id" -R "$REPO" --json status -q .status 2>/dev/null)" = completed ] && break
        if [ "$(gh run view "$id" -R "$REPO" --json jobs -q '[.jobs[] | select(.name == "Sign the release APKs" and .status == "waiting")] | length' 2>/dev/null || echo 0)" != 0 ]; then
            apk_missing "the android-release deployment of run $id waits for the owner's approval (https://github.com/$REPO/actions/runs/$id): approve it, then the release adds the APKs"
            return 0
        fi
        sleep "${SF_APK_RUN_S:-30}"
    done
    c=$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion 2>/dev/null || true)
    if [ "$c" != success ] && [ "$c" != cancelled ] && declare -F infra_retry >/dev/null; then # (a dependency download refused: one rerun, like every other CI run here)
        echo "   the Android run $id is \"${c:-unknown}\": rerunning its failed jobs once ..."
        infra_retry "$id" || true
        c=$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion 2>/dev/null || true)
    fi
    if [ "$c" != success ]; then
        apk_missing "the Android run $id is \"${c:-unknown}\" after its rerun: the release ships without APKs (https://github.com/$REPO/actions/runs/$id)"
        return 0
    fi
    rm -rf "$dir/release" "$dir/verified"
    mkdir -p "$dir"
    gh run download "$id" -R "$REPO" -n sculptforge-android-release -D "$dir/release" >/dev/null 2>&1 ||
        apk_missing "no signed APKs from run $id (an artifact expires after 14 days)"
    local files=()
    while IFS= read -r f; do files+=("$f"); done < <(find "$dir" -name '*.apk' | sort)
    [ "${#files[@]}" -gt 0 ] || { apk_missing "no APK files from run $id: the release ships without them"; return 0; }
    if apk_have_signer; then # (the strong check first: the APKs themselves, against the pin)
        if ! "${SF_ANDROID_VERIFY:-$PWD/scripts/android-verify.sh}" "${files[@]}"; then
            apk_missing "REFUSED: the Android APKs of run $id are not signed with the SculptForge Android key (pin: scripts/android-cert.sha256): nothing uploaded; look at the run before anything else"
            return 0
        fi
        apk_how="verified locally with apksigner"
    else
        apk_verify_by_run "$id" "$sha" "$dir" "${files[@]}" || return 0
    fi
    echo "   Android APKs of run $id: $apk_how"
    sums="$dir/SHA256SUMS-android.txt"
    : > "$sums"
    for f in "${files[@]}"; do printf '%s  %s\n' "$(sha256 "$f")" "$(basename "$f")" >> "$sums"; n=$((n + 1)); done
    for r in "${todo[@]}"; do
        if gh release upload "$T" -R "$r" --clobber "${files[@]}" "$sums" >/dev/null 2>&1; then
            ok "$n Android APK(s) from run $id on $r $T (SHA256SUMS-android.txt)"
        else
            apk_missing "the APK upload to $r $T failed: that release ships without them"
        fi
    done
    # The members' download service (stable only: a beta must not replace what members get): the verified arm64 APK, SF_APK_PUBLISH=1.
    f=$(printf '%s\n' "${files[@]}" | grep -m1 'android-arm64-v8a.*\.apk$' || true)
    [ -z "$f" ] || a64=$(sha256 "$f") # (the bytes the verification above accepted: the R2 check carries it; the #members post does not)
    if [ "${SF_APK_PUBLISH:-}" = 1 ] && [ -z "$PRE" ]; then
        if [ -n "$f" ]; then apk_publish_r2 "$f" "$a64"; else apk_missing "the members' APK was not put in R2: no arm64-v8a APK among run $id's files"; fi
    fi
    # The count: every target release lists both APKs and the sums (an upload that "worked" but left a release short is caught here).
    for r in "${targets[@]}"; do
        lack=$(apk_lacks "$r" | paste -sd, - | sed 's/,/, /g')
        [ -z "$lack" ] || apk_missing "release $T on $r is missing $lack"
    done
    if [ ! -s "$work/apk-missing" ]; then
        # A beta's #members post comes from release.yml; a stable release's Android drop is posted by sfmonitor.
        [ -n "$PRE" ] || { herdr agent prompt sfmonitor "post in #members: SculptForge $V for Android is up for members: https://github.com/$INSIDERS_REPO/releases/tag/$T; arm64-v8a for phones and tablets" >/dev/null 2>&1 & } 2>/dev/null || true
    fi
    return 0
}

# website_run SHA: waits for the Website run of SHA's push. When its deploy job fails, a fresh run of the workflow
# on main (a rerun of the failed job can't deploy: the first attempt's github-pages artifact is still there,
# "Multiple artifacts named github-pages"). GitHub's Pages service can answer "try again later" for a while with
# its status page green (0.11.8: three runs in 15 minutes, the fourth 10 minutes later worked): then it waits
# 10 minutes before each fresh run, up to 3 of them. Any other deploy failure gets one fresh run.
website_run() {
    local id="" tries=18 c last attempt
    while [ -z "$id" ] && [ "$tries" -gt 0 ]; do
        id=$(gh run list -R "$REPO" -w pages.yml -c "$1" -e push -b main -L 1 --json databaseId -q '.[0].databaseId')
        tries=$((tries - 1))
        [ -n "$id" ] || sleep 10
    done
    [ -n "$id" ] || { echo "   no Website run found for ${1:0:8}: waiting on the live feed alone" >&2; return 0; }
    for attempt in 1 2 3 4; do
        if [ "$(gh run view "$id" -R "$REPO" --json status -q .status)" != completed ]; then
            echo "   waiting for the Website run $id ..." >&2
            gh_watch "$id" >/dev/null 2>&1 || true
        fi
        c=$(gh run view "$id" -R "$REPO" --json conclusion -q .conclusion)
        [ "$c" = success ] && return 0
        gh run view "$id" -R "$REPO" --json jobs -q '.jobs[] | select(.conclusion == "failure") | .name' 2>/dev/null |
            grep -x deploy >/dev/null ||
            die "the Website run $id: $c (https://github.com/$REPO/actions/runs/$id)" "fix it on main or start it again: gh workflow run pages.yml -R $REPO --ref main; then run again with --from site"
        [ "$attempt" -lt 4 ] ||
            die "GitHub Pages still fails to deploy after 3 fresh runs (last: https://github.com/$REPO/actions/runs/$id)" "wait, then: gh workflow run pages.yml -R $REPO --ref main; then run again with --from site"
        if gh run view "$id" -R "$REPO" --log-failed 2>/dev/null | grep -i "try again later" >/dev/null; then
            echo "   GitHub Pages said 'try again later' (run $id): waiting 10 minutes, then a fresh run ($attempt of 3)" >&2
            sleep 600
        elif [ "$attempt" -gt 1 ]; then
            die "the Website's deploy failed again (https://github.com/$REPO/actions/runs/$id)" "check the run's deploy log, fix it on main, then run again with --from site"
        else
            echo "   the Website's deploy failed (run $id): starting a fresh run on main" >&2
        fi
        last=$(gh run list -R "$REPO" -w pages.yml -e workflow_dispatch -b main -L 1 --json databaseId -q '.[0].databaseId')
        gh workflow run pages.yml -R "$REPO" --ref main >/dev/null ||
            die "can't start the Website workflow" "gh workflow run pages.yml -R $REPO --ref main; then run again with --from site"
        id="" tries=18
        while [ -z "$id" ] && [ "$tries" -gt 0 ]; do
            sleep 10
            id=$(gh run list -R "$REPO" -w pages.yml -e workflow_dispatch -b main -L 1 --json databaseId -q '.[0].databaseId')
            [ "$id" != "$last" ] || id=""
            tries=$((tries - 1))
        done
        [ -n "$id" ] || die "the fresh Website run didn't start within 3 minutes" "gh run list -R $REPO -w pages.yml -L 3; then run again with --from site"
    done
}

# release_card: the release card the CMO built (launch.py card: ~/Work/.sf/state/launch/X.Y.Z.card.jpg) goes to website/media/
# release-X.Y.Z.jpg, which the Discord post attaches. It must pass tools/check_marks_media.py (new file: OCR'd, its cache entry
# staged with it), and is staged here to ride the site commit. Missing or flagged: a WARNING and no card, never a failed release.
release_card() {
    local src=${SF_LAUNCH_DIR:-$HOME/Work/.sf/state/launch}/$V.card.jpg dst=website/media/release-$V.jpg out
    git cat-file -e "HEAD:$dst" 2>/dev/null && return 0
    if [ ! -f "$src" ]; then
        printf '   WARNING: no release card for %s (%s missing): the Discord post goes out without it; launch.py card %s builds it\n' "$V" "$src" "$V"
        return 0
    fi
    # owner 11-12 16:45: every announcement image is NEW; the CMO's used-images log refuses a picture that went out for another release
    # (only an explicit REFUSED stops the card; a missing or crashing checker never blocks a release)
    if [ -f "$HOME/Work/.sf/social/usedimg.py" ] && ! out=$(python3 "$HOME/Work/.sf/social/usedimg.py" check "$src" --ctx "release:$V" 2>&1); then
        case $out in REFUSED*)
            printf '   WARNING: the release card is a picture already used (the Discord post goes out without it):\n      %s\n' "$out"
            return 0 ;;
        esac
    fi
    mkdir -p "${dst%/*}" && cp "$src" "$dst" && lockretry git add "$dst" || { printf '   WARNING: could not stage the release card %s\n' "$dst"; return 0; }
    if out=$(python3 tools/check_marks_media.py 2>&1); then
        for f in tools/marks_media_cache.json tools/marks_media_flagged.txt; do [ ! -f "$f" ] || lockretry git add "$f"; done
        ok "release card $dst checked and staged"
    else
        printf '   WARNING: the release card is not clean or not checked (the Discord post goes out without it):\n%s\n' "$(tail -5 <<<"$out" | sed 's/^/      /')"
        git rm -q -f --cached "$dst" >/dev/null 2>&1 || true
        rm -f "$dst"
        for f in tools/marks_media_cache.json tools/marks_media_flagged.txt; do git checkout -q -- "$f" 2>/dev/null || true; done
    fi
    return 0
}

step_site() {
    release_ready
    on_main
    # A run stopped after committing the feed but before pushing it (0.11.9: a .git lock) leaves main ahead of
    # origin/main: push that first. And judge the feed by origin/main, what the site deploys, not the local file.
    local ahead
    ahead=$(git rev-list --count origin/main..HEAD)
    if [ "$ahead" -gt 0 ]; then
        push_main
        ok "pushed the $ahead commit(s) on main a stopped run had made"
        git fetch -q origin main
    fi
    release_card
    if git show origin/main:website/latest.json 2>/dev/null | grep -F "\"version\": \"$V\"" >/dev/null; then
        ok "origin/main's website/latest.json already says $V"
    else
        highlights_ok || die "the update feed needs this release's highlights" "$highlights_fix --from site"
        card_ok || die "website/index.html has no 'new in $V' card and announcement bar" "$card_fix"
        python3 -I scripts/ai3d-health.py --write >/dev/null 2>&1 || true # (the free Spaces' health note rides the feed: no block = all up)
        python3 - "$V" "$HIGHLIGHTS" "$(member_requests_file)" "$(highlights_min)" <<'PY'
import json, os, sys
v, notes, mr_file, lo = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
lines = [l.strip() for l in open(notes, encoding="utf-8") if l.strip()]
if not lo <= len(lines) <= 5:
    sys.exit(f"{notes}: want {lo}-5 highlight lines, found {len(lines)}")
with open("website/latest.json", encoding="utf-8") as f:
    feed = json.load(f)
feed["version"], feed["highlights"] = v, lines
def key(s):  # 0.11.0-beta.1 < 0.11.0, as src/core/UpdateCheck.cpp orders them
    n, _, pre = s.partition("-")
    return [int(x) for x in n.split(".")], (0, pre) if pre else (1, "")
# The membership card's "N changes in this release were members' requests": this release's count, never the last one's.
mr = int(open(mr_file).read().strip() or 0) if os.path.exists(mr_file) else 0
support = feed.get("support", {})
if mr > 0:
    support["member_requests_this_release"] = mr
else:
    support.pop("member_requests_this_release", None)
if support:
    feed["support"] = support
else:
    feed.pop("support", None)
pv = feed.get("channels", {}).get("preview", {}).get("version", "")
if pv and key(pv) <= key(v):  # stable passed the beta: Preview is offered stable (the app checks this too)
    del feed["channels"]["preview"]
    if not feed["channels"]:
        del feed["channels"]
with open("website/latest.json", "w", encoding="utf-8") as f:
    json.dump(feed, f, indent=2, ensure_ascii=False)
    f.write("\n")
PY
        sed -i.bak -E "s/\"softwareVersion\": \"[0-9.]+\"/\"softwareVersion\": \"$V\"/; s/Version [0-9]+\.[0-9]+\.[0-9]+\. All builds/Version $V. All builds/" website/index.html
        rm -f website/index.html.bak
        sed -i -E "s/(Current version: )[0-9]+\.[0-9]+\.[0-9]+\./\1$V./" website/llms.txt # the AI-readable fact sheet
        grep -qF "Current version: $V." website/llms.txt || die "website/llms.txt's 'Current version:' line didn't update" "set it by hand, commit, run again"
        grep -qF "\"softwareVersion\": \"$V\"" website/index.html && grep -qF "Version $V. All builds" website/index.html ||
            die "website/index.html's version text didn't update" "set softwareVersion and the 'Version X.Y.Z. All builds' line by hand, commit, run again"
        lockretry git add website/latest.json website/index.html website/llms.txt
        commit -m "Website: $V is the current release (feed, download text)"
        push_main
        ok "pushed the feed and home page"
    fi
    if ! git diff --cached --quiet; then  # the card alone: the feed was already out (a re-run)
        commit -m "Website: release card for $V"
        push_main
        ok "pushed the release card"
    fi
    ok "the feed commit is on main: the Website run deploys it (step sitelive waits for it, after the package steps)"
}
# sitelive: the Website deploy of the feed commit (queued + run, about 10 minutes) is waited for after the package steps, which need
# the assets but not the live site; the social post (step social) needs it live.
step_sitelive() {
    # The Website workflow deploys main's site and the newest tag's guide. Its run for the feed commit can sit queued
    # longer than any fixed wait (0.11.7: past 10 minutes), so wait for that run, then check what visitors get.
    website_run "$(git log -1 --format=%H -- website/latest.json)"
    wait_live https://sculptforge.app/latest.json "\"version\": \"$V\"" 600 ||
        die "sculptforge.app still serves the old feed after 10 minutes" "check the Website workflow: gh run list -R $REPO -w pages.yml -L 3; re-run it if it failed"
    ok "sculptforge.app/latest.json says $V"
    wait_live https://sculptforge.app/guide/whats-new.html "Version $V" 300 ||
        die "the live guide's What's New still doesn't show $V after 5 minutes" "gh workflow run pages.yml -R $REPO (it takes the guide from the newest tag), wait, run again"
    ok "the live guide shows Version $V"
}

# aur_prepare: the PKGBUILD for this tag (source tarball checksum: no release asset), committed to main. step prep runs it
# beside the Release build; step aur runs it again (nothing to do) and publishes.
aur_prepare() {
    on_main
    local sum
    sum=$(tarball_sha)
    if grep -q "^pkgver=$V\$" packaging/arch/PKGBUILD && grep -qF "'$sum'" packaging/arch/PKGBUILD; then
        ok "packaging/arch/PKGBUILD already builds $V ($sum)"
        return
    fi
    python3 - "$V" "$sum" <<'PY'
import re, sys
v, s = sys.argv[1], sys.argv[2]
p = "packaging/arch/PKGBUILD"
t = open(p, encoding="utf-8").read()
t = re.sub(r"^pkgver=.*$", f"pkgver={v}", t, count=1, flags=re.M)
t = re.sub(r"^pkgrel=.*$", "pkgrel=1", t, count=1, flags=re.M)
t = re.sub(r"^sha256sums=\('[0-9a-f]{64}'", f"sha256sums=('{s}'", t, count=1, flags=re.M)
open(p, "w", encoding="utf-8").write(t)
PY
    grep -q "^pkgver=$V\$" packaging/arch/PKGBUILD && grep -qF "'$sum'" packaging/arch/PKGBUILD ||
        die "couldn't update packaging/arch/PKGBUILD" "set pkgver=$V, pkgrel=1 and the first sha256sums entry to $sum by hand, commit, run again"
    (cd packaging/arch && makepkg --printsrcinfo > .SRCINFO) || die "makepkg --printsrcinfo failed" "run it in packaging/arch by hand, commit, run again"
    git add packaging/arch/PKGBUILD packaging/arch/.SRCINFO
    commit -m "AUR PKGBUILD builds $V"
    push_main
    ok "PKGBUILD at $V, source checksum $sum (computed here)"
}
step_aur() {
    release_ready
    aur_prepare
    aur_push
}

# aur_push: the PKGBUILD and .SRCINFO from main to the AUR, when $AUR_FLAG exists (off until the package is submitted).
aur_push() {
    if [ ! -f "$AUR_FLAG" ]; then
        echo "   AUR push off ($AUR_FLAG absent; packaging/arch/SUBMIT.md publishes the package first)"
        return
    fi
    rm -rf "$work/aur"
    GIT_SSH_COMMAND="ssh -o BatchMode=yes" git clone -q "$AUR_REPO" "$work/aur" 2>/dev/null ||
        die "can't clone $AUR_REPO" "ssh -T aur@aur.archlinux.org to check the key, run again"
    if [ -f "$work/aur/.SRCINFO" ] && grep -qx "$(printf '\tpkgver = %s' "$V")" "$work/aur/.SRCINFO"; then
        ok "AUR already at $V"; return
    fi
    cp packaging/arch/PKGBUILD packaging/arch/.SRCINFO "$work/aur/"
    (cd "$work/aur" && git add PKGBUILD .SRCINFO && commit -m "sculptforge $V" &&
        GIT_SSH_COMMAND="ssh -o BatchMode=yes" git push -q origin HEAD:master) ||
        die "pushing sculptforge $V to the AUR failed" "ssh -T aur@aur.archlinux.org to check the key, run again"
    ok "AUR at $V"
}

step_brew() {
    release_ready
    local have dmg sum
    have=$(gh_file islandmed/homebrew-tap Casks/sculptforge.rb | sed -n 's/^ *version "\(.*\)"/\1/p')
    if [ "$have" = "$V" ]; then ok "Homebrew cask already at $V"; return; fi
    dmg="SculptForge-$V-darwin-universal.dmg"
    sum=$(asset_sha "$dmg")
    YES=1 tools/publish/setup-channels.sh brew >/dev/null || die "tools/publish/setup-channels.sh brew failed" "run it by hand to see why: YES=1 tools/publish/setup-channels.sh brew"
    gh_file islandmed/homebrew-tap Casks/sculptforge.rb | grep -F "sha256 \"$sum\"" >/dev/null ||
        die "the cask doesn't carry the checksum computed here ($sum)" "compare Casks/sculptforge.rb in islandmed/homebrew-tap with $dmg's real checksum and fix it"
    ok "Homebrew cask at $V ($sum)"
}

step_scoop() {
    release_ready
    on_main
    local zip="SculptForge-$V-windows-x86_64.zip" sum m=packaging/scoop/sculptforge.json
    sum=$(asset_sha "$zip")
    if python3 - "$V" "$sum" "$m" <<'PY'
import json, sys
v, s, p = sys.argv[1:]
m = json.load(open(p, encoding="utf-8"))
sys.exit(0 if m["version"] == v and m["architecture"]["64bit"]["hash"] == s else 1)
PY
    then
        ok "$m already at $V"
    else
        python3 - "$V" "$sum" "$m" <<'PY'
import json, sys
v, s, p = sys.argv[1:]
m = json.load(open(p, encoding="utf-8"))
a = m["architecture"]["64bit"]
m["version"] = v
a["url"] = f"https://github.com/islandmed/SculptForge/releases/download/v{v}/SculptForge-{v}-windows-x86_64.zip"
a["hash"] = s
a["extract_dir"] = f"SculptForge-{v}-windows-x86_64"
open(p, "w", encoding="utf-8").write(json.dumps(m, indent=4) + "\n")
PY
        git add "$m"
        commit -m "Scoop manifest at $V"
        push_main
        ok "$m at $V ($sum)"
    fi
    scoop_push "$m"
}

# scoop_push MANIFEST: the manifest to our own bucket when it exists (off until the repository is created).
scoop_push() {
    if ! gh repo view "$SCOOP_BUCKET" >/dev/null 2>&1; then
        echo "   Scoop bucket off ($SCOOP_BUCKET absent; ScoopInstaller/Extras updates itself once it accepts the manifest)"
        return
    fi
    if gh_file "$SCOOP_BUCKET" bucket/sculptforge.json | grep -qF "\"version\": \"$V\""; then
        ok "Scoop bucket already at $V"; return
    fi
    rm -rf "$work/scoop"
    gitp clone -q --depth 1 "https://github.com/$SCOOP_BUCKET.git" "$work/scoop" ||
        die "can't clone $SCOOP_BUCKET" "check gh auth status, run again"
    mkdir -p "$work/scoop/bucket" && cp "$1" "$work/scoop/bucket/sculptforge.json"
    (cd "$work/scoop" && git checkout -q -B main && git add bucket/sculptforge.json && commit -m "sculptforge $V" && gitp push -q origin HEAD:main) ||
        die "pushing sculptforge $V to $SCOOP_BUCKET failed" "check gh auth status, run again"
    ok "Scoop bucket at $V"
}

# winget begin
# Step winget: the three manifests of packaging/winget at X.Y.Z (tools/release/winget_manifest.py), then to microsoft/winget-pkgs
# through our fork (a sparse blobless clone under $WINGET_DIR, a normal git push so the global push guard runs; never the
# contents API). While $WINGET_PR is open, its branch gets one commit that replaces the version directory and the PR is
# retitled; once it merged, every release is a PR of its own (branch sculptforge-X.Y.Z from the synced fork's master). It never fails
# the release: an error prints "winget: why" + the manual command, and step status lists it. SF_WINGET_DRY=1 renders into
# $WINGET_DIR/dry/X.Y.Z, diffs against packaging/winget and changes nothing anywhere.
WINGET_PR=464465
WINGET_PKGS=microsoft/winget-pkgs
WINGET_DIR=${SF_WINGET_DIR:-$HOME/Work/.sf/winget}
WINGET_PATH=manifests/s/SculptForge/SculptForge
WINGET_FORK_URL=${WINGET_FORK_URL:-https://github.com/$AUTHOR_NAME/winget-pkgs.git}
WINGET_WHY=
step_winget() {
    local rc=0 state_file="$WINGET_DIR/status-$V.txt"
    mkdir -p "$WINGET_DIR"
    winget_run || rc=$?
    if [ $rc -ne 0 ]; then
        echo "winget: $WINGET_WHY"
        echo "   by hand: $(resume winget | sed 's/ --from winget/ --only winget/')"
        [ -n "${SF_WINGET_DRY:-}" ] || echo "winget: NOT updated for $V: $WINGET_WHY" > "$state_file"
    fi
    return 0
}
winget_run() {
    local sha date out="$work/winget" dry=${SF_WINGET_DRY:-}
    sha=$(gh release download "$T" -R "$REPO" -p SHA256SUMS.txt -D "$work" --clobber >/dev/null 2>&1 &&
        awk -v f="SculptForge-$V-windows-x86_64.exe" '$2 == f || $2 == "*"f { print $1 }' "$work/SHA256SUMS.txt") || sha=
    [[ "$sha" =~ ^[0-9a-fA-F]{64}$ ]] || { WINGET_WHY="SculptForge-$V-windows-x86_64.exe has no checksum in the SHA256SUMS.txt of $T"; return 1; }
    date=$(gh release view "$T" -R "$REPO" --json publishedAt -q .publishedAt 2>/dev/null | cut -c1-10) || date=
    [[ "$date" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}$ ]] || { WINGET_WHY="can't read the publish date of release $T"; return 1; }
    [ -z "$dry" ] || out="$WINGET_DIR/dry/$V"
    rm -rf "$out"
    python3 -I tools/release/winget_manifest.py render "$V" --sha "$sha" --date "$date" --out "$out" ||
        { WINGET_WHY="tools/release/winget_manifest.py couldn't render packaging/winget"; return 1; }
    if [ -n "$dry" ]; then
        echo "   winget dry run: manifests for $V in $out (diff against packaging/winget):"
        diff -ru packaging/winget "$out" || true
        winget_pr_state && echo "   winget dry run: $WINGET_STATE_TEXT (nothing pushed)"
        return 0
    fi
    # the repository's copy first (check_marks.py scans it; the next release renders from it), like Scoop's
    if diff -rq packaging/winget "$out" >/dev/null; then
        ok "packaging/winget already at $V"
    else
        [ "$(git rev-parse --abbrev-ref HEAD)" = main ] && [ -z "$(git status --porcelain --untracked-files=no)" ] ||
            { WINGET_WHY="this checkout is not a clean main (packaging/winget stays at its old version)"; return 1; }
        cp "$out"/*.yaml packaging/winget/ && git add packaging/winget && commit -m "winget manifests at $V" &&
            gitp push -q origin HEAD:main || { WINGET_WHY="committing or pushing packaging/winget to main failed"; return 1; }
        ok "packaging/winget at $V ($sha)"
    fi
    winget_pr_state || return 1
    case $WINGET_STATE in
        OPEN) winget_replace "$out" || return 1 ;;
        MERGED) winget_new_pr "$out" || return 1 ;;
        *) WINGET_WHY="microsoft/winget-pkgs#$WINGET_PR is $WINGET_STATE (closed without merging?): the owner decides"; return 1 ;;
    esac
    echo "winget: $WINGET_STATE_TEXT" > "$WINGET_DIR/status-$V.txt"
    ok "$WINGET_STATE_TEXT"
}
# winget_pr_state: WINGET_STATE (OPEN, MERGED, CLOSED), WINGET_BRANCH and WINGET_TITLE of the first PR, one gh call.
winget_pr_state() {
    local line
    line=$(gh pr view "$WINGET_PR" -R "$WINGET_PKGS" --json state,headRefName,title -q '[.state, .headRefName, .title] | @tsv' 2>/dev/null) || line=
    IFS=$'\t' read -r WINGET_STATE WINGET_BRANCH WINGET_TITLE <<<"$line" || true
    [ -n "$WINGET_STATE" ] || { WINGET_WHY="can't read microsoft/winget-pkgs#$WINGET_PR"; return 1; }
    WINGET_STATE_TEXT="winget-pkgs#$WINGET_PR: $WINGET_STATE"
}
# winget_clone: the sparse blobless clone of the fork in $WINGET_DIR/fork (only manifests/s/SculptForge is checked out).
winget_clone() {
    local d="$WINGET_DIR/fork"
    if [ ! -d "$d/.git" ]; then
        rm -rf "$d"
        gitp clone -q --filter=blob:none --no-checkout "$WINGET_FORK_URL" "$d" 2>/dev/null &&
            git -C "$d" sparse-checkout set manifests/s/SculptForge || { WINGET_WHY="can't clone $WINGET_FORK_URL"; return 1; }
    fi
}
# winget_replace DIR: the open PR's branch gets one commit "Replace A with X.Y.Z"; the PR is retitled for X.Y.Z.
winget_replace() {
    local d="$WINGET_DIR/fork" want="New package: SculptForge.SculptForge version $V" old
    winget_clone || return 1
    gitp -C "$d" fetch -q --depth 1 origin "+refs/heads/$WINGET_BRANCH:refs/remotes/origin/$WINGET_BRANCH" &&
        git -C "$d" checkout -q -f -B "$WINGET_BRANCH" "refs/remotes/origin/$WINGET_BRANCH" ||
        { WINGET_WHY="can't fetch $WINGET_BRANCH from the fork"; return 1; }
    old=$(cd "$d/$WINGET_PATH" 2>/dev/null && ls | paste -sd, -) || old=
    if [ "$old" = "$V" ] && diff -rq "$1" "$d/$WINGET_PATH/$V" >/dev/null; then
        ok "fork branch $WINGET_BRANCH already carries $V"
    else
        (cd "$d" && git rm -rq --ignore-unmatch "$WINGET_PATH" && mkdir -p "$WINGET_PATH/$V" && cp "$1"/*.yaml "$WINGET_PATH/$V/" &&
            git add "$WINGET_PATH" && commit -m "Replace ${old:-the old version} with $V" && gitp push -q origin "HEAD:refs/heads/$WINGET_BRANCH") ||
            { WINGET_WHY="committing or pushing $WINGET_BRANCH to the fork failed (the global push guard refuses? read its message)"; return 1; }
    fi
    if [ "$WINGET_TITLE" != "$want" ]; then
        gh pr edit "$WINGET_PR" -R "$WINGET_PKGS" --title "$want" >/dev/null 2>&1 ||
            { WINGET_WHY="pushed $V but couldn't retitle #$WINGET_PR"; return 1; }
    fi
    WINGET_STATE_TEXT="winget-pkgs#$WINGET_PR: OPEN, at $V (waits on the moderators)"
}
# winget_new_pr DIR: the first PR merged: this release is a PR of its own (skipped when winget-pkgs has X.Y.Z or a PR for it).
winget_new_pr() {
    local d="$WINGET_DIR/fork" b="sculptforge-$V" title="SculptForge.SculptForge version $V" n url
    if gh api "repos/$WINGET_PKGS/contents/$WINGET_PATH/$V" >/dev/null 2>&1; then
        WINGET_STATE_TEXT="winget-pkgs has $V"; return 0
    fi
    n=$(gh pr list -R "$WINGET_PKGS" --author "$AUTHOR_NAME" --state all --search "$title in:title" --json number,title \
        -q ".[] | select(.title == \"$title\") | .number" 2>/dev/null | head -1) || n=
    if [ -n "$n" ]; then WINGET_STATE_TEXT="winget-pkgs#$n is the PR for $V"; return 0; fi
    winget_clone || return 1
    # branch from the FORK's master after syncing it, never from upstream: a push from upstream's tip would carry its
    # third-party commits and the global push guard scans those as ours. The fetch writes refs/remotes/origin/master
    # itself (the clone's refspec may track only one branch, and a stale tracking ref makes every commit master gained
    # since look new, with the shallow boundary's parent looking like a whole-tree add): the push range is then our
    # commit alone. Depth 2 keeps HEAD~1 present for the guard.
    gh repo sync "$AUTHOR_NAME/winget-pkgs" -b master >/dev/null 2>&1 ||
        { WINGET_WHY="gh repo sync $AUTHOR_NAME/winget-pkgs -b master failed (the fork diverged?)"; return 1; }
    gitp -C "$d" fetch -q --depth 2 --filter=blob:none origin +refs/heads/master:refs/remotes/origin/master &&
        git -C "$d" checkout -q -f -B "$b" refs/remotes/origin/master ||
        { WINGET_WHY="can't fetch master of the fork $AUTHOR_NAME/winget-pkgs"; return 1; }
    if ! git -C "$d" ls-remote --exit-code origin "refs/heads/$b" >/dev/null 2>&1; then
        (cd "$d" && mkdir -p "$WINGET_PATH/$V" && cp "$1"/*.yaml "$WINGET_PATH/$V/" && git add "$WINGET_PATH" &&
            commit -m "New version: $title" && gitp push -q origin "HEAD:refs/heads/$b") ||
            { WINGET_WHY="committing or pushing $b to the fork failed"; return 1; }
    fi
    url=$(gh pr create -R "$WINGET_PKGS" --head "$AUTHOR_NAME:$b" --base master --title "$title" \
        --body "Adds SculptForge.SculptForge $V (nullsoft installer, x64, machine scope). The installer checksum is the one in the release's SHA256SUMS.txt." 2>/dev/null) ||
        { WINGET_WHY="pushed $b to the fork but couldn't open the PR"; return 1; }
    WINGET_STATE_TEXT="winget-pkgs PR opened for $V: $url"
}
# winget end

# omarchy_prepare: the PR bump builds from the source tarball (no release asset): step prep runs it beside the Release build.
omarchy_prepare() {
    local state branch owner path=pkgbuilds/omasculpt/PKGBUILD sum pr
    pr=$(gh pr view "$OMARCHY_PR" -R omacom/omarchy-pkgs --json state,headRepositoryOwner,headRefName \
        -q '.state + " " + .headRepositoryOwner.login + " " + .headRefName' 2>/dev/null || true)
    read -r state owner branch <<<"$pr" || true
    [ "$state" = OPEN ] || die "omacom/omarchy-pkgs#$OMARCHY_PR is ${state:-unreadable}" "if it merged, open a version-bump PR for $path there and set OMARCHY_PR in this script; if it was closed, ask the owner"
    sum=$(tarball_sha)
    if gh_file "$owner/omarchy-pkgs" "$path" "$branch" | grep -x "pkgver=$V" >/dev/null; then
        ok "Omarchy PR #$OMARCHY_PR already builds $V"
        return
    fi
    gitp clone -q --depth 1 -b "$branch" "https://github.com/$owner/omarchy-pkgs.git" "$work/omarchy"
    python3 - "$V" "$sum" "$work/omarchy/$path" <<'PY'
import re, sys
v, s, p = sys.argv[1:]
t = open(p, encoding="utf-8").read()
t = re.sub(r"^pkgver=.*$", f"pkgver={v}", t, count=1, flags=re.M)
t = re.sub(r"^pkgrel=.*$", "pkgrel=1", t, count=1, flags=re.M)
t = re.sub(r"^sha256sums=\('[0-9a-f]{64}'", f"sha256sums=('{s}'", t, count=1, flags=re.M)
open(p, "w", encoding="utf-8").write(t)
PY
    (cd "$work/omarchy" && grep -q "^pkgver=$V\$" "$path" && grep -qF "'$sum'" "$path") ||
        die "couldn't update the Omarchy PKGBUILD" "edit $path on $owner/omarchy-pkgs branch $branch by hand (pkgver=$V, first sha256 $sum)"
    (cd "$work/omarchy" && git add "$path" && commit -m "omasculpt $V" && gitp push -q origin "HEAD:$branch") ||
        die "pushing to $owner/omarchy-pkgs $branch failed" "check gh auth status, then run again"
    ok "Omarchy PR #$OMARCHY_PR builds $V (author $AUTHOR_EMAIL)"
}
step_omarchy() {
    release_ready
    omarchy_prepare
}

# replies_draft: drafts only (sfmonitor reads and posts them after the release): step prep writes them beside the Release build.
replies_draft() {
    local out="release-replies-$V.md"
    awk -v h="## [$V]" 'index($0, h) == 1 {f = 1; next} /^## \[/ {f = 0} f' CHANGELOG.md > "$work/section"
    # Whole entries, the reporter's @handle, a REVIEW line where the entry may not cover the issue; issues that
    # already have our reply for $V are left out (tools/release/reply_drafts.py).
    python3 tools/release/reply_drafts.py "$V" "$work/section" "$REPO" "$T" > "$out" 2> "$work/drafts" ||
        die "couldn't write the reply drafts" "python3 tools/release/reply_drafts.py --self-test"
    ok "$(cat "$work/drafts") in $out: sfmonitor posts these (it reads them first)"
    : > "$work/replies-done"
}
step_replies() {
    release_ready
    if [ -f "$work/replies-done" ] && [ -s "release-replies-$V.md" ]; then ok "the reply drafts were written by step prep: release-replies-$V.md"; return; fi
    replies_draft
}

# One approved bust-card post for X/Bluesky/Facebook/Instagram the same hour, handed to the "input" session (~/Work/.sf/social/lockstep.py reads
# website/latest.json, which the site step wrote). Never blocks a release: no script, an error or no card line only prints a note.
step_social() {
    local ls=$HOME/Work/.sf/social/lockstep.py
    [ -f "$ls" ] || { ok "no social lockstep script here; skipped"; return; }
    python3 "$ls" "$V" website/latest.json || true
}

# Ideas that shipped leave the ideas lists, on their own: the idea queue file, the site's queue page (Shipped section; pushed by
# the 30-minute timer once main is free, because this promote holds it), and the idea's Discord post (note, Shipped tag, archived +
# locked, a post in #shipped). ~/Work/.sf/ship-sync.py reads this version's CHANGELOG section ("queue: ID" tokens from the notes, #N,
# never a fuzzy match). Never blocks a release: no script, or an error, only prints a note.
step_ideas() {
    local ss=$HOME/Work/.sf/ship-sync.py
    [ -f "$ss" ] || { ok "no ship-sync script here; skipped"; return; }
    python3 "$ss" "$V" --no-site || red "ship-sync failed: rerun $(resume ideas | sed 's/ --from ideas/ --only ideas/')"
    python3 "$ss" check "$V" || red "an idea this release credits is still open in the queue: python3 $ss $V (the REVIEW lines), then add the row to ~/Work/.sf/feedback/ship-sync-map.tsv"
}

# A beta's #testers checklist (step bump writes it, step status names it): one place both checkouts see.
# The count of member-request fragments the bump saw, outside the checkout like the testers checklist (the bump runs in the
# batch checkout, the feed step in the main one); keyed by the stable version so a beta's count carries to its release.
member_requests_file() { echo "${SF_TESTERS_DIR:-$HOME/Work/.sf/state/release-testers}/release-member-requests-${V%%-*}.txt"; }
testers_file() { echo "${SF_TESTERS_DIR:-$HOME/Work/.sf/state/release-testers}/release-testers-$V.md"; }

# release_signing_note: the release checklist's Windows line, from the run whose packages $T shipped (staging's Packages run, or
# the Release run with --rebuild). Not fully signed under SIGNING=signpath (an approval not given in time) = an UNSIGNED line to act on.
release_signing_note() {
    local run line
    if [ $MODE = rebuild ]; then
        run=$(release_run 2>/dev/null || true)
    else
        run=$(staged_run "$(git rev-parse HEAD)" 2>/dev/null || true)
    fi
    line=$( [ -z "$run" ] || signing_line "$run" || true)
    case "$line" in
        "") echo "   Windows:  signing state unknown (see the Windows job of the run that built $V)" ;;
        "Windows: signed"*|*"SIGNING off"*) echo "   Windows:  ${line#Windows: }" ;;
        *) echo "   Windows:  NOT FULLY SIGNED this release: ${line#Windows: }"
           echo "             say so in the release notes and #announcements (\"the Windows build of $V is not code-signed\"); the next release signs again" ;;
    esac
}
# mac_signing_line: the Release run's mac-result job leaves a notice (check-run annotation "macOS signing"): "macOS: Developer ID +
# notarized", "macOS: ad-hoc (no Developer ID secret)" or "macOS: NOT SIGNED (signing X, notarization Y): ..." (a failure: the
# ad-hoc .dmg shipped); empty if the job didn't run (yet).
mac_signing_line() {
    local run jid
    run=$(release_run 2>/dev/null || true)
    [ -n "$run" ] || return 0
    jid=$(gh run view "$run" -R "$REPO" --json jobs -q '.jobs[] | select(.name == "macOS signing result") | .databaseId' 2>/dev/null | head -1)
    [ -z "$jid" ] || gh api "repos/$REPO/check-runs/$jid/annotations" -q '.[] | select(.title == "macOS signing") | .message' 2>/dev/null | head -1
}
release_mac_note() {
    local line run
    line=$(mac_signing_line || true)
    case "$line" in
        "macOS: Developer ID + notarized") echo "   macOS:    Developer ID + notarized" ;;
        "macOS: ad-hoc (no Developer ID secret)") echo "   macOS:    ad-hoc (no Developer ID secret)" ;;
        "macOS: NOT SIGNED"*)
            echo "   macOS:    NOT SIGNED this release (${line#macOS: NOT SIGNED }): the ad-hoc .dmg shipped"
            echo "             fix the failed job (mac-sign or mac-notarize) of the Release run of $T; the next release signs again"
            # the release still shipped, so nobody is waiting: wake input once with the reason (not on every status call)
            if [ ! -e "$HOME/Work/.sf/state/mac-unsigned-woke-$T" ]; then
                : > "$HOME/Work/.sf/state/mac-unsigned-woke-$T" 2>/dev/null || true
                run=$(release_run 2>/dev/null || true)
                herdr agent prompt input "SculptForge $V shipped with the ad-hoc macOS .dmg: Developer ID signing or notarization failed ${line#macOS: NOT SIGNED }. Reason: the failed job of https://github.com/$REPO/actions/runs/$run (mac-sign or mac-notarize); the owner may need to act (environment testflight must accept tags v*, secrets). Not blocking the release." >/dev/null 2>&1 || true
            fi ;;
        *) echo "   macOS:    signing state unknown (see job mac-result of the Release run of $T)" ;;
    esac
}
step_status() {
    if [ -s "$work/apk-missing" ]; then
        red "   ANDROID APKs MISSING on $INSIDERS_REPO $T: $(tr '\n' ';' < "$work/apk-missing")"
        red "             fix: $(resume release)"
    fi
    if [ -n "$PUBLIC" ]; then
        echo "   Beta:     https://github.com/$REPO/releases/tag/$T (public pre-release; latest, feed, site, stores and package managers untouched)"
        echo "   Android:  the tag starts android.yml like every tag; nothing of it is published (cancel the run if it isn't wanted)"
        echo "   Posts:    none is sent by a workflow; the owner sees the words first"
        return
    fi
    if [ -n "$PRE" ]; then
        echo "   Beta:     https://github.com/$INSIDERS_REPO/releases/tag/$T (members only; nothing public)"
        echo "   Discord:  release.yml posted it in #members (DISCORD_MEMBERS_WEBHOOK)"
        echo "   Members:  onboarding adds each paying member's confirmed GitHub username to team ${INSIDERS_REPO%%/*}/insiders"
        echo "             (read on $INSIDERS_REPO only; ~/Work/.sf/members/onboard.py status)"
        if [ -f "$(testers_file)" ]; then
            echo "   Testers:  $(testers_file) (read it, then post it in #members)"
        else
            echo "   Testers:  no checklist (the note fragments had no testers: lines)"
        fi
        echo "   Stable:   when testers are happy: HIGHLIGHTS=f scripts/release.sh $BASE --yes (clears the prerelease)"
        return
    fi
    # step winget wrote its outcome (the PR's state, or why it didn't update); without it, the PR's live state
    if [ -f "$WINGET_DIR/status-$V.txt" ]; then
        echo "   $(cat "$WINGET_DIR/status-$V.txt")"
    else
        winget_pr_state >/dev/null 2>&1 || WINGET_STATE_TEXT="winget-pkgs#$WINGET_PR: unknown"
        echo "   winget: step didn't run for $V ($WINGET_STATE_TEXT); run: $(resume winget | sed 's/ --from winget/ --only winget/')"
    fi
    echo "   Release:  https://github.com/$REPO/releases/tag/$T"
    release_signing_note
    release_mac_note
    echo "   Replies:  sfmonitor posts release-replies-$V.md (after reading it). Then update the handoff note."
    # (cadence.md 11-17: the comms start the moment the release is verified, with no relay; never fails the release)
    local todo="release-${V//./}-todo.md" msg="v$V live: run release-${V//./}-todo.md now (reply drafts: $PWD/release-replies-$V.md)"
    herdr agent prompt sfmonitor "$msg" >/dev/null 2>&1 && echo "   sfmonitor: prompted ($todo)" ||
        echo "   WARNING: couldn't prompt sfmonitor; run: herdr agent prompt sfmonitor \"$msg\""
}

started=
for s in "${STEPS[@]}"; do
    [ "$s" = "$FROM" ] && started=1
    if [ -n "$ONLY" ]; then [ "$s" = "$ONLY" ] || continue; else [ -n "$started" ] || continue; fi
    CURRENT=$s
    say "$s"
    "step_$s"
done
[ -n "$started$ONLY" ] || { echo "unknown step $FROM; steps: ${STEPS[*]}"; exit 2; }
say "SculptForge $V: done"
# The promote ran through its last step (the release is published and checked): main is free again.
[ -n "$ONLY" ] || [ $MODE = stage ] || [ -n "$STAGED" ] || [ -n "$PRE" ] || hold_main_lift
# The release is out, but a release without its Android APKs is not done: the exit code says so (the promote's caller sees it).
[ ! -s "$work/apk-missing" ] || { red "SculptForge $V is out, but WITHOUT its Android APKs: $(resume release | sed 's/ --from release/ --only release/')"; exit 1; }
