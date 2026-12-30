# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Sourced first by the stand-in gh of the merge queue's tests: what tools/ci/second_tries.py asks about a CI run with one Linux test job.
# $SECOND/list = the tests that needed a second try, one name a line (no file: none); $SECOND/no-upload = the job left no list.
case "$*" in
  "api --paginate --slurp "*/jobs*)
     echo '[{"jobs":[{"id":1,"name":"Changes","conclusion":"success","run_attempt":1,"started_at":"a","steps":[]},{"id":2,"name":"Linux x86_64 (1/1)","conclusion":"success","run_attempt":1,"started_at":"b","steps":[{"name":"Test (C++, Python API)","conclusion":"success"}]}]}]'
     exit 0 ;;
  "api "*/annotations) echo '[{"message":"no T0 reused for tree x: every job runs (test)"}]'; exit 0 ;;
  "run download "*)
     [ ! -e "$SECOND/no-upload" ] || exit 1
     for into; do :; done # (the last argument: -D's folder)
     mkdir -p "$into/one"
     { printf '{"job":"Linux x86_64 (1/1)","attempt":1,"failed":[],"second":['
       [ ! -e "$SECOND/list" ] || sed 's/.*/{"test":"&","why":"x.sfui:3: a is 1"}/' "$SECOND/list" | paste -sd, -
       printf ']}'; } > "$into/one/second-tries.json"
     exit 0 ;;
  "run view "*"--json headSha,conclusion") printf '{"headSha":"%s","conclusion":"success"}\n' "$(cat "$SECOND/sha")"; exit 0 ;;
esac
