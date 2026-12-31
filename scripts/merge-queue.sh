#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The merge queue (docs/merge-queue.md): agents open pull requests and add them to the queue; the release
# coordinator runs the queue, which lands them on main tested on top of main. Nobody pushes main by hand.
# (GitHub's own merge queue needs an organization-owned repository; this one belongs to a user.)
#
#   scripts/merge-queue.sh add <pr>...      queue pull requests (label "queue"); any session may do this
#   scripts/merge-queue.sh list             the queue, oldest first, with each PR's check state
#   scripts/merge-queue.sh run [--serial]   land the queue (the coordinator, in the background)
#   scripts/merge-queue.sh no-revert BASE..TIP | --merge C | --squash RESULT BRANCH
#                                           the check every landing runs (tools/ci/no_revert.py): no merge or squash
#                                           may throw away a side's change whole (0.11.1's quick-remesh near-revert);
#                                           a deliberate revert lands with SF_ALLOW_REVERT=<its commit>
#   scripts/merge-queue.sh staging [--with CMD] [REF]   the merger's batch (T2, docs/testing-flow.md): REF (default HEAD,
#                                           main merged into it) goes to the branch `staging`, the full CI runs there
#                                           while CMD runs here (e.g. '~/Work/.sf/pc.sh .', T1), and when both pass main
#                                           fast-forwards to exactly that commit. CI's run on main then reuses the
#                                           staging result (ci.yml, job Changes) instead of building it all again.
#                                           When the commit's TREE is the tree of a green full T0 (t0.yml), staging's CI skips
#                                           its Linux x86_64 test shards and the output says "T0: reused T0 <run> for tree ...".
#                                           The release packages (packages.yml) are built on the push to staging,
#                                           beside CI (a push to main builds none), and a release batch that
#                                           carries the bump (scripts/release.sh X.Y.Z --stage) gets the packages
#                                           the release promotes (only a push's run counts: tools/release/staged_run.py).
#   scripts/merge-queue.sh staging --hotfix [--with CMD] [REF]   a hotfix (scripts/release.sh X.Y.Z --stage --hotfix): REF is a
#                                           branch of the last tag, not of main. Same staging push, full CI and Packages;
#                                           main is never touched (no origin/main ancestry, no hold-main, no main push).
#
# run, batch mode (the default): main plus every queued PR merged in queue order on a branch queue/batch-<time>
# (a PR that conflicts, or whose own checks are red, is dropped with a comment and the "queue-failed" label), the
# full CI on that branch (VFX Reference Platform and Blender add-on included), and when it is green main moves to it
# (a fast-forward, so the tested tree is exactly what lands; GitHub marks the PRs merged). If main moved meanwhile
# the batch is rebuilt. A red batch falls back to --serial, which finds the PR that broke it.
# run --serial: one PR at a time: bring it up to date with main (gh pr update-branch), wait for its checks, merge.
set -euo pipefail

REPO=islandmed/SculptForge
LABEL=queue
FAILED=queue-failed
cd "$(git rev-parse --show-toplevel)"

say() { printf '\033[1m== %s\033[0m\n' "$*"; }
die() { printf '\033[1;31m%s\033[0m\n' "$*" >&2; exit 1; }

queued() { # PR numbers with the queue label, oldest first
    gh pr list -R "$REPO" --label "$LABEL" --state open --json number,createdAt -q 'sort_by(.createdAt) | .[].number'
}

ensure_labels() {
    gh label create "$LABEL" -R "$REPO" --color 0e8a16 --description "Merge queue: scripts/merge-queue.sh lands it" 2>/dev/null || true
    gh label create "$FAILED" -R "$REPO" --color d93f0b --description "Merge queue dropped it: see the comment" 2>/dev/null || true
}

drop() { # drop <pr> <why>
    gh pr edit "$1" -R "$REPO" --remove-label "$LABEL" --add-label "$FAILED" >/dev/null
    gh pr comment "$1" -R "$REPO" --body "Merge queue: dropped. $2 Fix it on the branch, then \`scripts/merge-queue.sh add $1\`." >/dev/null
    echo "   dropped #$1: $2"
}

checks_green() { # the PR's own required checks passed (skipped counts as passed)
    local bad
    bad=$(gh pr checks "$1" -R "$REPO" --required --json state -q '[.[] | select(.state != "SUCCESS" and .state != "SKIPPED")] | length' 2>/dev/null || echo x)
    [ "$bad" = 0 ]
}

