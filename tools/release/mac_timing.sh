#!/usr/bin/env bash
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# mac_timing.sh: the strict speed checks on our own Mac, beside a release stage's work on the PC (docs/testing-flow.md "Timing gate").
#   mac_timing.sh start SHA VERSION   starts them in the background, in a checkout of its own (pc.sh runs one job per worktree: in the
#                                     stage's own checkout the PC suite would wait for the Mac)
#   mac_timing.sh done                exit 0 when they have ended
#   mac_timing.sh collect SHA         the verdict, when the PC is through: never waits for the Mac (GRACE s for one that is just ending),
#                                     a job still running is stopped. Prints it, notes it, and exits 1 only on red
#   mac_timing.sh abort SHA           the stage ended before collect: stops the job ("stopped", no entry for the two in a row); one that has
#                                     its answer is collected all the same
#   mac_timing.sh report SHA          the verdict once more, for the end of the stage (nothing when there is none)
# A "timing gate: RED" line is red, however the job ended. green = the gate said so and pc.sh ended with 0. NOT RUN = the Mac did not answer,
# went away during the run, was busy, or was not through in time: never green. Anything else is red, such as a build that fails on the Mac.
# Two stages in a row without a run wake input: somebody has to open the Mac (cto 12-22).
# STAGE_MAC_TIMING_TEST: another command (tests), run in this checkout.
set -uo pipefail
D=${SF_MAC_TIMING_DIR:-$HOME/Work/.sf/state/mac-timing}
GRACE=${SF_MAC_TIMING_GRACE:-10}
CMD="SF_NEED=os=macos SF_NO_CACHE=1 $HOME/Work/.sf/pc.sh . -L '^timing\$'"

started() { awk '{ sub(/.*\) /, ""); if ($1 != "Z") print $20 }' "/proc/$1/stat" 2>/dev/null; } # nothing for one that ended and waits to be reaped (containers)
running() { # the job of the last start is alive (its pid was not reused)
    local pid at
    [ ! -e "$D/rc" ] && [ -e "$D/job" ] && read -r pid at 2>/dev/null < "$D/job" && [ -n "$pid" ] && [ -n "${at:-}" ] && [ "$(started "$pid")" = "$at" ]
}
group_lives() { ps -eo pgid=,stat= | awk -v g="$1" '$1 == g && $2 !~ /^Z/ { n = 1 } END { exit !n }'; }
stop() { # its whole process group, and waits for all of it, not just the first one; pc.sh takes the steps on the Mac down with it
    local pid at i
    read -r pid at < "$D/job"
    kill -TERM -- "-$pid" 2>/dev/null
    for i in {1..100}; do group_lives "$pid" || return 0; sleep 0.1; done
    kill -KILL -- "-$pid" 2>/dev/null
    for i in {1..20}; do group_lives "$pid" || return 0; sleep 0.1; done
}

case ${1:-} in
start)
    sha=$2 version=$3 dir=$PWD cmd=${STAGE_MAC_TIMING_TEST-$CMD}
    mkdir -p "$D"
    running && stop
    rm -f "$D/rc" "$D/log" "$D/job" "$D/verdict"
    printf '%s\t%s\n' "$sha" "$version" > "$D/for"
    if [ -z "${STAGE_MAC_TIMING_TEST+x}" ]; then
        dir=$D/release-mac # (always this name: the Mac keeps its build folder)
        { [ -e "$dir/.git" ] && git -C "$dir" checkout -q --detach -f "$sha"; } || git worktree add -q -f --detach "$dir" "$sha" ||
            { echo "no checkout for the Mac" > "$D/log"; echo 3 > "$D/rc"; exit 0; }
    fi
    # shellcheck disable=SC2016 # (expanded by the inner shell)
    (cd "$dir" && exec setsid bash -c 'bash -c "$1" > "$2/log" 2>&1 < /dev/null; echo $? > "$2/rc.new"; mv "$2/rc.new" "$2/rc"' - "$cmd" "$D") > /dev/null 2>&1 &
    pid=$!
    for _ in 1 2 3 4 5 6 7 8 9 10; do # (a group of its own: only then is it safe to stop by group)
        [ "$(ps -o pgid= -p $pid 2>/dev/null | tr -d ' ')" = "$pid" ] && break
        sleep 0.1
    done
    echo "$pid $(started $pid)" > "$D/job"
    ;;
