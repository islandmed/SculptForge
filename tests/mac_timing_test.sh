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
alive() { local s; s=$(sed 's/.*) //' "/proc/$1/stat" 2>/dev/null) && [ -n "$s" ] && [ "${s%% *}" != Z ]; } # an ended one nobody reaped (containers) is not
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

# The Mac goes away mid-run (a closed lid): pc.sh ends with 255 in the build, 4 in the tests, 6 when the watchdog calls it hung. No red of
# its own, but a RED line that was there before counts.
says ccccccc21 "echo 'timing gate: green: 3 tests'" 0 green
says ccccccc22 "echo 'pc.sh: building'; exit 255" 0 "NOT RUN (the Mac went away during the run)"
says ccccccc23 "echo 'timing gate: green: 3 tests'" 0 green
says ccccccc24 "echo 'pc.sh: PC lost during the run'; exit 4" 0 "NOT RUN (the Mac went away during the run)"
says ccccccc25 "echo 'timing gate: green: 3 tests'" 0 green
says ccccccc26 "echo 'pc.sh: HUNG'; exit 6" 0 "NOT RUN (the run hung on the Mac)"
for rc in 4 6 255; do says ccccccc27 "echo 'timing gate: RED: over the limit: x'; exit $rc" 1 "RED (over the limit: x)"; done
says ccccccc28 "echo 'a.cpp:1: error: no member'; exit 1" 1 "RED"
says ccccccc29 "exit 255" 0 "NOT RUN"
wakes 1 "the Mac away in stages that do not follow each other"

# Not through when the PC is: stopped with all it started, and no verdict of its own afterwards.
export SF_MAC_TIMING_GRACE=1
STAGE_MAC_TIMING_TEST="echo waiting; sleep 300 & echo \$! > $S/child; wait; echo 'timing gate: green: late'" "$T" start dddddddd1 1.2.4
"$T" 'done' && fail "a running job counts as ended"
for _ in $(seq 50); do [ -s "$S/child" ] && break; sleep 0.1; done
out=$("$T" collect dddddddd1) || fail "a Mac that is late stopped the stage: $out"
grep -q 'NOT RUN (not through when the PC was: waiting)' <<<"$out" || fail "late: $out"
alive "$(cat "$S/child")" && fail "the late job runs on"
wakes 2 "two in a row again"

# The stage ends before collect: stopped, and not one of two in a row. One that has its answer keeps it.
says dddddddd2 "echo 'timing gate: green: 3 tests'" 0 green
says dddddddd3 "exit 3" 0 "NOT RUN"
rm -f "$S/child"
# (a child that needs a second to end, after its parent is gone: the stop waits for it too)
printf '#!/bin/bash\ntrap "sleep 1; exit" TERM\necho $$ > "%s/child"\nfor _ in {1..3000}; do sleep 0.1; done\n' "$S" > "$S/bin/slow-end"
chmod +x "$S/bin/slow-end"
STAGE_MAC_TIMING_TEST="slow-end & wait" "$T" start dddddddd4 1.2.5
for _ in $(seq 50); do [ -s "$S/child" ] && break; sleep 0.1; done
[ -z "$("$T" abort ffffffff1)" ] && alive "$(cat "$S/child")" || fail "abort for another sha touched the job"
out=$("$T" abort dddddddd4)
grep -q 'NOT RUN (stopped, the stage ended first)' <<<"$out" || fail "abort: $out"
alive "$(cat "$S/child")" && fail "the job runs on after abort"
[ -z "$("$T" abort dddddddd4)" ] || fail "abort said it twice"
wakes 2 "a stopped one does not count"
STAGE_MAC_TIMING_TEST="echo 'timing gate: RED: over the limit: x'; exit 1" "$T" start dddddddd5 1.2.5
for _ in $(seq 50); do "$T" 'done' && break; sleep 0.1; done
out=$("$T" abort dddddddd5); grep -q 'RED (over the limit: x)' <<<"$out" || fail "abort lost a red: $out"

out=$("$T" collect eeeeeeee1) || fail "never started: $out"
grep -q 'NOT RUN (never started' <<<"$out" || fail "never started: $out"
[ -z "$("$T" report eeeeeeee1)" ] || fail "a report without a verdict"
echo "mac_timing test ok"
