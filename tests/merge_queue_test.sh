#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# scripts/merge-queue.sh run, batch mode (ctest merge_queue): the PRs' checked commits are merged in a temporary linked worktree
# (12-01: it merged FETCH_HEAD there, which a linked worktree doesn't have, so the first real batch merged nothing). Stand-in gh and a
# local bare origin with refs/pull/N/head, the script run from a linked worktree: a batch of two PRs lands on main; a conflicting PR
# is dropped and the batch goes on; a PR whose head moved after its checks is dropped; no temporary worktree is left behind.
set -euo pipefail
unset V BATCH_GO SF_BATCH_GO; unset -f before_staging_push # (a release stage that runs this suite: never its real go folder)
ROOT=$(cd "$(dirname "$0")/.." && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@example.invalid GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@example.invalid
export TMPDIR="$S/tmp"; mkdir -p "$TMPDIR" "$S/bin" "$S/q/pr"

cat > "$S/bin/gh" <<'SH'
#!/bin/sh
# Q = state dir: queue (PR numbers), pr/N (head name + the oid its checks covered), log, dispatched
echo "$*" >> "$Q/log"
case "$1 $2" in
  "pr list") cat "$Q/queue" ;;
  "pr checks") echo 0 ;;
  "pr view") case "$*" in *headRefOid*) cat "$Q/pr/$3" ;; *) cut -d' ' -f1 "$Q/pr/$3" ;; esac ;; # (the -q line: "name oid", or just the name)
  "pr edit") case "$*" in *--remove-label\ queue*) sed -i "/^$3\$/d" "$Q/queue" ;; esac ;;
  "workflow run") touch "$Q/dispatched" ;;
  "run list") [ ! -e "$Q/dispatched" ] || echo 4242 ;;
  "run view") echo "completed success" ;;
esac
exit 0
SH
sed -i "1a . \"$ROOT/tests/fake_gh_second_tries.sh\"" "$S/bin/gh"; chmod +x "$S/bin/gh"
export SECOND="$S/second" SF_SECOND_TRIES="$S/second-tries" SF_HERDR="$S/bin/herdr"; mkdir -p "$SECOND" "$SF_SECOND_TRIES"
printf '#!/bin/sh\necho "$*" >> "%s/told"\necho agent_prompted\n' "$SECOND" > "$S/bin/herdr"; chmod +x "$S/bin/herdr"
export Q="$S/q" PATH="$S/bin:$PATH" SF_GH_WAIT=/nonexistent SF_PROMOTE_WAIT_MIN=0

# origin + a clone with the script; the script runs from a linked worktree of that clone
git init -q --bare -b main "$S/origin.git"
git clone -q "$S/origin.git" "$S/seed" 2>/dev/null
cd "$S/seed"
mkdir -p scripts tools/ci
cp "$ROOT/scripts/merge-queue.sh" scripts/; cp "$ROOT/tools/ci/no_revert.py" "$ROOT/tools/ci/second_tries.py" tools/ci/
printf 'one\ntwo\nthree\n' > shared.txt
git add -A; git commit -qm seed; git push -q origin HEAD:main
SEED=$(git rev-parse HEAD)
git worktree add -q --detach "$S/caller" "$SEED"

pr() { # pr <n> <file> <text> [oid its checks covered]: a PR branch off the seed commit, published as refs/pull/<n>/head
    git -C "$S/seed" checkout -q -B "pr$1" "$SEED"
    if [ "$2" = shared.txt ]; then printf 'one\n%s\nthree\n' "$3" > "$S/seed/shared.txt"; else echo "$3" > "$S/seed/$2"; fi
    git -C "$S/seed" add -A; git -C "$S/seed" commit -qm "PR $1"
    git -C "$S/seed" push -q origin "HEAD:refs/pull/$1/head" "HEAD:refs/heads/pr$1" # (a branch too: the old script fetched it by name)
    echo "pr$1 ${4:-$(git -C "$S/seed" rev-parse HEAD)}" > "$Q/pr/$1"
}
run() { rm -f "$Q/dispatched"; : > "$Q/log"; printf '%s\n' "$@" > "$Q/queue"
    (cd "$S/caller" && bash scripts/merge-queue.sh run) > "$S/out" 2>&1 || { cat "$S/out" >&2; fail "run exited non-zero"; }; }
has() { git -C "$S/origin.git" cat-file -e "main:$1" 2>/dev/null; }
clean() { [ "$(git -C "$S/caller" worktree list | wc -l)" = 2 ] || fail "a temporary worktree is left: $(git -C "$S/caller" worktree list)"; }

# 1. two clean PRs land
pr 1 f1.txt a; pr 2 f2.txt b
run 1 2
has f1.txt && has f2.txt || { cat "$S/out" >&2; fail "a batch of two PRs did not land on main"; }
[ -z "$(git -C "$S/origin.git" for-each-ref 'refs/heads/queue/*')" ] || fail "the batch branch is left on origin"
clean

# 2. PR 4 conflicts with PR 3: dropped, PR 5 still lands; PR 6's head moved after its checks ran: dropped
pr 3 shared.txt TWO-from-3; pr 4 shared.txt TWO-from-4; pr 5 f5.txt e; pr 6 f6.txt f deadbeefdeadbeefdeadbeefdeadbeefdeadbeef
run 3 4 5 6
has f5.txt || { cat "$S/out" >&2; fail "the batch did not go on past a conflicting PR"; }
[ "$(git -C "$S/origin.git" show main:shared.txt | sed -n 2p)" = TWO-from-3 ] || fail "PR 3 did not land"
has f6.txt && fail "PR 6 landed although its head moved after its checks"
grep -q 'pr comment 4 .*conflicts' "$Q/log" || fail "the conflicting PR was not dropped with a comment"
grep -q 'pr comment 6 .*head moved' "$Q/log" || fail "the PR whose head moved was not dropped with a comment"
! grep -q 'pr comment [35] ' "$Q/log" || fail "a clean PR was dropped"
clean
echo "merge-queue batch: ok"