# second_tries_known <sha>: the tests that passed only on a second try in the CI run wait_ci just saw all have a confirmed name
# (tools/ci/second_tries.py). Otherwise main stays, the sha is kept as green and cto is told; after the word for it the same command goes on.
CI_RUN_FILE=$(git rev-parse --absolute-git-dir)/merge-queue-run; rm -f "$CI_RUN_FILE"
second_tries_known() {
    local run
    run=$(cat "$CI_RUN_FILE" 2>/dev/null) || run=""
    [ -n "$run" ] || { echo "   the CI run's number is not known" >&2; return 1; }
    python3 -I tools/ci/second_tries.py check "$run" "$1"
}

wait_ci() { # wait_ci <branch>: dispatches the full CI on the branch, waits, returns its conclusion
    local branch=$1 sha id="" old
    sha=$(git rev-parse "origin/$branch")
    # The runs this commit already has (a gate run again on the same commit): the new one is the run not among them,
    # not the newest listed, which right after the dispatch is still an old, finished one (11-06: a failed and a
    # cancelled run were judged in 18 s while the new run was building).
    old=$(gh run list -R "$REPO" --workflow ci.yml --branch "$branch" --event workflow_dispatch --json databaseId,headSha \
        -q ".[] | select(.headSha == \"$sha\") | .databaseId")
    gh workflow run ci.yml -R "$REPO" --ref "$branch" -f full=true >/dev/null
    for _ in $(seq 60); do
        id=$(gh run list -R "$REPO" --workflow ci.yml --branch "$branch" --event workflow_dispatch --json databaseId,headSha \
            -q ".[] | select(.headSha == \"$sha\") | .databaseId" | grep -vxF -f <(printf '%s\n' $old) | head -1 || true)
        [ -n "$id" ] && break
        sleep 5
    done
    [ -n "$id" ] || die "no CI run started for $branch"
    echo "   CI: https://github.com/$REPO/actions/runs/$id" >&2
    [ -z "${CI_RUN_FILE:-}" ] || echo "$id" > "$CI_RUN_FILE"
    ci_finished "$id" || { echo unknown; return; }
    t0_reuse_note "$id"
    [ "$CI_CONCLUSION" = success ] && { echo success; return; }
    # scripts/release.sh --stage exports infra_retry: a setup-step or test-step failure gets one rerun of its failed jobs (logged;
    # a test that passes on it goes to flaky.md). Otherwise, or red again: failure.
    if declare -F infra_retry >/dev/null && infra_retry "$id"; then
        ci_finished "$id" || { echo unknown; return; }
        [ "$CI_CONCLUSION" = success ] && { echo success; return; }
    fi
    echo failure
}

# t0_reuse_note <run>: the stage output says what the run did about T0 (ci.yml step t0, tools/ci/t0_reuse.py): "reused T0 <run id> for
# tree <hash>: shards Linux x86_64 (1/2), ... skipped", or why nothing was reused. Read from the notice annotation of the run's
# Changes job (two API reads); nothing printed when it can't be read: the run's own result is what counts.
t0_reuse_note() {
    local jid msg
    jid=$(gh run view "$1" -R "$REPO" --json jobs -q '[.jobs[] | select(.name == "Changes")][0].databaseId // empty' 2>/dev/null) || return 0
    [ -n "$jid" ] || return 0
    msg=$(gh api "repos/$REPO/check-runs/$jid/annotations" -q '.[].message' 2>/dev/null | grep -E '^(reused T0|no T0 reused)' | head -1) || true
    [ -z "$msg" ] || echo "   T0: $msg" >&2
}

# ci_finished <run>: waits until the run has FINISHED and sets CI_CONCLUSION from `gh run view --json status,conclusion`. A watch
# that errors (HTTP 502, a dropped connection) says nothing about the run, so it is retried: only a finished run's conclusion is
# judged (0.14.1: a `gh run watch` error read as red while the run was still building, and every job later passed). Returns 1, with
# nothing judged, when the run's state can't be read SF_CI_ERR_MAX (default 120) polls in a row (about an hour).
ci_finished() {
    local id=$1 st errs=0 waiter=${SF_GH_WAIT:-$HOME/Work/.sf/gh-wait.sh}
    CI_CONCLUSION=""
    while :; do
        # gh-wait.sh reads the shared cache (the API budget); without it, gh run watch. Neither's exit status is used.
        if [ -x "$waiter" ]; then "$waiter" "$id" "$REPO" >/dev/null 2>&1 || true
        else gh run watch "$id" -R "$REPO" --interval 30 >/dev/null 2>&1 || true; fi
        st=$(gh run view "$id" -R "$REPO" --json status,conclusion -q '"\(.status) \(.conclusion // "")"' 2>/dev/null) || st=""
        case "$st" in
            "completed "?*) CI_CONCLUSION=${st#completed }; return 0 ;;
            "completed"*|"") errs=$((errs + 1)) ;; # unreadable, or finished without a conclusion yet
            *) errs=0 ;;                           # queued / in_progress: still going
        esac
        if [ "$errs" -ge "${SF_CI_ERR_MAX:-120}" ]; then
            echo "   CI run $id: its state could not be read $errs times in a row (gh errors); not judged red. Check https://github.com/$REPO/actions/runs/$id" >&2
            return 1
        fi
        sleep "${SF_CI_POLL_SLEEP:-30}"
    done
}

