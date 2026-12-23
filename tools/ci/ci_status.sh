#!/usr/bin/env bash
# ci_status.sh: appends one line per finished Actions run to status.tsv on the ci-status branch (workflow ci-status.yml), so the laptop
# learns a run is done with `git fetch` (free) instead of polling the REST API (5000 calls an hour for everyone; 11-11 it ran out).
#   line: <run id> TAB <workflow> TAB <branch> TAB <sha> TAB <conclusion> TAB <finished UTC>     (newest last, 500 lines kept)
# Every field arrives as an environment variable (RUN_ID WORKFLOW BRANCH SHA CONCLUSION, RUN_ATTEMPT), never in the command line; control
# characters are dropped. The branch is rewritten as one new parentless commit each time (--force-with-lease), so it never grows.
# Catch-up: ci-status.yml keeps ONE run at a time (concurrency cancel-in-progress), so a cancelled run's row must not be lost: this run
# also lists the recently completed runs (ONE API call) and adds a row for every CI/T0/Packages/Release/Nightly run of this repository
# that status.tsv has fewer rows for than the run's attempt number (a rerun = attempt 2 = one new row, exactly once, as gh-wait.sh
# SF_GH_WAIT_SKIP/--lines expects). The list call failing never costs the run's own row.
#   CI_STATUS_REMOTE (default: this repository over https) CI_STATUS_TOKEN (the job's GITHUB_TOKEN; none for a local test remote)
#   CI_STATUS_RUNS_FILE (a runs-list JSON instead of the API call, for the self-test) CI_STATUS_REPO (default GITHUB_REPOSITORY)
#   ci_status.sh --self-test
set -euo pipefail
if [ "${1:-}" = --self-test ]; then
  t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
  git init -q --bare "$t/origin.git"
  for i in 1 2 3; do
    CI_STATUS_REMOTE=$t/origin.git RUN_ID=$i WORKFLOW="T0 x" BRANCH="t0/fix/a b" SHA=abc$i CONCLUSION=success "$0"
  done
  RUN_ID=9 WORKFLOW=CI BRANCH=main SHA=def CONCLUSION=failure CI_STATUS_REMOTE=$t/origin.git ROWS_KEEP=3 "$0"
  out=$(git -C "$t/origin.git" show ci-status:status.tsv)
  [ "$(printf '%s\n' "$out" | wc -l | tr -d " ")" -eq 3 ] || { echo "FAIL: expected 3 kept lines: $out"; exit 1; }
  printf '%s\n' "$out" | tail -1 | awk -F'\t' '$1=="9"&&$2=="CI"&&$5=="failure"&&NF==6{ok=1}END{exit !ok}' || { echo "FAIL: last line: $out"; exit 1; }
  printf '%s\n' "$out" | awk -F'\t' 'NR==1&&$3=="t0/fix/a_b"{ok=1}END{exit !ok}' || { echo "FAIL: branch not cleaned: $out"; exit 1; }
  [ "$(git -C "$t/origin.git" rev-list --count ci-status | tr -d " ")" -eq 1 ] || { echo "FAIL: history grew"; exit 1; }
  # catch-up with a fake runs list (no network): 20 and 21 were cancelled before they ran, 22 is another repository's, 23 another workflow
  git init -q --bare "$t/o2.git"
  run() { printf '{"id":%s,"name":"%s","head_branch":"%s","head_sha":"%s","conclusion":"%s","status":"completed","run_attempt":%s,"updated_at":"%s","head_repository":{"full_name":"%s"}}' "$@"; }
  { printf '{"workflow_runs":['
    run 20 T0 "t0/x y" s20 success 1 2026-12-18T10:00:00Z o/r; printf ','
    run 21 Packages main s21 failure 1 2026-12-18T10:01:00Z o/r; printf ','
    run 22 CI main s22 success 1 2026-12-18T10:02:00Z fork/r; printf ','
    run 23 Deploy main s23 success 1 2026-12-18T10:03:00Z o/r; printf ','
    run 24 CI main s24 success 1 2026-12-18T10:04:00Z o/r
    printf ']}'; } > "$t/runs.json"
  cs() { CI_STATUS_REMOTE=$t/o2.git CI_STATUS_REPO=o/r CI_STATUS_RUNS_FILE=$t/runs.json "$0"; }
  rows() { git -C "$t/o2.git" show ci-status:status.tsv; }
  RUN_ID=24 WORKFLOW=CI BRANCH=main SHA=s24 CONCLUSION=success RUN_ATTEMPT=1 cs
  [ "$(rows | cut -f1 | tr '\n' ' ')" = "20 21 24 " ] || { echo "FAIL: catch-up rows: $(rows | cut -f1 | tr '\n' ' ')"; exit 1; }
  rows | awk -F'\t' '$1=="20"&&$3=="t0/x_y"&&$5=="success"&&$6=="2026-12-18T10:00:00Z"&&NF==6{ok=1}END{exit !ok}' || { echo "FAIL: row 20: $(rows)"; exit 1; }
  # the same event again, and an older run's event: nothing new
  RUN_ID=24 WORKFLOW=CI BRANCH=main SHA=s24 CONCLUSION=success RUN_ATTEMPT=1 cs
  RUN_ID=20 WORKFLOW=T0 BRANCH=main SHA=s20 CONCLUSION=success RUN_ATTEMPT=1 cs
  [ "$(rows | wc -l | tr -d ' ')" -eq 3 ] || { echo "FAIL: duplicate rows: $(rows)"; exit 1; }
  # a rerun (attempt 2 of run 21): exactly one new row, once
  sed -i 's/\("id":21,[^}]*"run_attempt":\)1/\12/' "$t/runs.json"
  RUN_ID=21 WORKFLOW=Packages BRANCH=main SHA=s21 CONCLUSION=success RUN_ATTEMPT=2 cs
  RUN_ID=21 WORKFLOW=Packages BRANCH=main SHA=s21 CONCLUSION=success RUN_ATTEMPT=2 cs
  [ "$(rows | awk -F'\t' '$1=="21"{n++}END{print n+0}')" -eq 2 ] || { echo "FAIL: rerun rows: $(rows)"; exit 1; }
  [ "$(rows | wc -l | tr -d ' ')" -eq 4 ] || { echo "FAIL: rerun total: $(rows)"; exit 1; }
  # the list call failing (bad file / not json): the run's own row is still written
  echo 'not json' > "$t/bad.json"
  CI_STATUS_REMOTE=$t/o2.git CI_STATUS_REPO=o/r CI_STATUS_RUNS_FILE=$t/bad.json RUN_ID=30 WORKFLOW=CI BRANCH=main SHA=s30 CONCLUSION=success RUN_ATTEMPT=1 "$0"
  CI_STATUS_REMOTE=$t/o2.git CI_STATUS_REPO=o/r CI_STATUS_RUNS_FILE=$t/missing.json RUN_ID=31 WORKFLOW=CI BRANCH=main SHA=s31 CONCLUSION=success RUN_ATTEMPT=1 "$0"
  [ "$(rows | tail -2 | cut -f1 | tr '\n' ' ')" = "30 31 " ] || { echo "FAIL: own row on API failure: $(rows)"; exit 1; }
  echo "ci_status OK"; exit 0