done)
    [ -e "$D/rc" ]
    ;;
collect)
    sha=$2
    [ -e "$D/for" ] && IFS=$'\t' read -r started_for version < "$D/for"
    [ "${started_for:-}" = "$sha" ] || { echo "strict speed checks on the Mac: NOT RUN (never started for ${sha:0:8})"; exit 0; }
    for _ in $(seq "$GRACE"); do running || break; sleep 1; done
    verdict=red why="see $D/log"
    rc=$(cat "$D/rc" 2>/dev/null)
    [ -n "$rc" ] || { running && stop; }
    if grep -q '^timing gate: RED' "$D/log" 2>/dev/null; then # first: pc.sh repeats a failed test to show its output, maybe on a busy Mac by then
        why=$(sed -n 's/^timing gate: RED: //p' "$D/log" | tail -n 1)
    elif [ -z "$rc" ]; then
        verdict=not-run why="not through when the PC was: $(tail -n 1 "$D/log" 2>/dev/null | cut -c1-120)"
    elif [ "$rc" = 0 ] && grep -q '^timing gate: green' "$D/log"; then
        verdict=green why=$(sed -n 's/^timing gate: green: //p' "$D/log" | tail -n 1)
    elif [ "$rc" = 3 ]; then
        verdict=not-run why="the Mac did not answer"
    elif [ "$rc" = 4 ] || [ "$rc" = 255 ]; then # pc.sh: lost during the tests, ssh gone during the build (a closed lid)
        verdict=not-run why="the Mac went away during the run"
    elif [ "$rc" = 6 ]; then
        verdict=not-run why="the run hung on the Mac"
    elif grep -q '^timing gate: NOT RUN' "$D/log"; then
        verdict=not-run why=$(sed -n 's/^timing gate: NOT RUN: //p' "$D/log" | tail -n 1)
    fi
    printf '%s\t%s\t%s\n' "$sha" "$verdict" "$why" > "$D/verdict"
    printf '%s\t%s\t%s\t%s\t%s\n' "$(date '+%F %H:%M')" "$version" "$sha" "$verdict" "$why" >> "$D/history.tsv"
    if [ $verdict = not-run ] && [ "$(awk -F'\t' '{s[$3] = $4; if (!($3 in n)) {n[$3] = ++k; o[k] = $3}} END {print s[o[k]] s[o[k - 1]]}' "$D/history.tsv")" = not-runnot-run ]; then
        herdr agent prompt input "The strict speed checks have not run on the Mac in two release stages in a row (now $version: $why). Please have somebody open the MacBook and leave it idle; a slowdown on macOS alone would not show until then." > /dev/null 2>&1 &
    fi
    "$0" report "$sha"
    [ $verdict != red ]
    ;;
abort)
    { [ -e "$D/for" ] && [ "$(cut -f1 "$D/for")" = "$2" ] && [ ! -e "$D/verdict" ]; } || exit 0
    if [ -e "$D/rc" ] || grep -q '^timing gate: RED' "$D/log" 2>/dev/null; then SF_MAC_TIMING_GRACE=0 "$0" collect "$2"; exit 0; fi
    running && stop
    printf '%s\tstopped\tstopped, the stage ended first\n' "$2" > "$D/verdict"
    "$0" report "$2"
    ;;
report)
    [ -e "$D/verdict" ] && IFS=$'\t' read -r sha verdict why < "$D/verdict"
    [ "${sha:-}" = "$2" ] || exit 0
    case $verdict in green) verdict="green";; red) verdict="RED";; *) verdict="NOT RUN";; esac
    echo "strict speed checks on the Mac for ${sha:0:8}: $verdict ($why)"
    ;;
*)
    sed -n '6,18s/^# \{0,1\}//p' "$0"
    exit 2
    ;;
esac