run_serial() {
    local pr
    for pr in $(queued); do
        say "#$pr"
        if ! gh pr update-branch "$pr" -R "$REPO" >/dev/null 2>&1; then
            drop "$pr" "It conflicts with main."
            continue
        fi
        sleep 10 # the update starts a new check suite
        if ! gh pr checks "$pr" -R "$REPO" --required --watch --fail-fast --interval 30 >/dev/null 2>&1 || ! checks_green "$pr"; then
            drop "$pr" "Its checks failed on top of main."
            continue
        fi
        git fetch -q origin main "pull/$pr/head"
        if ! out=$(python3 tools/ci/no_revert.py origin/main..FETCH_HEAD); then
            echo "$out" | sed 's/^/   /'
            drop "$pr" "A merge in it throws away changes from main (tools/ci/no_revert.py): $(echo "$out" | head -3 | tr '\n' ' ')"
            continue
        fi
        gh pr merge "$pr" -R "$REPO" --merge --delete-branch >/dev/null
        echo "   merged #$pr"
    done
}

BATCH_WT=""
batch_cleanup() { # the batch's temporary worktree never outlives the script (die, set -e, a signal)
    [ -z "$BATCH_WT" ] || git worktree remove --force "$BATCH_WT" >/dev/null 2>&1 || true
    BATCH_WT=""
}