fi
clean() { printf '%s' "${1:-}" | tr -d '\000-\037\177' | tr ' ' '_' | cut -c1-120; }
remote=${CI_STATUS_REMOTE:-https://github.com/${GITHUB_REPOSITORY:?}}
keep=${ROWS_KEEP:-500}
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
cd "$d"
# The recently completed runs, ONE call. Failure (no token, network, rate limit) leaves runs.json empty: only the own row is written then.
: > runs.json
if [ -n "${CI_STATUS_RUNS_FILE:-}" ]; then
  cat "$CI_STATUS_RUNS_FILE" > runs.json 2>/dev/null || : > runs.json
elif [ -n "${CI_STATUS_TOKEN:-}" ] && [ -n "${GITHUB_REPOSITORY:-}" ]; then
  curl -fsS --max-time 30 -H "Authorization: Bearer $CI_STATUS_TOKEN" -H "Accept: application/vnd.github+json" \
    "${GITHUB_API_URL:-https://api.github.com}/repos/$GITHUB_REPOSITORY/actions/runs?status=completed&per_page=100" > runs.json 2>/dev/null || : > runs.json
fi
cat > rows.py <<'PY'
import collections, datetime, json, os, re, sys
def clean(v): return re.sub(r"[\x00-\x1f\x7f]", "", str(v if v is not None else "")).replace(" ", "_")[:120]
status = open("status.tsv").read().splitlines()
have = collections.Counter(l.split("\t")[0] for l in status)
env = os.environ
own_id = clean(env.get("RUN_ID", ""))
now = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
out = []
try:
    runs = json.load(open("runs.json"))["workflow_runs"]
    repo = env.get("CI_STATUS_REPO") or env.get("GITHUB_REPOSITORY", "")
    names = {"CI", "T0", "Packages", "Release", "Nightly"}
    runs = [r for r in runs if r.get("status") == "completed" and r.get("name") in names
            and (r.get("head_repository") or {}).get("full_name") == repo and clean(r.get("id")) != own_id]
    for r in sorted(runs, key=lambda r: str(r.get("updated_at"))):
        rid = clean(r.get("id"))
        if have[rid] < int(r.get("run_attempt") or 1):
            have[rid] += 1
            out.append([rid, clean(r.get("name")), clean(r.get("head_branch")), clean(r.get("head_sha")),
                        clean(r.get("conclusion")), clean(r.get("updated_at")) or now])
except Exception as e:
    print("ci_status: runs list unusable: %s" % e, file=sys.stderr)
attempt = env.get("RUN_ATTEMPT", "")
if not attempt or have[own_id] < int(attempt):
    out.append([own_id] + [clean(env.get(k)) for k in ("WORKFLOW", "BRANCH", "SHA", "CONCLUSION")] + [now])
for r in out: print("\t".join(r))
PY
git init -q
git remote add origin "$remote"
if [ -n "${CI_STATUS_TOKEN:-}" ]; then
  git config http.https://github.com/.extraheader "AUTHORIZATION: basic $(printf 'x-access-token:%s' "$CI_STATUS_TOKEN" | base64 | tr -d "\n")"
fi
export GIT_AUTHOR_NAME=github-actions GIT_AUTHOR_EMAIL=41898282+github-actions[bot]@users.noreply.github.com GIT_COMMITTER_NAME=github-actions GIT_COMMITTER_EMAIL=41898282+github-actions[bot]@users.noreply.github.com
for attempt in 1 2 3 4 5 6 7 8; do
  : > status.tsv; lease=""
  if git fetch -q --depth=1 origin ci-status 2>/dev/null; then
    git show FETCH_HEAD:status.tsv > status.tsv 2>/dev/null || : > status.tsv
    lease=$(git rev-parse FETCH_HEAD)
  fi
  # new rows against the status.tsv just fetched; if the helper itself fails, the old behaviour: the own row, always
  if ! python3 -I rows.py > rows.new 2>rows.err; then
    cat rows.err >&2
    printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$(clean "$RUN_ID")" "$(clean "$WORKFLOW")" "$(clean "$BRANCH")" "$(clean "$SHA")" "$(clean "$CONCLUSION")" "$(date -u +%FT%TZ)" > rows.new
  else cat rows.err >&2; fi
  [ -s rows.new ] || exit 0   # nothing new: already recorded (a catch-up got it)
  { cat status.tsv; cat rows.new; } | tail -n "$keep" > status.new && mv status.new status.tsv
  git add status.tsv
  tree=$(git write-tree)
  commit=$(git commit-tree "$tree" -m "ci-status: $(clean "$RUN_ID") $(clean "$CONCLUSION") +$(wc -l < rows.new | tr -d ' ')")
  if git push -q ${lease:+--force-with-lease=ci-status:$lease} origin "$commit:refs/heads/ci-status" 2>/dev/null; then exit 0; fi
  sleep $(( RANDOM % 4 + 1 ))
done
echo "ci_status: could not push after 8 tries" >&2
exit 1
