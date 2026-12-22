#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# tools/release/mac_timing.sh with stand-in commands: every verdict, a Mac that is not through in time, and who gets woken. No Mac, no PC.
set -uo pipefail
T=$(cd "$(dirname "$0")/.." && pwd)/tools/release/mac_timing.sh
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
mkdir -p "$S/bin"
printf '#!/bin/sh\necho "$*" >> "%s/herdr.log"\n' "$S" > "$S/bin/herdr"
chmod +x "$S/bin/herdr"
: > "$S/herdr.log"
export PATH="$S/bin:$PATH" SF_MAC_TIMING_DIR="$S/state" SF_MAC_TIMING_GRACE=5
cd "$S" || exit 1

says() { # says SHA COMMAND WANTED_EXIT WANTED_TEXT
    STAGE_MAC_TIMING_TEST=$2 "$T" start "$1" 1.2.3 || fail "start: $2"
    local out rc=0
    out=$("$T" collect "$1") || rc=$?
    [ $rc = "$3" ] && grep -qF -- "$4" <<<"$out" || fail "'$2': exit $rc, wanted $3; '$out', wanted '$4'"
    [ "$("$T" report "$1")" = "$out" ] || fail "'$2': the report differs: $("$T" report "$1")"
}
wakes() { sleep 0.5; [ "$(grep -c 'two release stages in a row' "$S/herdr.log" 2>/dev/null)" = "$1" ] || fail "$2: $(cat "$S/herdr.log" 2>&1)"; }

says aaaaaaaa1 "echo 'timing gate: quiet (0.4 cores busy)'; echo 'timing gate: green: 3 tests'" 0 "aaaaaaaa: green (3 tests)"
says aaaaaaaa2 "echo 'timing gate: RED: over the limit: x'; exit 1" 1 "RED (over the limit: x)"
says aaaaaaaa3 "echo 'the build failed'; exit 1" 1 "RED"
says aaaaaaaa4 "echo 'nothing ran'" 1 "RED" # exit 0 alone is no green
says aaaaaaaa5 "echo 'timing gate: green: 3 tests'; exit 1" 1 "RED"
# pc.sh shows a failed test's output by running it again: a red stays red, whatever the second one says
says aaaaaaaa6 "echo 'timing gate: RED: over the limit: x'; echo 'timing gate: NOT RUN: 5.0 cores busy'; exit 1" 1 "RED (over the limit: x)"
says aaaaaaaa7 "echo 'timing gate: RED: over the limit: x'; echo 'timing gate: green: 3 tests'; exit 1" 1 "RED (over the limit: x)"
says bbbbbbbb1 "exit 3" 0 "NOT RUN (the Mac did not answer)"
wakes 0 "one stage without a run"
says bbbbbbbb1 "exit 3" 0 "NOT RUN"
wakes 0 "the same stage once more is no second one"
says bbbbbbbb2 "echo 'timing gate: NOT RUN: 5.0 cores busy, not quiet within 180 s'; exit 1" 0 "NOT RUN (5.0 cores busy, not quiet within 180 s)"
wakes 1 "the second stage in a row"
says cccccccc1 "echo 'timing gate: green: 3 tests'" 0 green
says bbbbbbbb3 "exit 3" 0 "NOT RUN"
wakes 1 "a run in between starts the count again"

# Not through when the PC is: stopped with all it started, and no verdict of its own afterwards.
export SF_MAC_TIMING_GRACE=1
STAGE_MAC_TIMING_TEST="echo waiting; sleep 300 & echo \$! > $S/child; wait; echo 'timing gate: green: late'" "$T" start dddddddd1 1.2.4
"$T" 'done' && fail "a running job counts as ended"
for _ in $(seq 50); do [ -s "$S/child" ] && break; sleep 0.1; done
out=$("$T" collect dddddddd1) || fail "a Mac that is late stopped the stage: $out"
grep -q 'NOT RUN (not through when the PC was: waiting)' <<<"$out" || fail "late: $out"
kill -0 "$(cat "$S/child")" 2>/dev/null && fail "the late job runs on"
wakes 2 "two in a row again"

out=$("$T" collect eeeeeeee1) || fail "never started: $out"
grep -q 'NOT RUN (never started' <<<"$out" || fail "never started: $out"
[ -z "$("$T" report eeeeeeee1)" ] || fail "a report without a verdict"
echo "mac_timing test ok"