run_batch() {
    local prs=() merged=() pr head sha oid base branch ci
    mapfile -t prs < <(queued)
    [ ${#prs[@]} -gt 0 ] || { echo "queue is empty"; return 0; }
    git fetch -q origin main
    base=$(git rev-parse origin/main)
    branch="queue/batch-$(date +%Y%m%d-%H%M%S)"
    say "batch $branch on main ${base:0:7}: ${prs[*]}"
    local wt
    wt=$(mktemp -d)
    BATCH_WT=$wt
    trap batch_cleanup EXIT
    git worktree add -q --detach "$wt" "$base"
    for pr in "${prs[@]}"; do
        if ! checks_green "$pr"; then
            drop "$pr" "Its own checks are not green."
            continue
        fi
        # The commit the checks ran on, and the commit we merge, must be one: fetch the PR's own ref (a fork's branch name isn't on
        # origin) and resolve it HERE: FETCH_HEAD is per worktree, so the batch worktree below has none (12-01: nothing merged).
        head="" oid=""
        read -r head oid < <(gh pr view "$pr" -R "$REPO" --json headRefName,headRefOid -q '"\(.headRefName) \(.headRefOid)"') || true
        if [ -z "$oid" ] || ! git fetch -q origin "refs/pull/$pr/head" || ! sha=$(git rev-parse -q --verify FETCH_HEAD^{commit}); then
            drop "$pr" "Its head could not be fetched."
            continue
        fi
        if [ "$sha" != "$oid" ]; then
            drop "$pr" "Its head moved after its checks ran."
            continue
        fi
        if git -C "$wt" merge -q --no-ff --no-edit -m "Merge $head (#$pr)" "$sha" >/dev/null 2>&1; then
            if out=$(cd "$wt" && python3 tools/ci/no_revert.py "$base..HEAD"); then
                merged+=("$pr")
            else
                git -C "$wt" reset -q --hard HEAD~1
                echo "$out" | sed 's/^/   /'
                drop "$pr" "It throws away changes from main (tools/ci/no_revert.py): $(echo "$out" | head -3 | tr '\n' ' ')"
            fi
        else
            if git -C "$wt" rev-parse -q --verify MERGE_HEAD >/dev/null; then git -C "$wt" merge --abort || git -C "$wt" reset -q --hard HEAD; fi
            drop "$pr" "It conflicts with main or with a PR ahead of it in the queue."
        fi
    done
    if [ ${#merged[@]} -eq 0 ]; then
        batch_cleanup
        return 0
    fi
    git -C "$wt" push -q origin "HEAD:refs/heads/$branch"
    batch_cleanup
    ci=$(wait_ci "$branch")
    [ "$ci" != unknown ] || die "CI on $branch: the run's state could not be read (gh errors, above); it is not red. The branch stays: look at the run, then run again"
    if [ "$ci" != success ]; then
        git push -q origin --delete "$branch"
        say "batch red: landing one at a time to find the PR that broke it"
        run_serial
        return
    fi
    git fetch -q origin main
    if [ "$(git rev-parse origin/main)" != "$base" ]; then
        git push -q origin --delete "$branch"
        say "main moved while the batch ran: again on the new main"
        run_batch
        return
    fi
    local tested; tested=$(git rev-parse "origin/$branch")
    second_tries_known "$tested" ||
        die "main stays: a second try without a known name (above). The branch $branch stays too; after the word: scripts/merge-queue.sh staging $tested"
    git push -q origin "origin/$branch:refs/heads/main" # a fast-forward: exactly the tree CI passed
    git push -q origin --delete "$branch"
    for pr in "${merged[@]}"; do
        gh pr edit "$pr" -R "$REPO" --remove-label "$LABEL" >/dev/null 2>&1 || true
        echo "   landed #$pr"
    done
}

# hold-main (~/Work/.sf/hold-main, SF_HOLD_MAIN in tests): sitepush.sh and queue-merge.sh don't move main while it exists. A staging
# landing takes it for its CI window and lifts it on any exit (retro 40, 11-30: two site pushes moved main while land/1130a and
# land/1130b ran their CI, and each refused "main moved", a full CI rerun). A hold already there (release.sh --stage, a hand-set
# one) is left exactly as it is; only our own, still ours when we leave, is lifted.
HOLD_MAIN=${SF_HOLD_MAIN:-$HOME/Work/.sf/hold-main}
HOLD_OURS=""
hold_main_take() { # hold_main_take <sha>
    [ -d "$(dirname "$HOLD_MAIN")" ] || return 0
    (set -C; printf 'who: merge-queue.sh staging %s (pid %s)\nwhy: staging CI runs; main must not move until it lands\nsince: %s\n' \
        "${1:0:8}" "$$" "$(date '+%F %H:%M')" > "$HOLD_MAIN") 2>/dev/null || { echo "   hold-main: already set ($(head -1 "$HOLD_MAIN" 2>/dev/null)); left as it is"; return 0; }
    HOLD_OURS="who: merge-queue.sh staging ${1:0:8} (pid $$)"
    trap hold_main_lift EXIT
    echo "   hold-main: taken for the CI window (lifted when this landing ends)"
}
hold_main_lift() {
    [ -n "$HOLD_OURS" ] && [ "$(head -1 "$HOLD_MAIN" 2>/dev/null)" = "$HOLD_OURS" ] && rm -f "$HOLD_MAIN"
    HOLD_OURS=""
}

land_staging() { # land_staging [--hotfix] [--with CMD] [REF]
    local with="" ref sha pid="" ci t0 local_rc=0 hotfix=""
    if [ "${1:-}" = --hotfix ]; then hotfix=1; shift; fi
    if [ "${1:-}" = --with ]; then with=$2; shift 2; fi
    ref=${1:-HEAD}
    sha=$(git rev-parse "$ref^{commit}") || die "no commit $ref"
    git fetch -q origin main
    if [ -z "$hotfix" ]; then
        git merge-base --is-ancestor origin/main "$sha" ||
            die "$ref does not contain origin/main: merge origin/main into it first (main must fast-forward to the tested commit)"
        [ "$sha" != "$(git rev-parse origin/main)" ] || { echo "main is already at ${sha:0:8}"; return 0; }
        python3 tools/ci/no_revert.py "origin/main..$sha" ||
            die "a merge in the batch throws away changes from the other side (above): redo it keeping both, or SF_ALLOW_REVERT=<commit> for a deliberate revert"
    else # a hotfix head is a branch of the last tag: it is never a descendant of main and never lands there from here
        ! git merge-base --is-ancestor "$sha" origin/main || die "$ref is on main already: nothing to stage as a hotfix"
    fi
    # Stopped before for its second tries (tools/ci/second_tries.py): with the word its green CI counts, without a new one; without the word, nothing.
    local green="" stopped=0
    if [ -z "$hotfix" ]; then
        green=$(python3 -I tools/ci/second_tries.py resume "$sha") || stopped=$?
        [ "$stopped" = 0 ] || [ "$stopped" = 4 ] || die "${sha:0:8} waits for the word of cto or input (above): nothing was pushed"
    fi
    if [ -n "$green" ]; then
        hold_main_take "$sha"
        say "staging ${sha:0:8} was green (run $green) and its second tries have the word: on to main"
    else
    # A CI run already live on staging (another landing, a rerun) would be cancelled by this push's runs, or cancel them
    # (retro 53, 12-01: a Packages rerun on staging cancelled a landing's CI ~45 min in). Packages on staging is not waited for (below),
    # so only ci.yml counts. Wait for it; reruns go via ~/Work/.sf/gh-rerun.sh. A hotfix pushes the same branch.
    local live
    live=$(gh run list -R "$REPO" --workflow ci.yml --branch staging --status in_progress --json databaseId -q '.[].databaseId' &&
           gh run list -R "$REPO" --workflow ci.yml --branch staging --status queued --json databaseId -q '.[].databaseId') ||
        die "staging's CI runs could not be read (gh error, above): nothing was pushed, run again"
    live=$(printf '%s' "$live" | head -3 | paste -sd' ')
    [ -z "$live" ] || die "staging has live runs ($live): a push now cancels them or is cancelled; run again when they finish (one stuck in queued: gh run cancel <id> -R $REPO)"
    [ -n "$hotfix" ] || hold_main_take "$sha"
    t0=$(date +%s)
    say "staging ${sha:0:8} ($(git log -1 --format=%s "$sha" | cut -c1-60)) on main $(git rev-parse --short origin/main)"
    # release.sh --stage exports before_staging_push: input's go is used up here, after every check that can still stop the push.
    if declare -F before_staging_push >/dev/null; then
        before_staging_push "$sha" || die "nothing was pushed: ${sha:0:8} has no go from input, or it could not be written down (above)"
        # Not for what runs from here on: a suite in --with tests this script, and would ask the real go folder about its made-up commits.
        unset -f before_staging_push go_use go_unused go_last go_refuse; unset BATCH_GO
    fi
    git push -q --force origin "$sha:refs/heads/staging"
    git fetch -q origin staging
    # The push itself starts Packages on staging (packages.yml on: push). Not waited for: a red Packages run doesn't
    # hold main (main's push then builds its own); a release checks it before tagging (release.sh step ci).
    echo "   Packages runs on the staging push"
    if [ -n "$with" ]; then
        bash -c "$with" > "/tmp/merge-queue-with-${sha:0:8}.log" 2>&1 &
        pid=$!
        echo "   alongside: $with (log /tmp/merge-queue-with-${sha:0:8}.log)"
    fi
    # SF_STAGE_CI_REUSED="<commit> <run>": release.sh --stage found that this commit only adds release paperwork to one whose
    # full CI passed (tools/release/paperwork_only.py): the same answer, not another 20 minutes of it.
    if [ -n "${SF_STAGE_CI_REUSED:-}" ]; then ci=success; echo "   CI: reused from ${SF_STAGE_CI_REUSED%% *} (run ${SF_STAGE_CI_REUSED##* }; paperwork only)"; else ci=$(wait_ci staging); fi
    if [ -n "$pid" ]; then wait "$pid" || local_rc=$?; tail -5 "/tmp/merge-queue-with-${sha:0:8}.log" | sed 's/^/   /'; fi
    [ "$ci" != unknown ] || die "CI on staging: the run's state could not be read (gh errors, above); it is not red. Look at the run, then run again"
    echo "   CI on staging: $ci; local: $([ $local_rc = 0 ] && echo ok || echo "failed ($local_rc)"); $(( $(date +%s) - t0 )) s"
    [ "$ci" = success ] && [ $local_rc = 0 ] || die "staging is red: main stays at $(git rev-parse --short origin/main); fix the batch and run again"
    if [ -n "$hotfix" ]; then
        say "hotfix ${sha:0:8} is green on staging; main stays at $(git rev-parse --short origin/main) (the promote merges it, release.sh --hotfix)"
        return 0
    fi
    # (a CI reused from another commit is that run's: SF_STAGE_CI_REUSED="<commit> <run>")
    [ -z "${SF_STAGE_CI_REUSED:-}" ] || echo "${SF_STAGE_CI_REUSED##* }" > "$CI_RUN_FILE"
    second_tries_known "$sha" || die "main stays at $(git rev-parse --short origin/main): a second try without a known name (above); ${sha:0:8} is kept as green"
    fi
    # A release being promoted on this machine (scripts/release.sh X.Y.Z --yes) holds main until it is done: wait
    # (up to SF_PROMOTE_WAIT_MIN, default 180), then land this batch on top of it.
    local lock waited=0 holder pid start ver
    lock="$(git rev-parse --git-common-dir)/sf-promoting"
    # Held = its pid is alive AND started when the lock says (scripts/release.sh writes "pid start-time version"): a
    # crashed promote's lock, or one whose pid was reused, doesn't hold anything.
    while [ -f "$lock" ] && read -r pid start ver < "$lock" && [ -n "$pid" ] &&
        [ "$(cut -d' ' -f22 "/proc/$pid/stat" 2>/dev/null)" = "$start" ]; do
        [ $waited = 0 ] && echo "   main waits for the $ver promote (pid $pid) to finish"
        [ $waited -lt $(( ${SF_PROMOTE_WAIT_MIN:-180} * 60 )) ] ||
            die "the $ver promote still holds main after ${SF_PROMOTE_WAIT_MIN:-180} min: staging ${sha:0:8} is green, run again when it is done"
        sleep 30; waited=$(( waited + 30 ))
    done
    git fetch -q origin main
    # What that promote pushed after its tag (site, feed, What's New, AUR version lines) is release paperwork: land the
    # batch on top of it with a merge. tools/release/paperwork_only.py --post-tag checks main's new commits AND the
    # landing tree against the staged one (never src/, tests/, the build, workflows or an app input such as
    # website/founding.json). A conflict, a revert or a stale tree stops; nothing picks a side.
    if [ $waited -gt 0 ] && ! git merge-base --is-ancestor origin/main "$sha"; then
        local tree merged base
        base=$(git merge-base origin/main "$sha")
        python3 tools/release/paperwork_only.py --post-tag "$base" origin/main ||
            die "main got more than release paperwork while the promote ran (above): merge origin/main into the batch and run again"
        tree=$(git merge-tree --write-tree --no-messages "$sha" origin/main) ||
            die "the batch conflicts with main's release paperwork: merge origin/main into it by hand and run again"
        merged=$(git commit-tree "$tree" -p "$sha" -p origin/main -m "Merge the release paperwork from main into staging ${sha:0:8}")
        python3 tools/release/paperwork_only.py --post-tag "$sha" "$merged" ||
            die "the merged tree differs from the tested ${sha:0:8} in more than paperwork (above): run again"
        python3 tools/ci/no_revert.py --merge "$merged" && python3 tools/ci/no_revert.py --stale origin/main "$merged" ||
            die "the paperwork merge ${merged:0:8} fails the revert or stale-tree check (above)"
        echo "   main got release paperwork while waiting: landing ${merged:0:8} = tested ${sha:0:8} + paperwork only (checked)"
        sha=$merged
    fi
    git merge-base --is-ancestor origin/main "$sha" ||
        die "main moved while staging ran ($(git rev-parse --short origin/main)): merge it in and run again"
    git push -q origin "$sha:refs/heads/main" # a fast-forward: exactly the tree CI passed
    say "main is now ${sha:0:8}"
    hold_main_lift
}

case ${1:-} in
no-revert)
    shift
    python3 tools/ci/no_revert.py "$@"
    ;;
staging)
    shift
    land_staging "$@"
    ;;
add)
    shift
    [ $# -gt 0 ] || die "usage: scripts/merge-queue.sh add <pr>..."
    ensure_labels
    for pr in "$@"; do
        gh pr edit "$pr" -R "$REPO" --add-label "$LABEL" --remove-label "$FAILED" >/dev/null 2>&1 ||
            gh pr edit "$pr" -R "$REPO" --add-label "$LABEL" >/dev/null
        echo "queued #$pr"
    done
    ;;
list)
    gh pr list -R "$REPO" --label "$LABEL" --state open --json number,title,headRefName,createdAt,statusCheckRollup \
        -q 'sort_by(.createdAt) | .[] | "#\(.number)  \(.headRefName)  \([.statusCheckRollup[]? | .conclusion // .status] | unique | join(","))  \(.title)"'
    ;;
run)
    ensure_labels
    if [ "${2:-}" = --serial ]; then run_serial; else run_batch; fi
    ;;
*)
    sed -n '5,28p' "$0" | sed 's/^# \{0,1\}//'
    exit 2
    ;;
esac
