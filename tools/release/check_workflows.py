#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The members' publishing path stays locked down (docs/releasing.md, "Secrets"). scripts/release.sh check and ctest
(release_workflows) run this; it fails when

  - release.yml has a `uses:` that isn't a local workflow or pinned to a full 40-hex commit SHA,
  - release.yml has no job in `environment: member-release` holding INSIDERS_REPO_TOKEN, or that job can write
    (contents: write) or isn't limited to betas,
  - any workflow's job reads INSIDERS_REPO_TOKEN outside a GitHub Environment (environment secrets are invisible
    there anyway, so such a job is a sign someone put the token back at repository level),
  - any workflow uses pull_request_target; a workflow pull requests run (forks too) reads a secret or asks for write;
    a workflow_run job uses the triggering run's branch/commit without the head_repository guard; any `uses:` isn't
    pinned to a full commit SHA (the repository also requires that, Settings > Actions),
  - release.yml turns on shell tracing (set -x) that would log values,
  - build once, promote (docs/releasing.md): a job reads UPDATE_SIGNING_KEY outside the environments `release` and
    `member-release`; release.yml's publish isn't in `release`; locate doesn't pick the packages with
    tools/release/staged_run.py; a publisher doesn't need job verify or re-check the checksums
    (tools/release/verify_staged.py); packages.yml reads any secret, or a job of it uploads packages without a
    pinned actions/attest-build-provenance step, or an attest step has no retry (check_attest_retry: the first
    `id: attest` continue-on-error, a second try gated on its failure that can fail the job).
  - allow-list (check_allowlist): every `uses:` in .github/workflows/*.yml and .github/actions/*/action.yml is a local
    `./` path, a GitHub-owned action (actions/*, github/*) or a line of .github/allowed-actions.txt (the repo's
    Settings > Actions allow-list, mirrored), and a third-party one is pinned to a full SHA; a `pending-owner:` line
    there warns (the owner hasn't allowed that action yet) but passes. Offline: never calls the GitHub API.
  - build once by key: packages.yml filters its pushes by `paths:` (tools/release/build_inputs.txt is the one list of
    build inputs; a filter skipped 0.11.14's staging push), or has no job reuse picking the earlier run with
    tools/release/staged_run.py --before-run (only older runs, so two runs never wait for each other).
  - a job publishes twice to PyPI/TestPyPI from one folder without removing the first upload's *.publish.attestation
    files (check_second_publish),
  - integrations.yml (the Blender/Maya lanes) runs on anything but tag pushes, has an unpinned `uses:` or shell
    tracing, reads a secret other than UPDATE_SIGNING_KEY (in `environment: release`, by a job that can't write), or
    publishes without re-checking SHA256SUMS.txt.sig against the app's key (openssl pkeyutl -verify).
  - t0.yml (T0 on GitHub's runners, ~/Work/.sf/t0-ci.sh) runs on anything but pushes to main and t0/**, can write,
    reads a secret, has an unpinned `uses:` or shell tracing, saves a cache in a step not limited to main (t0/ runs
    only restore), or can end red (its job must be continue-on-error: the verdict is the summary, a red T0 emails nobody).
  - another workflow that runs on branch pushes would also run for t0/** refs (branches-ignore them).
  - nightly.yml (the free-runner nightly jobs) runs on anything but its schedule (main only) and a dispatch, reads a
    secret, can write, has a job without timeout-minutes or over 60, saves a cache from a run not on main, or has shell
    tracing; ci-status.yml doesn't record its runs (results come through the ci-status branch, never a poll); ci.yml's
    build job has no timeout-minutes or one over 60.
  - ci.yml's T0 reuse (tools/ci/t0_reuse.py: the stage's Linux x86_64 shards stand on a green full T0 of the identical tree): the
    step runs only on a full workflow_dispatch (never a push or pull request), can't be continue-on-error (a failed lookup fails the
    job, never skips tests), and the build matrix is the one the changes job filtered (fromJSON of its `matrix` output) with
    every platform still listed (ARM64, macOS, Windows are never T0's).
  - Android release signing (android.yml): ANDROID_KEYSTORE_B64 / ANDROID_KEY_PASSWORD are read only by the job
    android-release-sign, which runs in `environment: android-release`, only on `refs/tags/v*` (an `if:` as well), can't
    write, never traces or puts the password on a command line, deletes the keystore in an `if: always()` step, and
    checks the certificate with scripts/android-verify.sh; android.yml has no pull_request trigger, and a job on every
    non-tag run asserts the signing job was skipped.
  - the iPad's TestFlight upload (ios.yml): the upload key, certificate and profile secrets are read only by the job `testflight`
    (in `environment: testflight`, a dispatch on refs/heads/main only, no PR trigger, can't write, never traces, `--check` first, an
    `if: always()` step deleting the temporary keychain); no job-level env reads the runner/steps/job context (it makes the
    whole workflow unparseable and no run starts, 12-05).
  - Google Play releases (play.yml): ANDROID_UPLOAD_KEYSTORE_B64 / _KEYSTORE_PASSWORD / _KEY_PASSWORD are read only by the job
    publish, which runs in `environment: play`, only on `refs/tags/v*` (an `if:` as well), has `id-token: write` (Workload
    Identity Federation) and `contents: read` and nothing else, never traces or puts a password on a command line (jarsigner's
    `-storepass:env` / `-keypass:env` only), deletes the keystore in an `if: always()` step, decodes it with umask 077 and checks
    the certificate with scripts/android-play-verify.sh; the workflow is workflow_dispatch only; no other job has any write or
    `id-token` permission; the store notes of a tag without a notes file are generated in a job without secrets
    (`python3 -I tools/android/fastlane_changelog.py`, from the tag's own CHANGELOG.md) and reach publish as an artifact; no `${{ inputs.* }}` inside a `run:` script (inputs reach scripts through env: only).
  - a workflow_dispatch input named *_tag (verify_tag) is in the concurrency group of its workflow and keeps
    cancel-in-progress false while it is set: dispatches run on ref main, so without it every verify and every main push
    shares one group and cancels the others (0.15.0 and 0.14.8 verifies, 11-30).
  - a workflow with a dispatch-only job in an `environment:` (the upload/deploy) has the event
    name in its concurrency group and never cancel-in-progress: true for a dispatch (ios.yml: a push to main cancelled two
    TestFlight runs, 12-07); the input in that job's `if:` (testflight) is in the group too, so a run waiting for the environment
    approval holds only the group of the other gated dispatches (12-08: it kept every dispatch of main pending for 2 h).

  - macOS Developer ID (check_mac_sign, check_mac_notarize; docs/releasing.md "macOS signing and notarization"): the MAC_DEVID_*
    secrets are read only by release.yml's job mac-sign (and mac-gate, for their presence); the job is in `environment: release`
    on a GitHub runner, takes no job-level env, can't write, is limited to non-beta non-dry runs (a maintainer's mac_sign_test dry
    run excepted), and every step except the gate step runs only when the gate found the certificate secret (so without it the job
    does nothing: simulated for a missing secret below), reads a secret only as a step env var of the same name, never prints it,
    and removes its keychain in an always() step. The ASC_* notarization key is read (besides ios.yml's testflight job) only by
    release.yml's job mac-notarize, in `environment: testflight` on a GitHub runner, which needs mac-sign, never sees the
    certificate, attests the notarized .dmg (twice, check_attest_retry) and removes the key file in an always() step. publish needs
    both (and mac-gate) but runs whether or not they succeeded (a failure ships the ad-hoc .dmg, mac-result reports it) and swaps
    the signed .dmg in (verify_staged.py --replace-dmg, which changes nothing when it refuses) before the version-less copies and
    the checksums, only when mac-notarize signed.

Plain text parsing (no PyYAML): workflows here keep jobs at two spaces and their keys at four.
"""
import fnmatch
import re
import sys
from pathlib import Path

TOKEN = "secrets.INSIDERS_REPO_TOKEN"
MEMBER_ENV = "member-release"
SIGNING = "secrets.UPDATE_SIGNING_KEY"
SIGNPATH = "secrets.SIGNPATH_API_TOKEN"
SIGNING_ENVS = {"release", MEMBER_ENV}
ANDROID_SECRET = re.compile(r"secrets\.ANDROID_(KEYSTORE_B64|KEY_PASSWORD)\b")
ANDROID_ENV = "android-release"
ANDROID_JOB = "android-release-sign"
PLAY_SECRET = re.compile(r"\bANDROID_UPLOAD_(KEYSTORE_B64|KEYSTORE_PASSWORD|KEY_PASSWORD)\b")
PLAY_ENV = "play"
PLAY_JOB = "publish"
SUMS_JOBS = ("sums", "wheel-sums")  # packages.yml: checksums of attested files, nothing of their own to attest
ATTEST = re.compile(r"uses:\s*actions/attest-build-provenance@[0-9a-f]{40}\b")
MAC_JOB = "mac-sign"
MAC_NOTARIZE_JOB = "mac-notarize"
MAC_RESULT_JOB = "mac-result"
MAC_GATE_JOB = "mac-gate"  # the ubuntu job that asks whether the secrets exist, so mac-sign needs no macOS runner when they do not
MAC_SECRET = re.compile(r"secrets\.(MAC_DEVID_\w+)")
MAC_SECRETS = {"MAC_DEVID_P12_B64", "MAC_DEVID_P12_PASSWORD"}
NOTARIZE_SECRETS = {"ASC_KEY_ID", "ASC_ISSUER_ID", "ASC_KEY_P8"}
MAC_GATE = "steps.gate.outputs.on == 'true'"
PINNED = re.compile(r"^[\w.-]+/[\w./-]+@[0-9a-f]{40}(\s+#\s*\S.*)?$")


def jobs(text):
    """{job id: its lines} for the top-level `jobs:` block."""
    out, cur, inside = {}, None, False
    for line in text.splitlines():
        if re.match(r"^jobs:\s*$", line):
            inside = True
            continue
        if inside and re.match(r"^\S", line):
            inside = False
        if not inside:
            continue
        m = re.match(r"^  ([\w-]+):\s*$", line)
        if m:
            cur = m.group(1)
            out[cur] = []
        elif cur:
            out[cur].append(line)
    return out


def environment(lines):
    for line in lines:
        m = re.match(r"^    environment:\s*([^#\s]+)", line)
        if m:
            return m.group(1).strip("'\"")
    return None


def paths(body, key):
    """The globs of `key:` (path / subject-path) in the job's upload-artifact / attest step: inline or a `|` block."""
    want = "upload-artifact" if key == "path" else "attest-build-provenance"
    # (signing-* uploads are SignPath's input: unsigned copies for a request, not packages; packages.yml job windows)
    out, lines = set(), "\n".join(s for s in re.split(r"\n(?=\s*- )", body)
                                  if want in s and not re.search(r"^\s+name:\s*signing-", s, re.M)).splitlines()
    for i, line in enumerate(lines):
        m = re.match(rf"^(\s+){key}:\s*(.*?)\s*$", line)
        if not m:
            continue
        if m.group(2) and m.group(2) != "|":
            out.add(m.group(2))
            continue
        for nxt in lines[i + 1:]:
            if len(nxt) - len(nxt.lstrip()) <= len(m.group(1)) or not nxt.strip():
                break
            out.add(nxt.strip())
    return out


ONLY_REFUSED = "inputs.only == 'windows' && (github.ref == 'refs/heads/main' || github.ref == 'refs/heads/staging' || !startsWith(github.ref, 'refs/heads/'))"


ONLY_OFF = "inputs.only != 'windows'"
SIGN_DISPATCH = "github.event_name == 'workflow_dispatch' && inputs.sign_test == true"
# What a trial build must not do: attest (public for good), sign, read a secret, save a cache (actions/cache saves at the end of the job)
LASTING = re.compile(r"uses:\s*(?:actions/attest|actions/cache(?:/save)?@|signpath/|sigstore/)|secrets\.|\b(?:signtool|cosign|gh attestation)\b", re.I)


def check_only_windows(pk):
    """only=windows builds a branch's Windows packages to try them: no step of job windows attests, signs or saves a cache then (run
    51387708811 put a trial build's exes into the public transparency log). Such a step needs an `if:` that rules the mode out, joined
    with &&: ONLY_OFF itself, or SIGN / SAVE_CACHE where their definition is false in this mode. Anything else counts as running."""
    if "inputs.only" not in pk:
        return []
    errs, lines = [], jobs(pk).get("windows", [])
    env = [l.strip() for l in lines if re.match(r"^      SIGN(?:_TEST|_POLICY)?:", l)]
    sign_off = all(l.count("inputs.sign_test") == l.count(f"{SIGN_DISPATCH} && {ONLY_OFF}") for l in env)
    if not sign_off:
        errs.append(f"packages.yml: job windows: SIGN, SIGN_TEST and SIGN_POLICY take sign_test only as `{SIGN_DISPATCH} && {ONLY_OFF}` (only=windows never signs)")
    save = re.findall(r"^  SAVE_CACHE:\s*(.*?)\s*$", pk, re.M)
    save_off = len(save) == 1 and "||" not in save[0] and save[0].startswith("${{ github.ref == 'refs/heads/main' &&")  # (ONLY_REFUSED: never on main)
    for s, cond in steps_of(lines):
        parts = [] if not cond or "||" in cond else [x.strip() for x in cond.split("&&")]
        off = ONLY_OFF in parts or (sign_off and "env.SIGN == 'true'" in parts) or (save_off and "env.SAVE_CACHE == 'true'" in parts)
        if LASTING.search(s) and not off:
            errs.append(f"packages.yml: job windows: `{s.strip().splitlines()[0][:80]}` attests, signs or saves a cache with only=windows too (`if: {ONLY_OFF}`, joined with &&)")
    return errs


def check_signing(pk):
    """packages.yml reads exactly one secret: the SignPath token, in job windows, in steps that run only when
    SIGN == 'true' (repository variable SIGNING=signpath, on staging or a tag), never on pull_request or t0/**. A signing
    request may fail without failing the job (continue-on-error on the action step, release policy only: the unsigned
    build ships, never a stuck release); a signature that came back must still verify."""
    errs = []
    names = set(re.findall(r"secrets\.(\w+)", pk))
    if names - {"SIGNPATH_API_TOKEN"}:
        errs.append(f"packages.yml: reads {sorted(names - {'SIGNPATH_API_TOKEN'})} (staging builds see no secret but the SignPath token)")
    on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", pk, re.M)
    on = on.group(0) if on else pk.split("\njobs:")[0]
    if re.search(r"\b(pull_request|pull_request_target|issue_comment|workflow_run)\b|t0/", on):
        errs.append("packages.yml: runs on pull requests, t0/** or other triggers than push to main/staging, the nightly schedule, dispatch and call "
                    "(SIGNPATH_API_TOKEN must never be reachable there)")
    # only=windows (a branch's Windows packages alone) never on what a release takes; release.yml refuses such a run by its missing jobs
    if "inputs.only" in pk and "        if: " + ONLY_REFUSED + "\n        run: throw " not in pk:
        errs.append(f"packages.yml: `only` needs the step that refuses it on main, staging and tags (`if: {ONLY_REFUSED}`, then throw)")
    # Build once: the release promotes the staging push's run. Without a run per main push, the nightly is the check that packaging works.
    if not re.search(r"^  push:\s*\n\s+branches:\s*\[[^\]]*\bstaging\b", on, re.M):
        errs.append("packages.yml: doesn't run on pushes to staging (the release promotes that run)")
    if not re.search(r"^  schedule:\s*\n\s+- cron:", on, re.M) and not re.search(r"^\s+branches:\s*\[\s*main\b", on, re.M):
        errs.append("packages.yml: neither a push to main nor a schedule runs it (nothing would notice broken packaging before a release stage)")
    pj = jobs(pk)
    for job, lines in pj.items():
        body = "\n".join(lines)
        if SIGNPATH not in body and "signpath/" not in body:
            continue
        if job != "windows":
            errs.append(f"packages.yml: job {job} uses SIGNPATH_API_TOKEN / the signing action (only job windows may)")
            continue
        sign = [l for l in lines if re.match(r"^      SIGN:", l)]
        if len(sign) != 1 or "vars.SIGNING == 'signpath'" not in sign[0] or "refs/heads/main" in sign[0] \
                or "refs/heads/staging" not in sign[0] or "startsWith(github.ref, 'refs/tags/v')" not in sign[0] \
                or "pull_request" in sign[0] or "t0/" in sign[0]:
            errs.append("packages.yml: job windows needs env SIGN limited to vars.SIGNING == 'signpath' on staging and tags (not main: "
                        "no approval for a run that is never released)")
        # SignPath's test policy (self-signed certificate: worse than unsigned for users) is only for a maintainer's dispatch
        for l in lines:
            if re.search(r"test-signing|SIGNPATH_TEST_POLICY_SLUG|sign_test", l) and not l.lstrip().startswith("#") \
                    and re.match(r"^      (SIGN|SIGN_TEST|SIGN_POLICY):", l) \
                    and "github.event_name == 'workflow_dispatch' && inputs.sign_test == true" not in l:
                errs.append("packages.yml: the SignPath test policy / sign_test must be limited to github.event_name == 'workflow_dispatch'")
        if "SIGN_POLICY" in body and not any(re.match(r"^      SIGN_POLICY:", l) for l in lines):
            errs.append("packages.yml: job windows uses SIGN_POLICY without defining it")
        steps = re.split(r"\n(?=      - )", body)
        actions = 0
        for st in steps:
            if SIGNPATH not in st:
                continue
            actions += 1
            toks = [l.strip() for l in st.splitlines() if SIGNPATH in l]
            if len(toks) != 1 or not re.fullmatch(r"api-token:\s*\$\{\{\s*secrets\.SIGNPATH_API_TOKEN\s*\}\}", toks[0]):
                errs.append("packages.yml: SIGNPATH_API_TOKEN must only be the api-token: input of a signing step")
            if not re.search(r"^\s+(- )?if:\s*env\.SIGN == 'true'(\s*&&\s*steps\.[\w-]+\.outcome == 'success')?\s*$", st, re.M):
                errs.append("packages.yml: a step with SIGNPATH_API_TOKEN isn't limited by `if: env.SIGN == 'true'` "
                            "(optionally `&& steps.<id>.outcome == 'success'`, nothing wider)")
            if not re.search(r"uses:\s*signpath/github-action-submit-signing-request@[0-9a-f]{40}\b", st):
                errs.append("packages.yml: SIGNPATH_API_TOKEN goes only to signpath/github-action-submit-signing-request, pinned by SHA")
            if re.search(r"(^|[\s;])set\s+-[a-wyz]*x|ACTIONS_STEP_DEBUG|\becho\b.*TOKEN", st):
                errs.append("packages.yml: shell tracing or echo near the SignPath token")
        if actions == 0:
            errs.append("packages.yml: job windows names SignPath but no step passes api-token")
        if body.count("verify_signed.ps1") < actions:
            errs.append("packages.yml: every SignPath signing step must be followed by tools/ci/verify_signed.ps1 (a failed signature fails the job)")
        if "title=Windows signing" not in body or "GITHUB_STEP_SUMMARY" not in body:
            errs.append("packages.yml: job windows has no 'Windows: signed/unsigned' summary and notice (scripts/release.sh --stage prints it)")
        # continue-on-error only on a SignPath request, only for the release policy (the test dry run must fail loudly)
        for st in re.split(r"\n(?=      - )", body):
            coe = re.findall(r"^\s+(?:- )?continue-on-error:\s*(.*?)\s*(#.*)?$", st, re.M)
            if not coe:
                continue
            if st.startswith("      - ") and "signpath/github-action-submit-signing-request@" in st \
                    and coe == [("${{ env.SIGN_TEST != 'true' }}", coe[0][1])]:
                continue
            if ATTEST.search(st) and re.search(r"^(?:      - |        )id:\s*attest\s*$", st, re.M) and [c[0] for c in coe] == ["true"]:
                continue  # the first of an attest pair (check_attest_retry)
            errs.append("packages.yml: job windows may continue-on-error only on a SignPath request step, as "
                        "${{ env.SIGN_TEST != 'true' }}, or the first try of an attest (a signature that came back and doesn't verify must fail the job)")
        if re.search(r"name:\s*windows\w", body):
            errs.append("packages.yml: an artifact named windows* is taken for a package (job sums, release.yml)")
    return errs


JOB_CAP_MINUTES = 60  # free standard runners: a hung job stops here instead of after GitHub's 6 hours (45 until 12-01: the slowest test shard reached 46.5 min; retros row)


REMEASURE_CAP_MINUTES = 15  # the budget remeasure's own step (tools/test/run.py --remeasure), on top of JOB_CAP_MINUTES


def remeasure_steps(lines):
    return [(text, cond) for text, cond in steps_of(lines) if "tools/test/run.py --remeasure " in text]


def step_minutes(text):
    m = re.search(r"^        timeout-minutes:\s*(\d+)\s*$", text, re.M)
    return int(m.group(1)) if m else 0


def check_remeasure(lines):
    """A test step that only lists its over-budget tests (--remeasure-later) needs the step that judges them, or the budget
    is silently never checked: one such step, with its own timeout and time limit, after failures too, reading each list."""
    body = "\n".join(l for l in lines if not l.lstrip().startswith("#"))
    lists = re.findall(r"--remeasure-later[ =]+(\S+)", body)
    if not lists:
        return []
    steps = remeasure_steps(lines)
    if len(steps) != 1:
        return [f"test steps list over-budget tests, but {len(steps)} steps run tools/test/run.py --remeasure (need exactly one)"]
    text, cond = steps[0]
    errs = []
    if not 0 < step_minutes(text) <= REMEASURE_CAP_MINUTES:
        errs.append(f"the remeasure step needs timeout-minutes, at most {REMEASURE_CAP_MINUTES}")
    limit = re.search(r"--time-limit[ =]+(\d+)", text)
    if not limit or not 0 < int(limit.group(1)) < step_minutes(text) * 60:
        errs.append("the remeasure step needs --time-limit under its timeout-minutes (or running out of time says nothing)")
    if "!cancelled()" not in (cond or "") or "success()" in cond or "continue-on-error" in text or "||" in text.split("run:", 1)[-1]:
        errs.append("the remeasure step must run after a red test step too (!cancelled()) and its red must count "
                    "(no continue-on-error, no ||)")
    errs += [f"the remeasure step doesn't read {f}" for f in sorted(set(lists)) if f not in text]
    for step, _ in steps_of(lines):  # a test step the remeasure step never asks about can't make it run
        if "--remeasure-later" in step:
            i = re.search(r"^      (?:- |  )id:\s*([\w-]+)", step, re.M)
            if not i or not re.search(rf"steps\.{i.group(1)}\.outcome\b", text):
                errs.append("a --remeasure-later step needs an id whose steps.<id>.outcome the remeasure step reads")
    return errs


def job_cap(lines):
    """A job's timeout-minutes: set, a plain number, at most JOB_CAP_MINUTES, plus the remeasure step's own minutes."""
    steps = remeasure_steps(lines)
    cap = JOB_CAP_MINUTES + (min(step_minutes(steps[0][0]), REMEASURE_CAP_MINUTES) if len(steps) == 1 else 0)
    got = [re.match(r"^    timeout-minutes:\s*(\S+)", l) for l in lines]
    got = [m.group(1) for m in got if m]
    if not got:
        return [f"no timeout-minutes (at most {cap})"]
    if not got[0].isdigit() or int(got[0]) > cap:
        return [f"timeout-minutes {got[0]} (at most {cap})"]
    return []


def check_t0_reuse(ci):
    """ci.yml's T0 reuse: the step that may drop the Linux x86_64 shards from the build matrix (tools/ci/t0_reuse.py)."""
    errs = []
    steps = [(t, c) for t, c in steps_of(jobs(ci).get("changes", [])) if "t0_reuse.py" in t]
    if len(steps) != 1:
        return [f"ci.yml: exactly one step of job changes runs tools/ci/t0_reuse.py (found {len(steps)})"]
    text, cond = steps[0]
    if cond is None or "github.event_name == 'workflow_dispatch'" not in cond or "inputs.full == true" not in cond or "||" in cond:
        errs.append("ci.yml: the T0 reuse step must run only `if: github.event_name == 'workflow_dispatch' && inputs.full == true ...` "
                    "(the staging batch's dispatch; never a push or a pull request, no ||)")
    if re.search(r"^\s+continue-on-error:", text, re.M):
        errs.append("ci.yml: the T0 reuse step is continue-on-error (a failing lookup must fail the job, never skip tests)")
    if not re.search(r"^      matrix:\s*\$\{\{\s*fromJSON\(needs\.changes\.outputs\.matrix\)\s*\}\}\s*$", "\n".join(jobs(ci).get("build", [])), re.M):
        errs.append("ci.yml: job build's matrix must be fromJSON(needs.changes.outputs.matrix) (the list the T0 reuse step filtered)")
    for key in ("linux-x86_64", "linux-arm64", "macos", "windows"):
        if f'"key":"{key}"' not in ci:
            errs.append(f"ci.yml: the build matrix lost the {key} jobs (only a full green T0 may drop Linux x86_64's, in tools/ci/t0_reuse.py)")
    if "secrets." in text:
        errs.append("ci.yml: the T0 reuse step reads a secret")
    return errs


def check_scheduled(name, text):
    """A scheduled workflow (nightly.yml): runs on its schedule (main, the default branch) or a maintainer's dispatch only,
    reads no secret, can't write, every job capped (job_cap), caches saved by main's runs only, no shell tracing."""
    errs = []
    on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", text, re.M)
    on = on.group(0) if on else text.split("\njobs:")[0]
    triggers = set(re.findall(r"^  ([\w-]+):", on, re.M))
    if triggers - {"schedule", "workflow_dispatch"} or "schedule" not in triggers:
        errs.append(f"{name}: must run on its schedule and workflow_dispatch only (got {sorted(triggers)}): "
                    "a schedule runs on main alone, a dispatch is a maintainer's")
    if "secrets." in text:
        errs.append(f"{name}: reads a secret")
    if re.search(r":\s*write\b", text) or not re.search(r"^permissions:\s*\n\s+contents:\s*read\s*$", text, re.M):
        errs.append(f"{name}: permissions must be contents: read only")
    for job, lines in jobs(text).items():
        errs += [f"{name}: job {job}: {e}" for e in job_cap(lines)]
    for step in re.split(r"\n(?=      - )", text):
        if re.search(r"actions/cache(/save)?@", step):
            cond = re.search(r"^\s+(?:- )?if:\s*(.*?)\s*$", step, re.M)
            if not cond or cond.group(1) != "github.ref == 'refs/heads/main'":
                errs.append(f"{name}: saves a cache in a step not limited to main (if: github.ref == 'refs/heads/main'; "
                            "a dispatch on another branch only restores)")
    for n, line in enumerate(text.splitlines(), 1):
        if re.search(r"(^|[\s;])set\s+-[a-wyz]*x", line):
            errs.append(f"{name}:{n}: shell tracing (set -x)")
    return errs


def check_tag_inputs(files):
    """A workflow_dispatch input named *_tag (verify_tag: the dispatch runs on main, not on the tag, unlike release.yml's `tag`) must be in the concurrency group and out of cancel-in-progress's reach."""
    errs = []
    for name, text in files.items():
        m = re.search(r"^  workflow_dispatch:\s*\n((?:    .*\n|[ \t]*\n|[ \t]*#.*\n)*)", text, re.M)
        tags = re.findall(r"^      (\w+_tag\w*):", m.group(1), re.M) if m else []
        if not tags:
            continue
        c = re.search(r"^concurrency:\s*\n((?:[ \t]+.*\n|[ \t]*\n)*)", text, re.M)
        group = re.search(r"^\s+group:(.*)$", c.group(1), re.M) if c else None
        cancel = re.search(r"^\s+cancel-in-progress:(.*)$", c.group(1), re.M) if c else None
        for t in tags:
            ref = re.compile(r"\binputs\." + t + r"\b")
            if not group or not ref.search(group.group(1)):
                errs.append(f"{name}: the concurrency group omits inputs.{t} (dispatches run on main: every one would cancel the others)")
            if not cancel:
                errs.append(f"{name}: no cancel-in-progress that is false while inputs.{t} is set")
            elif not re.search(r"^\s*false\s*(#.*)?$|!\s*" + ref.pattern, cancel.group(1)):
                errs.append(f"{name}: cancel-in-progress can be true while inputs.{t} is set (a verify run would be cancelled)")
    return errs


def check_dispatch_cancel(files):
    """A workflow with a dispatch-only job in an `environment:` (the TestFlight upload) keeps push runs and dispatches in separate concurrency groups and never lets cancel-in-progress cancel a dispatch."""
    errs = []
    for name, text in files.items():
        on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", text, re.M)
        on = on.group(0) if on else text.split("\njobs:")[0]
        if not re.search(r"^\s+workflow_dispatch\s*:", on, re.M):
            continue
        # a job in an environment that runs only for a dispatch (ios.yml testflight); a deploy that also runs on push (pages.yml) may cancel
        gated = [re.search(r"^    if:.*github\.event_name == 'workflow_dispatch'.*$", "\n".join(lines), re.M)
                 for lines in jobs(text).values() if re.search(r"^    environment:", "\n".join(lines), re.M)]
        gated = [m for m in gated if m]
        if not gated:
            continue
        c = re.search(r"^concurrency:\s*\n((?:[ \t]+.*\n|[ \t]*\n)*)", text, re.M)
        if not c:
            continue
        group = re.search(r"^\s+group:(.*)$", c.group(1), re.M)
        cancel = re.search(r"^\s+cancel-in-progress:\s*(.*?)\s*(#.*)?$", c.group(1), re.M)
        if not cancel or re.fullmatch(r"true|\$\{\{\s*true\s*\}\}", cancel.group(1)):
            errs.append(f"{name}: cancel-in-progress is true for a workflow with a dispatchable deploy job (a push would cancel a running dispatch: ios.yml TestFlight, 12-07)")
        elif "workflow_dispatch" not in cancel.group(1) and cancel.group(1) != "false":
            errs.append(f"{name}: cancel-in-progress does not exclude workflow_dispatch (github.event_name != 'workflow_dispatch')")
        if cancel and cancel.group(1) != "false" and not (group and "github.event_name" in group.group(1)):
            errs.append(f"{name}: the concurrency group omits github.event_name (a push run's cancel would hit the dispatch in the same group)")
        # a run waiting for the environment approval holds its group (ios.yml 12-08: one waiting TestFlight dispatch kept every later
        # dispatch of main pending for 2 h): the input that turns the gated job on must split the group
        for m in gated:
            for inp in sorted(set(re.findall(r"\binputs\.(\w+)", m.group(0)))):
                if not (group and f"inputs.{inp}" in group.group(1)):
                    errs.append(f"{name}: the concurrency group omits inputs.{inp} (a dispatch waiting on the environment approval would hold the group of every other dispatch)")
    return errs


def check_android(files):
    """The permanent Android release key (docs/releasing.md): see the module docstring."""
    errs = []
    for name, text in files.items():
        if name != "android.yml" and re.search(r"\bANDROID_(KEYSTORE_B64|KEY_PASSWORD)\b", text):
            errs.append(f"{name}: reads the Android release key (only android.yml's {ANDROID_JOB} may)")
    text = files.get("android.yml")
    if text is None:
        return errs
    on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", text, re.M)
    on = on.group(0) if on else text.split("\njobs:")[0]
    if re.search(r"^\s+pull_request(_target)?\s*:", on, re.M):
        errs.append("android.yml: runs on pull requests (the signing secrets live in this workflow)")
    if re.search(r"^\s*permissions:\s*write-all\b|^\s+(contents|id-token|actions|packages):\s*write\b", text, re.M):
        errs.append("android.yml: can write")
    for job, lines in jobs(text).items():
        body = "\n".join(lines)
        if job != ANDROID_JOB:
            if ANDROID_SECRET.search(body):
                errs.append(f"android.yml: job {job} reads the Android release key (only {ANDROID_JOB} may)")
            continue
        if environment(lines) != ANDROID_ENV:
            errs.append(f"android.yml: {job} is not in `environment: {ANDROID_ENV}` (the owner's approval, tags v* only)")
        if not any(re.match(r"^    if:", l) and "refs/tags/v" in l for l in lines):
            errs.append(f"android.yml: {job} has no job-level `if:` limiting it to refs/tags/v* (the environment rule is not the only lock)")
        if not ANDROID_SECRET.search(body):
            errs.append(f"android.yml: {job} does not read the Android release key")
        if re.search(r"\bset\s+-\w*x|\bset\s+-o\s+xtrace", body):
            errs.append(f"android.yml: {job} turns on shell tracing (it would log the password)")
        if re.search(r"(--ks-pass|--key-pass)[ =]+(?!env:)|-(store|key)pass\b", body):
            errs.append(f"android.yml: {job} gives apksigner a password that is not `env:` (a command line shows in the process list)")
        if re.search(r"(echo|printf|cat)\b[^\n]*\$\{?ANDROID_KEY_PASSWORD", body):
            errs.append(f"android.yml: {job} prints the key password")
        if re.search(r":\s*write\b", body):
            errs.append(f"android.yml: {job} can write")
        cleanup = [b for b in re.split(r"\n(?=\s*- )", body) if re.search(r"^\s*(-\s+)?if:\s*always\(\)", b, re.M) and "rm -f" in b]
        if not cleanup:
            errs.append(f"android.yml: {job} has no `if: always()` step deleting the keystore")
        if "android-verify.sh" not in body:
            errs.append(f"android.yml: {job} does not check the certificate against the pin (scripts/android-verify.sh)")
        if "umask 077" not in body:
            errs.append(f"android.yml: {job} decodes the keystore without umask 077")
    if ANDROID_JOB not in jobs(text):
        errs.append(f"android.yml: no job {ANDROID_JOB}")
    if not any(f"needs.{ANDROID_JOB}.result" in "\n".join(l) and "skipped" in "\n".join(l) for l in jobs(text).values()):
        errs.append(f"android.yml: no job asserting {ANDROID_JOB} is skipped on runs that are not a release tag")
    return errs


IOS_SECRET = re.compile(r"secrets\.(ASC_\w+|APPLE_TEAM_ID|DIST_\w+)\b")
IOS_ENV = "testflight"
IOS_JOB = "testflight"


def check_ios(files):
    """The iPad's TestFlight upload (ios.yml, scripts/ios-testflight.sh): see the module docstring."""
    errs = []
    for name, text in files.items():
        for job, lines in jobs(text).items():
            # (12-05: a job-level env reading the runner context made the whole workflow unparseable; no run started, no error shown)
            if re.search(r"^    env:\s*\n(?:      .*\n?|\s*\n)*", "\n".join(lines) + "\n", re.M):
                envblock = re.search(r"^    env:\s*\n((?:      .*\n|\s*\n)*)", "\n".join(lines) + "\n", re.M)
                if envblock and re.search(r"\$\{\{[^}]*\b(runner|steps|job)\.", envblock.group(1)):
                    errs.append(f"{name}: job {job}'s job-level env reads the runner/steps/job context (not available there: the workflow fails to parse)")
        # (release.yml's mac-notarize job may read the three App Store Connect API key values: notarytool; check_mac_notarize limits it)
        outside = without_job(text, MAC_NOTARIZE_JOB) if name == "release.yml" else text
        if name != "ios.yml" and IOS_SECRET.search(outside):
            errs.append(f"{name}: reads the iPad's upload secrets (only ios.yml's {IOS_JOB} job may)")
    text = files.get("ios.yml")
    if text is None:
        return errs
    on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", text, re.M)
    on = on.group(0) if on else text.split("\njobs:")[0]
    if re.search(r"^\s+pull_request(_target)?\s*:", on, re.M):
        errs.append("ios.yml: runs on pull requests (the upload secrets live in this workflow)")
    if re.search(r"^\s*permissions:\s*write-all\b|^\s+(contents|id-token|actions|packages):\s*write\b", text, re.M):
        errs.append("ios.yml: can write")
    for job, lines in jobs(text).items():
        body = "\n".join(lines)
        if job != IOS_JOB:
            if IOS_SECRET.search(body):
                errs.append(f"ios.yml: job {job} reads the upload secrets (only {IOS_JOB} may)")
            continue
        if environment(lines) != IOS_ENV:
            errs.append(f"ios.yml: {job} is not in `environment: {IOS_ENV}` (the owner's approval, main only)")
        ifs = [l for l in lines if re.match(r"^    if:", l)]
        if not any("workflow_dispatch" in l and "refs/heads/main" in l for l in ifs):
            errs.append(f"ios.yml: {job} has no job-level `if:` limiting it to a dispatch on refs/heads/main (the environment rule is not the only lock)")
        if not IOS_SECRET.search(body):
            errs.append(f"ios.yml: {job} does not read the upload secrets")
        if re.search(r"\bset\s+-\w*x|\bset\s+-o\s+xtrace", body):
            errs.append(f"ios.yml: {job} turns on shell tracing (it would log values)")
        if re.search(r"(echo|printf|cat)\b[^\n]*\$\{?(ASC_KEY_P8|DIST_\w+)", body):
            errs.append(f"ios.yml: {job} prints a secret")
        if re.search(r":\s*write\b", body):
            errs.append(f"ios.yml: {job} can write")
        cleanup = [b for b in re.split(r"\n(?=\s*- )", body) if re.search(r"^\s*(-\s+)?if:\s*always\(\)", b, re.M) and "delete-keychain" in b]
        if not cleanup:
            errs.append(f"ios.yml: {job} has no `if: always()` step deleting the temporary keychain")
        if not re.search(r"^\s+shell:\s*bash\b", body, re.M):
            errs.append(f"ios.yml: {job} has no `shell: bash` step (GitHub's default shell has no pipefail: `script | tee` hides a failed upload, 12-07)")
        if "ios-testflight.sh --check" not in body:
            errs.append(f"ios.yml: {job} does not run scripts/ios-testflight.sh --check before the upload")
    if IOS_JOB not in jobs(text):
        errs.append(f"ios.yml: no job {IOS_JOB}")
    errs += check_ios_runs(text, on)
    return errs


def check_ios_runs(text, on):
    """ios.yml holds three macOS runners per run for up to an hour: it must not start for a site-only push, must cancel a
    superseded push run, and must skip the release bump commit's push (the tag's run builds the same tree)."""
    errs = []
    push = re.search(r"^  push:\s*\n((?:    .*\n|\s*\n)*)", on, re.M)
    if not push or not re.search(r"^    tags:", push.group(1), re.M):
        errs.append("ios.yml: no push of tags v* (the release's run stays)")
    plist = re.search(r"^    paths:\s*\n((?:      - .*\n)+)", push.group(1) if push else "", re.M)
    if not plist:
        errs.append("ios.yml: the push has no `paths:` list (a site-only push would hold three macOS runners for an hour)")
    elif re.search(r"website|README|docs/|\*\*/\*\.md|^      - '\*\*'", plist.group(1), re.M | re.I):
        errs.append("ios.yml: the paths: list names the website, README or docs (those pushes must not start the iPad build)")
    if re.search(r"^\s+paths-ignore:", on, re.M):
        errs.append("ios.yml: paths-ignore beside paths: GitHub rejects both on one event")
    conc = re.search(r"^concurrency:\s*\n((?:  .*\n)+)", text, re.M)
    if not conc or not re.search(r"^  cancel-in-progress:.*event_name != 'workflow_dispatch'", conc.group(1), re.M):
        errs.append("ios.yml: concurrency must cancel a superseded push run (cancel-in-progress: event_name != 'workflow_dispatch'; a TestFlight dispatch never cancels)")
    for job in ("simulator", "store-simulator", "device"):
        body = "\n".join(jobs(text).get(job, []))
        if "startsWith(github.event.head_commit.message, 'Release ')" not in body or "startsWith(github.ref, 'refs/heads/')" not in body:
            errs.append(f"ios.yml: job {job} must skip the release bump commit's push to a branch (`if: ${{{{ !(github.event_name == 'push' && startsWith(github.ref, 'refs/heads/') && startsWith(github.event.head_commit.message, 'Release ')) }}}}`: the tag's run builds the same tree)")
    return errs


def check_play(files):
    """The Google Play lane (play.yml): see the module docstring."""
    errs = []
    for name, text in files.items():
        if name != "play.yml" and PLAY_SECRET.search(text):
            errs.append(f"{name}: reads the Play upload key (only play.yml's {PLAY_JOB} may)")
        if name != "play.yml" and re.search(r"google-github-actions/auth\b|workload_identity_provider", text):
            errs.append(f"{name}: authenticates to Google (only play.yml's {PLAY_JOB} may)")
    text = files.get("play.yml")
    if text is None:
        return errs
    on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", text, re.M)
    on = on.group(0) if on else text.split("\njobs:")[0]
    if re.findall(r"^  (\w+)\s*:", on, re.M) != ["workflow_dispatch"]:
        errs.append("play.yml: must run on workflow_dispatch only (never push, pull_request, schedule: the credentials live here)")
    # (an input never reaches a script as text: `${{ inputs.x }}` is allowed in `if:`, `run-name:` and an `env:` value, not in run: or with:)
    for n, line in enumerate(text.splitlines(), 1):
        if re.search(r"\$\{\{[^}]*\binputs\.", line) and not re.match(r"^\s*(?:-\s+)?(?:if|run-name):|^\s+[A-Z][A-Z0-9_]*:\s*\$\{\{", line):
            errs.append(f"play.yml:{n}: `${{{{ inputs.* }}}}` outside an `if:`, run-name or env value (a typed input would be code in a script)")
    # (send_all sends every waiting change of the app for review: only a person's typed input may fill it, never the workflow)
    if any(m != '"$SEND_ALL"' for m in re.findall(r"--send-all[ =]+(\"[^\"]*\"|\S+)", text)) or \
            any(v.strip() != "${{ inputs.send_all }}" for v in re.findall(r"\bSEND_ALL\s*[:=](.*)", text)):
        errs.append("play.yml: --send-all may only pass on the typed input (SEND_ALL: ${{ inputs.send_all }}, --send-all \"$SEND_ALL\")")
    sa = re.search(r"^      send_all:\s*\n((?:        .*\n)+)", text, re.M)
    if "--send-all" in text and not (sa and re.search(r"^        default: ''\s*$", sa.group(1), re.M)):
        errs.append("play.yml: the input send_all must exist with default '' (a run holds unless a person types the words)")
    # (live_code names the one release Production may hold at that commit: a person reads it in Play Console, the workflow never knows it)
    if any(m != '"$LIVE_CODE"' for m in re.findall(r"--live-code[ =]+(\"[^\"]*\"|\S+)", text)) or \
            any(v.strip() != "${{ inputs.live_code }}" for v in re.findall(r"\bLIVE_CODE\s*[:=](.*)", text)):
        errs.append("play.yml: --live-code may only pass on the typed input (LIVE_CODE: ${{ inputs.live_code }}, --live-code \"$LIVE_CODE\")")
    lc = re.search(r"^      live_code:\s*\n((?:        .*\n)+)", text, re.M)
    if "--live-code" in text and not (lc and re.search(r"^        default: ''\s*$", lc.group(1), re.M)):
        errs.append("play.yml: the input live_code must exist with default '' (Production must be empty unless a person types the live version code)")
    if re.search(r"\bset\s+-\w*x|\bset\s+-o\s+xtrace", text):
        errs.append("play.yml: turns on shell tracing (it would log passwords)")
    pj = jobs(text)
    for job, lines in pj.items():
        body = "\n".join(lines)
        if job != PLAY_JOB:
            if PLAY_SECRET.search(body):
                errs.append(f"play.yml: job {job} reads the Play upload key (only {PLAY_JOB} may)")
            if re.search(r"google-github-actions/auth\b|id-token\s*:|PLAY_ACCESS_TOKEN|:\s*write\b", body):
                errs.append(f"play.yml: job {job} has Google credentials or a write/id-token permission (only {PLAY_JOB} may)")
            continue
        if environment(lines) != PLAY_ENV:
            errs.append(f"play.yml: {job} is not in `environment: {PLAY_ENV}` (input's approval, tags v* only)")
        if not any(re.match(r"^    if:", l) and "refs/tags/v" in l for l in lines):
            errs.append(f"play.yml: {job} has no job-level `if:` limiting it to refs/tags/v* (the environment rule is not the only lock)")
        if not PLAY_SECRET.search(body):
            errs.append(f"play.yml: {job} does not read the Play upload key")
        perms = re.findall(r"^      (\S+):\s*(\S+)", body[body.find("permissions:"):].split("\n    env:")[0].split("\n    steps:")[0], re.M) \
            if "    permissions:" in body else None
        if perms is None or sorted(perms) != [("contents", "read"), ("id-token", "write")]:
            errs.append(f"play.yml: {job} permissions must be exactly contents: read and id-token: write")
        if re.search(r"(-storepass|-keypass)\b(?!:env\b)", body):
            errs.append(f"play.yml: {job} gives jarsigner a password that is not `:env` (a command line shows in the process list)")
        if re.search(r"(echo|printf|cat)\b[^\n]*\$\{?ANDROID_UPLOAD_KEY(STORE)?_?PASSWORD", body.replace("printf '%s' \"$ANDROID_UPLOAD_KEYSTORE_B64\"", "")):
            errs.append(f"play.yml: {job} prints a password")
        steps = re.split(r"\n(?=\s*- )", body)
        if not [b for b in steps if re.search(r"^\s*(-\s+)?if:\s*always\(\)", b, re.M) and "rm -f" in b]:
            errs.append(f"play.yml: {job} has no `if: always()` step deleting the keystore")
        prov = re.search(r"^      PLAY_PROVIDER:\s*(\S+)\s*$", body, re.M)
        sa = re.search(r"^      PLAY_SERVICE_ACCOUNT:\s*(\S+)\s*$", body, re.M)
        if not prov or not re.fullmatch(r"projects/\d+/locations/global/workloadIdentityPools/[a-z0-9-]+/providers/[a-z0-9-]+", prov.group(1)):
            errs.append(f"play.yml: {job} has no real PLAY_PROVIDER (projects/<number>/locations/global/workloadIdentityPools/<pool>/providers/<provider>)")
        if not sa or not re.fullmatch(r"[a-z][a-z0-9-]{4,28}[a-z0-9]@[a-z][a-z0-9-]{4,28}[a-z0-9]\.iam\.gserviceaccount\.com", sa.group(1)):
            errs.append(f"play.yml: {job} has no real PLAY_SERVICE_ACCOUNT (name@project.iam.gserviceaccount.com)")
        if "check_play_commit" not in body:
            errs.append(f"play.yml: {job} does not run check_play_commit before any upload (the commit must hold: no cancel, nothing sent for review)")
        if "android-play-verify.sh" not in body:
            errs.append(f"play.yml: {job} does not check the certificate against the pin (scripts/android-play-verify.sh)")
        if "umask 077" not in body:
            errs.append(f"play.yml: {job} decodes the keystore without umask 077")
        for b in steps:  # (the secrets sit in the step that signs and nowhere else in the job)
            if PLAY_SECRET.search(b) and "jarsigner" not in b:
                errs.append(f"play.yml: {job} offers the upload key to a step that does not sign")
        if not re.search(r"needs:\s*\[?[^\n]*\bguard\b", body):
            errs.append(f"play.yml: {job} does not need the job guard (tag in main, version, confirmation)")
    if PLAY_JOB not in pj:
        errs.append(f"play.yml: no job {PLAY_JOB}")
    # The store notes of a tag without a notes file are generated from THE TAG's CHANGELOG.md in a job with no secret (retro 120: the
    # 0.16.5 run died on a missing 16005.txt), never in the job that holds the key, and always with an isolated interpreter.
    gen = [j for j, lines in pj.items() if "fastlane_changelog.py" in "\n".join(lines)]
    if PLAY_JOB in gen:
        errs.append(f"play.yml: {PLAY_JOB} runs tools/android/fastlane_changelog.py (it holds the key: generate the notes in a job without secrets and pass them as an artifact)")
    if not [j for j in gen if j != PLAY_JOB]:
        errs.append("play.yml: no job without secrets generates the release notes with tools/android/fastlane_changelog.py (a tag without its changelogs/<code>.txt would stop at the guard)")
    if re.search(r"python3?\s+(?!-\S*I)[^\n]*fastlane_changelog\.py", text):
        errs.append("play.yml: fastlane_changelog.py must run as `python3 -I` (isolated, no cwd imports)")
    return errs


PLAY_UPLOAD = "scripts/android-play-upload.py"


def check_play_commit(text, name=PLAY_UPLOAD):
    """edits.commit with no changesInReviewBehavior defaults to CANCEL_IN_REVIEW_AND_SUBMIT: it cancels the submission that is in review
    (Play production 15008, 12-06). The default commit (`?{q}`, one call) must carry ERROR_IF_IN_REVIEW and changesNotSentForReview=true
    (nothing goes to review except by the owner's Console click, no conditional) and no code may ask for the cancelling value.
    Play answers that pair with HTTP 400 for our app (draft, and public since), so ONE more commit is allowed (`?{q_unheld}`: ERROR_IF_IN_REVIEW alone), only as
    `e.commit_unheld()` in mode internal right after require_send_all(a) and guard_other_tracks(e, got, a.live_code); every URL still
    names ERROR_IF_IN_REVIEW. The guard gets the live version code from the option only (typed by a person, empty by default), never a constant.
    That commit sends every waiting change of the app for review and the API can't list them (run 50993152543, 12-22: 11 listing and content
    changes went), so it needs the words a person typed: require_send_all compares them, and the option's default is empty."""
    code = [l for l in text.splitlines() if not l.lstrip().startswith("#")]
    commits = [l for l in code if ":commit" in l and "call(" in l]
    held = [l for l in commits if "?{q}" in l]
    unheld = [l for l in commits if "?{q_unheld}" in l]
    errs = []
    if len(held) != 1 or len(commits) != len(held) + len(unheld) or len(unheld) > 1:
        errs.append(f"{name}: edits:commit calls must be one `?{{q}}` (the hold) and at most one `?{{q_unheld}}` (the guarded fallback), nothing else")
    if not any(re.search(r"=\s*[\"']changesInReviewBehavior=ERROR_IF_IN_REVIEW&changesNotSentForReview=true[\"']\s*$", l) for l in code):
        errs.append(f"{name}: the commit's query must be exactly changesInReviewBehavior=ERROR_IF_IN_REVIEW&changesNotSentForReview=true "
                    "(the default cancels the submission in review; nothing is sent except by the owner's Console click; no conditional part)")
    if unheld:
        if not any(re.match(r"\s*q_unheld = [\"']changesInReviewBehavior=ERROR_IF_IN_REVIEW[\"']\s*$", l) for l in code):
            errs.append(f"{name}: q_unheld must be exactly changesInReviewBehavior=ERROR_IF_IN_REVIEW")
        calls = [i for i, l in enumerate(code) if re.search(r"\.commit_unheld\(\)", l) and not l.lstrip().startswith("def ")]
        ok = len(calls) == 1 and any(re.match(r"\s*guard_other_tracks\(e, got, a\.live_code\)\s*$", l) for l in code[max(0, calls[0] - 4):calls[0]])
        ok = ok and any(re.search(r"^\s*if a\.mode == [\"']internal[\"']:\s*$", l) for l in code[max(0, calls[0] - 6):calls[0]])
        typed = len(calls) == 1 and any(re.match(r"\s*require_send_all\(a\)\s*$", l) for l in code[max(0, calls[0] - 4):calls[0]])
        typed = typed and any(re.match(r"def require_send_all\(a\):", l) for l in code)
        typed = typed and any(re.match(r"\s*if a\.send_all != SEND_ALL:\s*$", l) for l in code)
        typed = typed and any(re.search(r"add_argument\(\"--send-all\", default=\"\"", l) for l in code)
        live = any(re.search(r"add_argument\(\"--live-code\", default=\"\"", l) for l in code)
        live = live and not any(re.search(r"\blive_code\s*=(?!=)", l) for l in code)
        if not live:
            errs.append(f"{name}: --live-code must be empty by default and nothing in the code may set it (a person types what is live on Production)")
        if not typed:
            errs.append(f"{name}: the commit without the hold needs require_send_all(a) right before it (the typed words, empty by default): "
                        "it sends every waiting change of the app for review, and the API can't list them")
        if not ok:
            errs.append(f"{name}: the commit without the hold may only run as e.commit_unheld() in `if a.mode == \"internal\":` right after "
                        "guard_other_tracks(e, got, a.live_code) (production never falls back; every other track must be empty first, except "
                        "the live release a person named)")
        if not any(re.match(r"def guard_other_tracks\(e, code, live_code\):", l) for l in code):
            errs.append(f"{name}: guard_other_tracks(e, code, live_code) is not defined")
    if any("CANCEL_IN_REVIEW_AND_SUBMIT" in l and "default" not in l for l in code):
        errs.append(f"{name}: never CANCEL_IN_REVIEW_AND_SUBMIT")
    return errs


PLAY_WIF_DOC = "docs/design/android-play-ci.md"
PLAY_WIF_TERMS = ("assertion.environment", "assertion.repository_id", "assertion.repository_owner_id")


def check_play_docs(text, name=PLAY_WIF_DOC):
    """The Google workload identity provider's attribute condition (retro 85: the old `repo:owner/name:environment:x` sub never matched
    because the repository's tokens carry the immutable subject, so the Play check_only run died with unauthorized_client). The setup
    notes must give the condition on the environment and the repository and owner ids, and must not give the old sub string."""
    errs = [f"{name}: the provider's attribute condition must name {t}" for t in PLAY_WIF_TERMS if t not in text]
    if re.search(r"repo:[\w.-]+/[\w.-]+:environment:", text):
        errs.append(f"{name}: gives the old `repo:owner/name:environment:x` subject (the repository uses the immutable subject repo:owner@id/name@id)")
    return errs


GITHUB_OWNED = ("actions", "github")
USES = re.compile(r"^\s*(?:-\s+)?uses:\s*(\S+)")


def parse_allowed(text):
    """allowed-actions.txt -> (patterns, pending-owner patterns)."""
    allowed, pending = [], []
    for line in text.splitlines():
        line = line.split("#", 1)[0].strip()
        if line.startswith("pending-owner:"):
            pending.append(line.split(":", 1)[1].strip())
        elif line:
            allowed.append(line)
    return allowed, pending


def check_allowlist(files, allowed_text):
    """files: {path: text} of workflows (name) and composite actions (.github/actions/...). Returns (errors, warnings)."""
    allowed, pending = parse_allowed(allowed_text)
    errs, warns = [], []
    for name, text in files.items():
        for n, line in enumerate(text.splitlines(), 1):
            m = USES.match(line)
            if not m:
                continue
            ref = m.group(1).strip("'\"")
            if ref.startswith("./"):
                continue
            where = f"{name}:{n}: `uses: {ref}`"
            name_ref, _, version = ref.partition("@")
            repo = "/".join(name_ref.split("/")[:2])  # actions/cache/save -> actions/cache (a pattern names owner/repo)
            owner = repo.split("/")[0]
            sha = re.fullmatch(r"[0-9a-f]{40}", version) is not None
            if not sha:  # check() says the same for workflows (main drops the duplicate); composite actions have no other check
                errs.append(f"{where} is not pinned to a full commit SHA")
            if ref.startswith("docker://") or owner not in GITHUB_OWNED:
                key = f"{repo}@{version}"
                if any(fnmatch.fnmatchcase(key, pat) for pat in allowed):
                    continue
                if sha and any(fnmatch.fnmatchcase(key, pat) for pat in pending):
                    warns.append(f"WARNING {where} is not allowed by the repo yet (pending-owner in .github/allowed-actions.txt): "
                                 "the run fails at startup until the owner adds it in Settings > Actions, then move the line "
                                 "into the allowed list")
                    continue
                errs.append(f"{where}: the repo allow-list refuses it; the owner adds it in Settings > Actions, "
                            "then add the line to .github/allowed-actions.txt")
    return errs, warns


def without_job(text, job):
    """The workflow text with the lines of job `job` left out."""
    out, cur, inside = [], None, False
    for line in text.splitlines():
        if re.match(r"^jobs:\s*$", line):
            inside = True
        elif inside and re.match(r"^\S", line):
            inside = False
        m = re.match(r"^  ([\w-]+):\s*$", line) if inside else None
        if m:
            cur = m.group(1)
        if not (inside and cur == job):
            out.append(line)
    return "\n".join(out)


def steps_of(lines):
    """The steps of a job's lines: [(text, if-condition or None)]; the `steps:` block, one entry per `- ` at six spaces."""
    body = "\n".join(lines)
    m = re.search(r"^    steps:\s*\n(.*)\Z", body, re.M | re.S)
    out = []
    for s in re.split(r"\n(?=      - )", m.group(1) if m else ""):
        s = "\n".join(l for l in s.splitlines() if not l.lstrip().startswith("#"))  # (a comment before the next step is not this step's)
        if not s.strip():
            continue
        c = re.search(r"^      (?:- |  )if:\s*(.*?)\s*$", s, re.M)
        out.append((s, c.group(1) if c else None))
    return out


def runs_without_secret(cond):
    """Whether a step with this `if:` still runs when the gate step found no certificate secret (steps.gate.outputs.on is
    'false'). Only the two forms the job uses are understood; anything else counts as running (the conservative answer)."""
    if cond is None:
        return True
    parts = [x.strip() for x in cond.split("&&")]
    if "||" in cond:
        return True
    return MAC_GATE not in parts and not any(x == "false" for x in parts)


def check_mac_smoke(files):
    """The macOS .dmg smoke test runs in packages.yml (job macos-smoke, in the run that builds the .dmg); release.yml only checks
    its result on ubuntu (job smoke-mac), so the promote has no macOS runner on its critical path. Applies where release.yml has
    the smoke job."""
    rel = files.get("release.yml")
    if rel is None or "smoke" not in jobs(rel):
        return []
    errs = []
    rj = jobs(rel)
    if re.search(r"macos", "\n".join(l for l in rj["smoke"] if not l.lstrip().startswith("#")), re.I):  # (the comments before the next job belong to this one)
        errs.append("release.yml: job smoke has a macOS entry or step (the .dmg smoke runs in packages.yml's job macos-smoke; release.yml's smoke-mac checks its result)")
    lines = rj.get("smoke-mac")
    if lines is None:
        errs.append("release.yml: no job smoke-mac (the check that packages.yml's macOS .dmg smoke passed in the Packages run)")
    else:
        body = "\n".join(lines)
        if not any(re.match(r"^    runs-on:\s*ubuntu-[\w.-]+\s*$", l) for l in lines):
            errs.append("release.yml: job smoke-mac must run on `runs-on: ubuntu-N` (a macOS runner is what it saves)")
        if "/actions/runs/" not in body or "macOS .dmg smoke" not in body or "!= success" not in body:
            errs.append("release.yml: job smoke-mac must fail unless the Packages run's `macOS .dmg smoke` job concluded success (gh api .../actions/runs/RUN/jobs)")
    pub = "\n".join(rj.get("publish", []))
    if not re.search(r"^    needs:.*\bsmoke-mac\b", pub, re.M) or "needs.smoke-mac.result == 'success'" not in pub:
        errs.append("release.yml: job publish must need smoke-mac and run only when it succeeded")
    pk = files.get("packages.yml")
    if pk is not None:
        ms = jobs(pk).get("macos-smoke")
        if ms is None:
            errs.append("packages.yml: no job macos-smoke (the release's macOS .dmg smoke test; release.yml's smoke-mac checks it)")
        else:
            body = "\n".join(ms)
            if not re.search(r"^    name:\s*macOS \.dmg smoke\s*$", body, re.M) or not re.search(r"^    needs:\s*macos\s*$", body, re.M):
                errs.append("packages.yml: job macos-smoke must be named `macOS .dmg smoke` (smoke-mac looks for it) and need macos")
            if "needs.macos.result == 'success'" not in body or "release_smoke.py" not in body or "release_smoke.sfui" not in body \
                    or "hdiutil attach" not in body or "codesign --verify" not in body:
                errs.append("packages.yml: job macos-smoke must run only after macos succeeded and smoke the built .dmg (hdiutil attach, codesign --verify, release_smoke.py, release_smoke.sfui)")
    return errs


def check_mac_gate(rj):
    """release.yml job mac-gate: the secrets' presence asked on ubuntu (mac-sign then needs a macOS runner only when they exist)."""
    errs = []
    if MAC_GATE_JOB not in rj:
        return [f"release.yml: job {MAC_GATE_JOB} is missing (it tells {MAC_JOB} whether the Developer ID secrets exist, on ubuntu)"]
    lines = rj[MAC_GATE_JOB]
    body = "\n".join(lines)
    if environment(lines) != "release":
        errs.append(f"release.yml: job {MAC_GATE_JOB} isn't in `environment: release` (that is where the secrets are)")
    if not any(re.match(r"^    runs-on:\s*ubuntu-[\w.-]+\s*$", l) for l in lines):
        errs.append(f"release.yml: job {MAC_GATE_JOB} must run on a GitHub-hosted `runs-on: ubuntu-N` (a macOS runner is what it saves)")
    if not any(re.match(r"^    permissions:\s*\{\}\s*$", l) for l in lines):
        errs.append(f"release.yml: job {MAC_GATE_JOB} must have `permissions: {{}}` (it reads nothing and writes nothing)")
    if re.search(r"^    env:", body, re.M):
        errs.append(f"release.yml: job {MAC_GATE_JOB} has a job-level env (secrets only as step env)")
    cond = " ".join(l for l in lines if re.match(r"^    if:", l))
    if "inputs.dry_run != true" not in cond or "!contains(needs.locate.outputs.tag, '-')" not in cond:
        errs.append(f"release.yml: job {MAC_GATE_JOB} must not run for dry runs and betas (mac-sign does not either)")
    if "startsWith(github.ref, 'refs/tags/')" not in cond:
        errs.append(f"release.yml: job {MAC_GATE_JOB} must run only for a tag ref (`startsWith(github.ref, 'refs/tags/')`): environment `release` rejects every other ref")
    steps = steps_of(lines)
    if len(steps) != 1 or "uses:" in steps[0][0] or not re.search(r"^      - id:\s*gate\s*$", steps[0][0], re.M):
        errs.append(f"release.yml: job {MAC_GATE_JOB} must be the one `id: gate` run step (no checkout, no action)")
    elif [l.strip() for l in steps[0][0].splitlines() if "secrets." in l] != ["HAVE: ${{ secrets.MAC_DEVID_P12_B64 != '' }}"] \
            or "if:" in steps[0][0] or not re.search(r"^        run: echo \"on=\$HAVE\" >> \"\$GITHUB_OUTPUT\"\s*$", steps[0][0], re.M):
        errs.append(f"release.yml: job {MAC_GATE_JOB}: the step may only read `HAVE: ${{{{ secrets.MAC_DEVID_P12_B64 != '' }}}}` (the presence) and write `on=$HAVE` to the output")
    if not re.search(r"^      on:\s*\$\{\{\s*steps\.gate\.outputs\.on\s*\}\}\s*$", body, re.M):
        errs.append(f"release.yml: job {MAC_GATE_JOB} must output `on: ${{{{ steps.gate.outputs.on }}}}`")
    return errs


def check_mac_sign(files):
    """Developer ID signing in release.yml (job mac-sign): see the module docstring."""
    errs = []
    for name, text in files.items():
        if name != "release.yml" and MAC_SECRET.search(text):
            errs.append(f"{name}: reads the Developer ID secrets (only release.yml's {MAC_JOB} job may)")
    rel = files.get("release.yml")
    if rel is None:
        return errs
    rj = jobs(rel)
    for job, lines in rj.items():
        if job not in (MAC_JOB, MAC_GATE_JOB) and any(MAC_SECRET.search(l) for l in lines):
            errs.append(f"release.yml: job {job} reads the Developer ID secrets (only {MAC_JOB} and {MAC_GATE_JOB} may)")
    if MAC_JOB not in rj:
        return errs
    errs += check_mac_gate(rj)
    lines = rj[MAC_JOB]
    body = "\n".join(lines)
    if environment(lines) != "release":
        errs.append(f"release.yml: job {MAC_JOB} isn't in `environment: release` (tags v* only)")
    if not any(re.match(r"^    runs-on:\s*macos-[\w.-]+\s*$", l) for l in lines):
        errs.append(f"release.yml: job {MAC_JOB} must run on a GitHub-hosted `runs-on: macos-N` (never SF_RUNNER_MAC / self-hosted: the certificate)")
    if re.search(r"^    env:", body, re.M):
        errs.append(f"release.yml: job {MAC_JOB} has a job-level env (every step would see it; secrets only as step env)")
    cond = " ".join(l for l in lines if re.match(r"^    if:", l))
    if "inputs.dry_run != true" not in cond or "!contains(needs.locate.outputs.tag, '-')" not in cond or "needs.verify.result == 'success'" not in cond:
        errs.append(f"release.yml: job {MAC_JOB} must run only after a successful verify, not for dry runs and not for betas")
    if "startsWith(github.ref, 'refs/tags/')" not in cond:
        errs.append(f"release.yml: job {MAC_JOB} must run only for a tag ref (`startsWith(github.ref, 'refs/tags/')`): environment `release` rejects every other ref")
    if not re.search(r"^    needs:.*\bverify\b", body, re.M):
        errs.append(f"release.yml: job {MAC_JOB} must need verify")
    if not re.search(r"^    needs:.*\b" + MAC_GATE_JOB + r"\b", body, re.M) or "needs.mac-gate.outputs.on == 'true'" not in cond:
        errs.append(f"release.yml: job {MAC_JOB} must need {MAC_GATE_JOB} and run only when `needs.mac-gate.outputs.on == 'true'` (no macOS runner while signing is dormant)")
    if re.search(r":\s*write\b", body):
        errs.append(f"release.yml: job {MAC_JOB} may not write anything (it holds the certificate; the attestation is mac-notarize's)")
    used = set(re.findall(r"secrets\.(\w+)", body))
    if used - MAC_SECRETS - {"GITHUB_TOKEN"}:
        errs.append(f"release.yml: job {MAC_JOB} reads {sorted(used - MAC_SECRETS)} (allowed: {sorted(MAC_SECRETS)})")
    steps = steps_of(lines)
    gate = [s for s, _ in steps if re.search(r"^      - id:\s*gate\s*$", s, re.M)]
    if len(gate) != 1 or steps[0][0] != gate[0]:
        errs.append(f"release.yml: job {MAC_JOB}: the first step must be the only `id: gate` step")
    elif [l.strip() for l in gate[0].splitlines() if "secrets." in l] != ["HAVE: ${{ secrets.MAC_DEVID_P12_B64 != '' }}"] or "if:" in gate[0]:
        errs.append(f"release.yml: job {MAC_JOB}: the gate step may only read `HAVE: ${{{{ secrets.MAC_DEVID_P12_B64 != '' }}}}` (the presence of the secret) and has no if")
    for s, c in steps:
        if s in gate:
            continue
        if runs_without_secret(c):
            errs.append(f"release.yml: job {MAC_JOB}: step {s.strip().splitlines()[0][:70]!r} still runs without the Developer ID secret (if: {MAC_GATE})")
        for l in s.splitlines():
            m = re.search(r"secrets\.(\w+)", l)
            if not m or m.group(1) == "GITHUB_TOKEN":
                continue
            if not re.fullmatch(r"          \w+:\s*\$\{\{\s*secrets\.\w+\s*\}\}", l) or not re.search(r"^        env:\s*$", s, re.M):
                errs.append(f"release.yml: job {MAC_JOB}: {l.strip()!r}: a secret goes only to a variable of the step's own env: block")
        if any(re.search(r"(echo|printf|cat)\b.*\$\{?(P12_B64|P12_PASSWORD|ASC_KEY_P8|ASC_KEY_ID|ASC_ISSUER_ID)\b", l) and ">" not in l
               for l in s.splitlines()):  # (a redirect into a 077 file is how the key reaches notarytool)
            errs.append(f"release.yml: job {MAC_JOB} prints a secret")
        if re.search(r"--(key-id|issuer|password|p12|ks-pass)\s+\S*\$\{?(ASC_KEY_ID|ASC_ISSUER_ID|P12_PASSWORD)", s) and "auth=(" not in s:
            errs.append(f"release.yml: job {MAC_JOB}: a secret on a command line")
    cleanup = [s for s, c in steps if c and re.fullmatch(r"always\(\)\s*&&\s*" + re.escape(MAC_GATE), c) and "delete-keychain" in s]
    if not cleanup:
        errs.append(f"release.yml: job {MAC_JOB} has no `if: always() && {MAC_GATE}` step deleting the temporary keychain")
    up = re.findall(r"^\s+name:\s*([\w.${} -]+?)\s*(?:#.*)?$", "\n".join(s for s, _ in steps if "upload-artifact" in s), re.M)
    if not up or any(re.match(r"(linux|flatpak|vfx|macos|windows)", n) for n in up):
        errs.append(f"release.yml: job {MAC_JOB} uploads an artifact that publish's package pattern would take as a package (name it signed-...)")
    if "attest-build-provenance" in body:
        errs.append(f"release.yml: job {MAC_JOB} attests (the notarized .dmg is attested by {MAC_NOTARIZE_JOB}, publish checks that)")
    errs += check_mac_notarize(rj)
    errs += check_mac_test(rj)
    # publish takes the signed .dmg: needs mac-sign and mac-notarize, runs whether or not they succeeded (fail open: the ad-hoc
    # .dmg ships and mac-result says so), swaps before copies and checksums
    pub = rj.get("publish", [])
    pbody = "\n".join(pub)
    for j in (MAC_GATE_JOB, MAC_JOB, MAC_NOTARIZE_JOB, MAC_RESULT_JOB):
        if not re.search(r"^    needs:.*\b" + j + r"\b", pbody, re.M):
            errs.append(f"release.yml: job publish must need {j} (it waits for the signing result, whichever it is)")
    pcond = " ".join(l for l in pub if re.match(r"^    if:", l))
    if "!cancelled()" not in pcond:
        errs.append("release.yml: job publish must run with `!cancelled()` (a failed or skipped mac job must not stop the release)")
    if re.search(r"needs\.(mac-gate|mac-sign|mac-notarize|mac-result)\.result", pcond):
        errs.append("release.yml: job publish's `if:` must not depend on the mac jobs' results (fail open: signing fails, the ad-hoc .dmg ships)")
    psteps = steps_of(pub)
    idx = {k: i for i, (s, _) in enumerate(psteps) for k, pat in (("swap", "--replace-dmg"), ("copies", "Version-less copies"), ("sums", "sha256sum *")) if pat in s}
    if "swap" not in idx or not idx["swap"] < min(idx.get("copies", 99), idx.get("sums", 99)) or "copies" not in idx or "sums" not in idx:
        errs.append("release.yml: job publish must swap the signed .dmg in (verify_staged.py --replace-dmg) before the version-less copies and the checksums")
    for s, c in psteps:
        if ("signed-macos-dmg" in s or "--replace-dmg" in s) and c != "needs.mac-notarize.outputs.signed == 'true'":
            errs.append("release.yml: job publish: a step of the signed .dmg swap must have `if: needs.mac-notarize.outputs.signed == 'true'` (without a notarized .dmg nothing changes)")
        if "--replace-dmg" in s and not re.search(r"^        continue-on-error:\s*true\b", s, re.M):
            errs.append("release.yml: job publish: the --replace-dmg step needs `continue-on-error: true` (a refused swap leaves dist untouched: the ad-hoc .dmg ships)")
    if "--replace-dmg" in pbody and "attestations: read" not in pbody:
        errs.append("release.yml: job publish needs `attestations: read` to check the signed .dmg's attestation")
    return errs


def check_mac_test(rj):
    """The mac_sign_test dispatch signs with our certificate: a dry run only, of a Packages run of this repository's maintainers
    (checked in locate), whose signed .dmg is kept a day; no mac job takes a test run that is not a dry run."""
    errs = []
    loc = "\n".join(rj.get("locate", []))
    if not re.search(r'MAC_SIGN_TEST:\s*\$\{\{\s*inputs\.mac_sign_test\s*\}\}', loc):
        errs.append("release.yml: job locate must read `MAC_SIGN_TEST: ${{ inputs.mac_sign_test }}` (it refuses a test that signs what it must not)")
    if not re.search(r'"\$MAC_SIGN_TEST" = true \]; then\s*\n\s*\[ "\$DRY_RUN" = true \] \|\| \{[^\n]*exit 1', loc):
        errs.append("release.yml: job locate must refuse mac_sign_test unless dry_run is true (`[ \"$DRY_RUN\" = true ] || { ...; exit 1; }`)")
    for tok, why in (("compare/$br...$sha", "the commit to sign is on main or staging (the compare API)"), ("packages.yml", "a Packages run"), ("head_repository.full_name", "of this repository (never a fork's head)"),
                     (".event == \"push\"", "a push"), ("workflow_dispatch", "or a dispatch (never a pull request)"),
                     ("head_branch == \"main\"", "on main"), ("head_branch == \"staging\"", "or staging"), ('startswith("ci/")', "or ci/**")):
        if tok not in loc:
            errs.append(f"release.yml: job locate must check that a mac_sign_test promote_run is {why} ({tok})")
    for j in (MAC_GATE_JOB, MAC_JOB, MAC_NOTARIZE_JOB):
        cond = " ".join(l for l in rj.get(j, []) if re.match(r"^    if:", l))
        rest = cond.replace("(inputs.dry_run != true || inputs.mac_sign_test == true)", "").replace(
            "(inputs.mac_sign_test == true && inputs.dry_run == true)", "")
        if "mac_sign_test" in rest:
            errs.append(f"release.yml: job {j}: `inputs.mac_sign_test` only as `(inputs.dry_run != true || inputs.mac_sign_test == true)` or `(inputs.mac_sign_test == true && inputs.dry_run == true)`: a test is a dry run")
    sign = "\n".join(rj.get(MAC_JOB, []))
    if "needs.verify.result == 'success' || inputs.mac_sign_test" in sign:
        errs.append(f"release.yml: job {MAC_JOB} skips verify only for `(inputs.mac_sign_test == true && inputs.dry_run == true)`")
    for j in (MAC_JOB, MAC_NOTARIZE_JOB):
        for s, c in steps_of(rj.get(j, [])):
            if "mac_sign_test" in (c or "") and "inputs.dry_run == true" not in c:
                errs.append(f"release.yml: job {j}: a step conditioned on mac_sign_test must also require `inputs.dry_run == true`")
            if "upload-artifact" in s and not re.search(r"retention-days:\s*\$\{\{\s*inputs\.mac_sign_test == true && 1 \|\| \d+\s*\}\}", s):
                errs.append(f"release.yml: job {j}: a signed .dmg upload needs `retention-days: ${{{{ inputs.mac_sign_test == true && 1 || N }}}}` (a test run keeps nothing signed for more than a day)")
    return errs


def check_mac_notarize(rj):
    """release.yml job mac-notarize (environment testflight: the App Store Connect key) and mac-result: see the module docstring."""
    errs = []
    if MAC_NOTARIZE_JOB not in rj:
        return [f"release.yml: job {MAC_NOTARIZE_JOB} is missing (notarizes what {MAC_JOB} signed, in the environment that holds the App Store Connect key)"]
    lines = rj[MAC_NOTARIZE_JOB]
    body = "\n".join(lines)
    j = f"release.yml: job {MAC_NOTARIZE_JOB}"
    if environment(lines) != "testflight":
        errs.append(f"{j} isn't in `environment: testflight` (that is where the App Store Connect key is)")
    if not any(re.match(r"^    runs-on:\s*macos-[\w.-]+\s*$", l) for l in lines):
        errs.append(f"{j} must run on a GitHub-hosted `runs-on: macos-N` (never SF_RUNNER_MAC / self-hosted: the key)")
    if re.search(r"^    env:", body, re.M):
        errs.append(f"{j} has a job-level env (secrets only as step env)")
    cond = " ".join(l for l in lines if re.match(r"^    if:", l))
    if "inputs.dry_run != true" not in cond or "!contains(needs.locate.outputs.tag, '-')" not in cond:
        errs.append(f"{j} must not run for dry runs (a mac_sign_test excepted) and betas")
    if "startsWith(github.ref, 'refs/tags/')" not in cond:
        errs.append(f"{j} must run only for a tag ref (`startsWith(github.ref, 'refs/tags/')`)")
    if not re.search(r"^    needs:.*\b" + MAC_JOB + r"\b", body, re.M) or "needs.mac-sign.outputs.presigned == 'true'" not in cond:
        errs.append(f"{j} must need {MAC_JOB} and run only when `needs.mac-sign.outputs.presigned == 'true'`")
    if re.search(r":\s*write\b", re.sub(r"^      (id-token|attestations):\s*write.*$", "", body, flags=re.M)):
        errs.append(f"{j} may write only id-token and attestations (the attestation)")
    used = set(re.findall(r"secrets\.(\w+)", body))
    if used - NOTARIZE_SECRETS - {"GITHUB_TOKEN"}:
        errs.append(f"{j} reads {sorted(used - NOTARIZE_SECRETS)} (allowed: {sorted(NOTARIZE_SECRETS)})")
    steps = steps_of(lines)
    for s, _ in steps:
        for l in s.splitlines():
            m = re.search(r"secrets\.(\w+)", l)
            if not m or m.group(1) == "GITHUB_TOKEN":
                continue
            if not re.fullmatch(r"          \w+:\s*\$\{\{\s*secrets\.\w+\s*\}\}", l) or not re.search(r"^        env:\s*$", s, re.M):
                errs.append(f"{j}: {l.strip()!r}: a secret goes only to a variable of the step's own env: block")
        if any(re.search(r"(echo|printf|cat)\b.*\$\{?(ASC_KEY_P8|ASC_KEY_ID|ASC_ISSUER_ID)\b", l) and ">" not in l for l in s.splitlines()):
            errs.append(f"{j} prints a secret")
        if re.search(r"--(key-id|issuer)\s+\S*\$\{?(ASC_KEY_ID|ASC_ISSUER_ID)", s) and "auth=(" not in s:
            errs.append(f"{j}: a secret on a command line")
        if re.search(r"\bset\s+-\w*x|security\s+import|--sign\b", s):
            errs.append(f"{j}: traces (set -x) or handles the certificate (the certificate stays in {MAC_JOB})")
    if not [s for s, c in steps if c == "always()" and "AuthKey.p8" in s and "rm -f" in s]:
        errs.append(f"{j} has no `if: always()` step removing the key file")
    up = re.findall(r"^\s+name:\s*([\w.${} -]+?)\s*(?:#.*)?$", "\n".join(s for s, _ in steps if "upload-artifact" in s), re.M)
    if not up or any(re.match(r"(linux|flatpak|vfx|macos|windows)", n) for n in up):
        errs.append(f"{j} uploads an artifact that publish's package pattern would take as a package (name it signed-...)")
    if "attest-build-provenance" not in body:
        errs.append(f"{j} doesn't attest the notarized .dmg (publish checks it)")
    if not re.search(r"^      signed:\s*\$\{\{\s*steps\.done\.outputs\.signed\s*\}\}\s*$", body, re.M):
        errs.append(f"{j} must output `signed` from its last step (`done`): publish swaps only then")
    res = rj.get(MAC_RESULT_JOB)
    if res is None:
        errs.append(f"release.yml: job {MAC_RESULT_JOB} is missing (the \"macOS signing\" annotation release.sh reads and wakes input on)")
    else:
        rb = "\n".join(res)
        if not any(re.match(r"^    runs-on:\s*ubuntu-[\w.-]+\s*$", l) for l in res) or "secrets." in rb or re.search(r"^    environment:", rb, re.M):
            errs.append(f"release.yml: job {MAC_RESULT_JOB} must be an ubuntu job without environment or secrets")
        if "title=macOS signing::" not in rb:
            errs.append(f"release.yml: job {MAC_RESULT_JOB} must leave the `title=macOS signing` annotation (release.sh reads it)")
    return errs


def check_attest_retry(files):
    """Every job of packages.yml / release.yml that attests does it twice (Sigstore's transparency log answers HTTP 500
    now and then: three Packages runs failed on it in 12 h): the first `id: attest` with continue-on-error: true, then a
    second try of the same pinned action with the same subjects, gated on steps.attest.outcome == 'failure' and NOT
    continue-on-error, so a second failure still fails the job (release provenance must exist; verify_staged.py)."""
    errs = []
    for name in ("packages.yml", "release.yml"):
        for job, lines in jobs(files.get(name, "")).items():
            att = [(s, c) for s, c in steps_of(lines) if ATTEST.search(s)]
            if not att:
                continue
            where = f"{name}: job {job}"
            coe = lambda s: re.findall(r"^        continue-on-error:\s*(\S+)", s, re.M)
            if len(att) != 2:
                errs.append(f"{where}: attests {len(att)} time(s), want a first try and one retry (check_attest_retry)")
                continue
            (a, ca), (b, cb) = att
            if not re.search(r"^      - (?:if:.*\n        )?id:\s*attest\s*$", a, re.M) or coe(a) != ["true"]:
                errs.append(f"{where}: the first attest step needs `id: attest` and `continue-on-error: true`")
            if not cb or not any(x.strip() == "steps.attest.outcome == 'failure'" for x in cb.split("&&")) or "||" in cb:
                errs.append(f"{where}: the second attest step runs only when `steps.attest.outcome == 'failure'` (joined with &&)")
            if coe(b):
                errs.append(f"{where}: the second attest step must not continue-on-error (a second failure fails the job)")
            sub = lambda s: re.search(r"^        with:\n((?: {10,}.*\n?)+)", s, re.M)
            if not sub(a) or not sub(b) or sub(a).group(1).strip() != sub(b).group(1).strip():
                errs.append(f"{where}: the retry attests other files than the first try (same `with:` needed)")
            if ca and ca not in [x.strip() for x in (cb or "").split("&&")]:
                errs.append(f"{where}: the retry lost the first try's `if: {ca}`")
    return errs


def check_bsd_wc(files):
    """macOS's wc pads its number with spaces, so in a job that isn't on ubuntu `[ "$(... | wc -l)" = 1 ]` and `wc -l | grep -qx 1`
    are never true (0.16.19: the signing job went red on one .dmg): `wc -l | tr -d ' '`, or compare with -eq."""
    errs = []
    for name, text in files.items():
        for job, lines in jobs(text).items():
            if any(re.match(r"^    runs-on:\s*ubuntu-[\w.-]+\s*(#.*)?$", l) for l in lines):
                continue
            for l in lines:
                if re.search(r"""\bwc\s+-\w+[^|)]*(\)["']?\s*(=|==|!=)\s|\|\s*grep\s+-\w*x)""", l.split(" # ")[0]):
                    errs.append(f"{name}: job {job}: `{l.strip()[:80]}` compares wc's output as text (macOS pads it with spaces): add | tr -d ' '")
    return errs


PYPI_ACTION = re.compile(r"^\s+(?:- )?uses:\s*pypa/gh-action-pypi-publish@", re.M)


def check_second_publish(files):
    """gh-action-pypi-publish leaves *.publish.attestation beside the wheels and stops when it finds them (0.16.23: TestPyPI green, PyPI
    red). So between two publish steps of a job on the same packages-dir, a step runs `rm -f DIR/*.publish.attestation`, under no
    condition or the second publish step's own, and never with continue-on-error."""
    errs = []
    for name, text in files.items():
        for job, lines in jobs(text).items():
            clean, seen = {}, set()
            for s, cond in steps_of(lines):
                if PYPI_ACTION.search(s):
                    m = re.search(r"^ {10}packages-dir:\s*(\S+)", s, re.M)
                    d = (m.group(1).strip("'\"") if m else "dist").rstrip("/")
                    if d in seen and not (d in clean and clean[d] in (None, cond)):
                        errs.append(f"{name}: job {job}: a second PyPI publish step on {d}/ without `rm -f {d}/*.publish.attestation` "
                                    "before it (check_second_publish)")
                    seen.add(d)
                    clean.pop(d, None)
                elif not re.search(r"^ {8}continue-on-error:\s*(?!false\b)", s, re.M):
                    for d in re.findall(r"^(?: {8}run: *| {10,})rm -f (\S+)/\*\.publish\.attestation *$", s, re.M):
                        clean[d] = cond
    return errs


def check_timing_strict(files):
    """SF_TIMING_STRICT (tests/TestHarness.h timingOk) switches the strict speed checks off: only as '0', only in the env of a test step of
    packages.yml or nightly.yml (hosted runners). Anywhere else, the PC's and the Mac's timing gate included, they judge."""
    errs = []
    for name, text in files.items():
        code = lambda t: sum("SF_TIMING_STRICT" in l.split("#")[0] for l in t.splitlines())
        ok = 0
        if name in ("packages.yml", "nightly.yml"):
            for lines in jobs(text).values():
                ok += sum(bool(re.match(r"      - name: (Test|Nightly tests)\b", s) and code(s) == 1 and
                               re.search(r"^        env: \{ SF_TIMING_STRICT: '0' \}", s, re.M)) for s, _ in steps_of(lines))
        if code(text) != ok:
            errs.append(f"{name}: SF_TIMING_STRICT only as `env: {{ SF_TIMING_STRICT: '0' }}` of a test step in packages.yml or nightly.yml")
    return errs


def check(files):
    """files: {name: text}. Returns the list of problems."""
    errs = []
    for name, text in files.items():
        if re.search(r"^\s*pull_request_target\s*:", text, re.M) or re.search(r"\bpull_request_target\b", text.split("jobs:")[0]):
            errs.append(f"{name}: pull_request_target (runs outside code with this repository's secrets)")
        on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", text, re.M)
        on = on.group(0) if on else text.split("\njobs:")[0]
        if re.search(r"^\s+pull_request\s*:", on, re.M):  # forks run these: outside code, so nothing to steal or write
            for n, line in enumerate(text.splitlines(), 1):
                if re.search(r"secrets\.(?!GITHUB_TOKEN\b)\w+", line):
                    errs.append(f"{name}:{n}: reads a secret in a workflow pull requests (forks too) run")
                if re.match(r"^\s*[\w-]+:\s*write\b", line) or re.match(r"^\s*permissions:\s*write-all\b", line):
                    errs.append(f"{name}:{n}: write permission in a workflow pull requests (forks too) run")
        if re.search(r"^\s+workflow_run\s*:", on, re.M) and "github.event.workflow_run.head_" in text \
                and "github.event.workflow_run.head_repository.full_name == github.repository" not in text:
            errs.append(f"{name}: uses a triggering run's branch/commit without checking it came from this repository (a fork's)")
        for n, line in enumerate(text.splitlines(), 1):
            m = re.match(r"^\s*(?:-\s+)?uses:\s*([^.\s]\S*(?:\s+#.*)?)\s*$", line)
            if m and not m.group(1).startswith("docker://") and not PINNED.match(m.group(1)):
                errs.append(f"{name}:{n}: `uses: {m.group(1)}` is not pinned to a full commit SHA")
        for job, lines in jobs(text).items():
            if any(TOKEN in l for l in lines) and not environment(lines):
                errs.append(f"{name}: job {job} reads INSIDERS_REPO_TOKEN outside a GitHub Environment")
            if any(SIGNING in l for l in lines) and environment(lines) not in SIGNING_ENVS:
                errs.append(f"{name}: job {job} reads UPDATE_SIGNING_KEY outside the environments release / member-release")
    for name, text in files.items():
        for n, line in enumerate(text.splitlines(), 1):
            m = re.match(r"^\s*(?:-\s+)?uses:\s*(signpath/\S.*?)\s*$", line)
            if m and not PINNED.match(m.group(1)):
                errs.append(f"{name}:{n}: `uses: {m.group(1)}` is not pinned to a full commit SHA (the signing action sees the token)")
        if name not in ("packages.yml", "release.yml") and SIGNPATH in text:
            errs.append(f"{name}: reads SIGNPATH_API_TOKEN (only packages.yml's Windows job and release.yml's call of it may)")
    errs += check_android(files)
    errs += check_mac_sign(files)
    errs += check_mac_smoke(files)
    errs += check_attest_retry(files)
    errs += check_bsd_wc(files)
    errs += check_second_publish(files)
    errs += check_timing_strict(files)
    errs += check_ios(files)
    errs += check_play(files)
    errs += check_tag_inputs(files)
    errs += check_dispatch_cancel(files)
    pk = files.get("packages.yml")
    if pk is not None:
        errs += check_signing(pk)
        errs += check_only_windows(pk)
        if re.search(r"^\s+paths(-ignore)?:", pk.split("\njobs:")[0], re.M):
            errs.append("packages.yml: a paths: filter (job reuse skips unchanged build inputs: tools/release/build_inputs.txt)")
        if not re.search(r"staged_run\.py\b.*--before-run", "\n".join(jobs(pk).get("reuse", []))):
            errs.append("packages.yml: no job reuse running tools/release/staged_run.py --before-run")
        for job, lines in jobs(pk).items():
            body = "\n".join(lines)
            if job not in SUMS_JOBS and "upload-artifact" in body and not ATTEST.search(body):
                errs.append(f"packages.yml: job {job} uploads packages without a pinned actions/attest-build-provenance step")
            elif job not in SUMS_JOBS and "upload-artifact" in body and paths(body, "path") != paths(body, "subject-path"):
                errs.append(f"packages.yml: job {job} attests {sorted(paths(body, 'subject-path'))} but uploads {sorted(paths(body, 'path'))}"
                            " (verify refuses an unattested file)")
    it = files.get("integrations.yml")
    if it is not None:
        on = it.split("\njobs:")[0]
        if re.findall(r"secrets\.(\w+)", it) and set(re.findall(r"secrets\.(\w+)", it)) != {"UPDATE_SIGNING_KEY"}:
            errs.append("integrations.yml: reads a secret other than UPDATE_SIGNING_KEY")
        ij = jobs(it)
        for job, lines in ij.items():
            body = "\n".join(lines)
            if SIGNING in body and re.search(r"contents:\s*write", body):
                errs.append(f"integrations.yml: job {job} holds UPDATE_SIGNING_KEY and a GitHub token that can write")
            if "gh release create" in body and "pkeyutl -verify" not in body:
                errs.append(f"integrations.yml: job {job} publishes without re-checking the signature (openssl pkeyutl -verify)")
        if not any(SIGNING in "\n".join(l) for l in ij.values()):
            errs.append("integrations.yml: no job signs SHA256SUMS.txt (UPDATE_SIGNING_KEY in environment release)")
        if not re.search(r"^on:\s*\n\s+push:\s*\n\s+tags:", on, re.M) or re.search(
                r"\b(branches|pull_request|workflow_dispatch|schedule|workflow_run|issue_comment)\b", on):
            errs.append("integrations.yml: must run on tag pushes only")
        for n, line in enumerate(it.splitlines(), 1):
            m = re.match(r"^\s*(?:-\s+)?uses:\s*(\S.*?)\s*$", line)
            if m and not m.group(1).startswith("./") and not PINNED.match(m.group(1)):
                errs.append(f"integrations.yml:{n}: `uses: {m.group(1)}` is not pinned to a full commit SHA")
            if re.search(r"(^|[\s;])set\s+-[a-wyz]*x", line):
                errs.append(f"integrations.yml:{n}: shell tracing (set -x)")
    t0 = files.get("t0.yml")
    if t0 is not None:
        on = t0.split("\njobs:")[0]
        if not re.search(r"^on:\s*\n\s+push:\s*\n\s+branches:\s*\[\s*main,\s*'t0/\*\*'(,\s*'!t0/full/\*\*')?\s*\]\s*(#.*)?$", on, re.M) or re.search(
                r"\b(tags|pull_request|workflow_dispatch|schedule|workflow_run|issue_comment)\b", on):
            errs.append("t0.yml: must run on pushes to main and t0/** only")
        if "secrets." in t0:
            errs.append("t0.yml: reads a secret")
        if re.search(r":\s*write\b", t0) or not re.search(r"^permissions:\s*\n\s+contents:\s*read\s*$", t0, re.M):
            errs.append("t0.yml: permissions must be contents: read only")
        for step in re.split(r"\n(?=      - )", t0):
            if re.search(r"actions/cache(/save)?@", step):
                cond = re.search(r"^\s+(?:- )?if:\s*(.*)$", step, re.M)
                cond = cond.group(1) if cond else ""
                # main, or a t0/release/** run (a release batch's T0 repeats all day; its cache is read only by that ref)
                if not (cond == "github.ref == 'refs/heads/main'" or
                        ("startsWith(github.ref, 'refs/heads/t0/release/')" in cond and "||" not in cond)):
                    errs.append("t0.yml: saves a cache in a step not limited to main or t0/release/** "
                                "(if: github.ref == 'refs/heads/main', or a condition with startsWith(github.ref, 'refs/heads/t0/release/') and no ||)")
        for job, lines in jobs(t0).items():
            if not any(re.match(r"^    continue-on-error:\s*true\b", l) for l in lines):
                errs.append(f"t0.yml: job {job} isn't continue-on-error: true (a red T0 must not fail the run)")
        for n, line in enumerate(t0.splitlines(), 1):
            m = re.match(r"^\s*(?:-\s+)?uses:\s*(\S.*?)\s*$", line)
            if m and not PINNED.match(m.group(1)):
                errs.append(f"t0.yml:{n}: `uses: {m.group(1)}` is not pinned to a full commit SHA")
            if re.search(r"(^|[\s;])set\s+-[a-wyz]*x", line):
                errs.append(f"t0.yml:{n}: shell tracing (set -x)")
        for name, text in files.items():
            on = text.split("\njobs:")[0]
            if name != "t0.yml" and re.search(r"^  push:\s*$", on, re.M) and not re.search(r"^    (branches|tags):", on, re.M) \
                    and "t0/**" not in on:
                errs.append(f"{name}: runs on every branch push, t0/** too (add branches-ignore: ['t0/**'])")
    nt = files.get("nightly.yml")
    if nt is not None:
        errs += check_scheduled("nightly.yml", nt)
    ci = files.get("ci.yml")
    if ci is not None and "build" in jobs(ci):
        errs += [f"ci.yml: job build: {e}" for e in job_cap(jobs(ci)["build"])]
    for name, text in sorted(files.items()):
        for job, lines in jobs(text).items():
            errs += [f"{name}: job {job}: {e}" for e in check_remeasure(lines)]
    if ci is not None and "t0_reuse.py" in ci:
        errs += check_t0_reuse(ci)
    cs = files.get("ci-status.yml")
    if cs is not None and nt is not None:
        names = re.search(r"^\s+workflows:\s*\[(.*)\]", cs, re.M)
        nightly = re.search(r"^name:\s*(.+?)\s*$", nt, re.M)
        if names and nightly and nightly.group(1) not in [n.strip().strip("'\"") for n in names.group(1).split(",")]:
            errs.append(f"ci-status.yml: doesn't record '{nightly.group(1)}' runs (their results must reach the ci-status branch, not a poll)")
    rel = files.get("release.yml")
    if rel is None:
        return errs + ["release.yml: missing"]
    for n, line in enumerate(rel.splitlines(), 1):
        m = re.match(r"^\s*(?:-\s+)?uses:\s*(\S.*?)\s*$", line)
        if m and not m.group(1).startswith("./") and not PINNED.match(m.group(1)):
            errs.append(f"release.yml:{n}: `uses: {m.group(1)}` is not pinned to a full commit SHA (pin it, comment the version)")
        if re.search(r"(^|[\s;])set\s+-[a-wyz]*x", line):
            errs.append(f"release.yml:{n}: shell tracing (set -x) would log secret-derived values")
    rj = jobs(rel)
    if "staged_run.py" not in "\n".join(rj.get("locate", [])):
        errs.append("release.yml: job locate doesn't pick the packages with tools/release/staged_run.py")
    if "verify_staged.py" not in "\n".join(rj.get("verify", [])):
        errs.append("release.yml: no job verify running tools/release/verify_staged.py")
    if environment(rj.get("publish", [])) != "release":
        errs.append("release.yml: job publish isn't in `environment: release` (the only holder of UPDATE_SIGNING_KEY)")
    for job in ("publish", "publish-members") + (("pypi",) if "pypi" in rj else ()):
        body = "\n".join(rj.get(job, []))
        if not re.search(r"needs:.*\bverify\b", body) or "verify_staged.py" not in body:
            errs.append(f"release.yml: job {job} must need verify and re-check the checksums (verify_staged.py)")
    # The wheels never hold the app (packages.yml jobs wheels/wheel-sums): verify's check of them may fail alone.
    vbody = "\n".join(rj.get("verify", []))
    wstep = re.search(r"\n      - id: wheels\n(.*?)(?=\n      - |\Z)", vbody, re.S)
    if wstep and "continue-on-error: true" not in wstep.group(1):
        errs.append("release.yml: job verify's step wheels must be continue-on-error (the wheels never hold the app release)")
    if "pypi" in rj and (re.search(r"secrets\.", "\n".join(rj["pypi"])) or environment(rj["pypi"]) != "pypi"):
        errs.append("release.yml: job pypi must be in `environment: pypi` and read no secret (Trusted Publishing only)")
    for job, lines in rj.items():
        got = [x.strip() for x in lines if SIGNPATH in x]
        if got and (got != ["SIGNPATH_API_TOKEN: ${{ secrets.SIGNPATH_API_TOKEN }}"] and not all(
                x.startswith("SIGNPATH_API_TOKEN: ${{ secrets.SIGNPATH_API_TOKEN }}") for x in got)
                or not any(re.match(r"^    uses:\s*\./\.github/workflows/packages\.yml\s*$", x) for x in lines)):
            errs.append(f"release.yml: job {job} reads SIGNPATH_API_TOKEN other than to pass it to the packages.yml call")
    if "publish-beta" in rj:  # a beta for everybody: a pre-release here, never latest, only for a tag that says so
        body = "\n".join(rj["publish-beta"])
        cond = next((x for x in rj["publish-beta"] if re.match(r"^    if:", x)), "")
        if environment(rj["publish-beta"]) != "release":
            errs.append("release.yml: job publish-beta isn't in `environment: release` (tags v* only)")
        for want in ("contains(needs.locate.outputs.tag, '-')", "needs.locate.outputs.public-beta == 'true'", "inputs.dry_run != true",
                     "needs.verify.result == 'success'", "needs.smoke.result == 'success'", "needs.smoke-mac.result == 'success'"):
            if want not in cond or "||" in cond:
                errs.append(f"release.yml: job publish-beta's `if:` must require {want} (and have no `||`)")
        if not re.search(r"needs:.*\bverify\b", body) or "verify_staged.py" not in body:
            errs.append("release.yml: job publish-beta must need verify and re-check the checksums (verify_staged.py)")
        for line in body.splitlines():
            if re.search(r"gh release (create|edit)\b", line) and "--draft=true" not in line and not ("--prerelease" in line and "--latest=false" in line):
                errs.append("release.yml: job publish-beta: every gh release create/edit needs --prerelease --latest=false")
        if re.search(r"secrets\.(?!UPDATE_SIGNING_KEY\b)", body) or "gh workflow run" in body:
            errs.append("release.yml: job publish-beta reads another secret or starts another workflow (it only signs and publishes)")
        mcond = next((x for x in rj.get("publish-members", []) if re.match(r"^    if:", x)), "")
        if "needs.locate.outputs.public-beta == 'false'" not in mcond:
            errs.append("release.yml: job publish-members must run only when public-beta is 'false' (a beta goes to one place)")
    holders = {j: l for j, l in rj.items() if any(TOKEN in x for x in l)}
    if not holders:
        errs.append("release.yml: no job publishes to the insiders repository with INSIDERS_REPO_TOKEN")
    for job, lines in holders.items():
        body = "\n".join(lines)
        if environment(lines) != MEMBER_ENV:
            errs.append(f"release.yml: job {job} holds INSIDERS_REPO_TOKEN but isn't in `environment: {MEMBER_ENV}`")
        if re.search(r"contents:\s*write", body):
            errs.append(f"release.yml: job {job} holds INSIDERS_REPO_TOKEN and a GitHub token that can write")
        if "contains(needs.locate.outputs.tag, '-')" not in body:
            errs.append(f"release.yml: job {job} isn't limited to betas (if: ... contains(needs.locate.outputs.tag, '-'))")
        if sum(TOKEN in x for x in lines) != 1:
            errs.append(f"release.yml: job {job} should pass INSIDERS_REPO_TOKEN to exactly one step")
    return errs


GOOD = """on:
  push:
    tags: ['v*']
permissions:
  contents: read
jobs:
  locate:
    steps:
      - run: python3 tools/release/staged_run.py --sha "$sha"
  build:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
      - uses: ./.github/workflows/packages.yml
  verify:
    steps:
      - run: python3 tools/release/verify_staged.py dist sums
  publish:
    needs: [locate, build, verify, smoke]
    environment: release
    steps:
      - run: python3 tools/release/verify_staged.py dist sums --sums-only
      - env:
          UPDATE_SIGNING_KEY: ${{ secrets.UPDATE_SIGNING_KEY }}
        run: tools/release/sign_sums.sh dist
  publish-members:
    needs: [locate, build, verify, smoke]
    if: ${{ contains(needs.locate.outputs.tag, '-') }}
    environment: member-release
    permissions:
      contents: read
    steps:
      - run: python3 tools/release/verify_staged.py dist sums --sums-only
      - name: Publish
        env:
          GH_TOKEN: ${{ secrets.INSIDERS_REPO_TOKEN }}
        run: gh release create
"""
MACJOB = """  mac-gate:
    needs: locate
    if: ${{ !cancelled() && needs.locate.result == 'success' && startsWith(github.ref, 'refs/tags/') && (inputs.dry_run != true || inputs.mac_sign_test == true) && !contains(needs.locate.outputs.tag, '-') }}
    runs-on: ubuntu-24.04
    environment: release
    permissions: {}
    outputs:
      on: ${{ steps.gate.outputs.on }}
    steps:
      - id: gate
        name: Developer ID secrets present?
        env:
          HAVE: ${{ secrets.MAC_DEVID_P12_B64 != '' }}
        run: echo "on=$HAVE" >> "$GITHUB_OUTPUT"
  mac-sign:
    needs: [locate, build, verify, mac-gate]
    if: ${{ !cancelled() && startsWith(github.ref, 'refs/tags/') && (needs.verify.result == 'success' || (inputs.mac_sign_test == true && inputs.dry_run == true)) && needs.mac-gate.outputs.on == 'true' && (inputs.dry_run != true || inputs.mac_sign_test == true) && !contains(needs.locate.outputs.tag, '-') }}
    runs-on: macos-15
    environment: release
    permissions:
      contents: read
    outputs:
      presigned: ${{ steps.done.outputs.presigned }}
    steps:
      - id: gate
        env:
          HAVE: ${{ secrets.MAC_DEVID_P12_B64 != '' }}
        run: echo "on=$HAVE" >> "$GITHUB_OUTPUT"
      - if: steps.gate.outputs.on == 'true'
        uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
      - if: steps.gate.outputs.on == 'true'
        name: keychain
        env:
          P12_B64: ${{ secrets.MAC_DEVID_P12_B64 }}
          P12_PASSWORD: ${{ secrets.MAC_DEVID_P12_PASSWORD }}
        run: security import
      - if: steps.gate.outputs.on == 'true'
        uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
        with:
          name: mac-presigned-dmg
          path: signed/*.dmg
          retention-days: ${{ inputs.mac_sign_test == true && 1 || 3 }}
      - id: done
        if: steps.gate.outputs.on == 'true'
        run: echo "presigned=true" >> "$GITHUB_OUTPUT"
      - name: Remove the temporary keychain
        if: always() && steps.gate.outputs.on == 'true'
        run: security delete-keychain "$KEYCHAIN"
  mac-notarize:
    needs: [locate, mac-sign]
    if: ${{ !cancelled() && startsWith(github.ref, 'refs/tags/') && needs.mac-sign.outputs.presigned == 'true' && (inputs.dry_run != true || inputs.mac_sign_test == true) && !contains(needs.locate.outputs.tag, '-') }}
    runs-on: macos-15
    environment: testflight
    permissions:
      contents: read
      id-token: write
      attestations: write
    outputs:
      signed: ${{ steps.done.outputs.signed }}
    steps:
      - name: notarize
        env:
          ASC_KEY_P8: ${{ secrets.ASC_KEY_P8 }}
        run: |
          printf '%s\\n' "$ASC_KEY_P8" > key.p8
          xcrun notarytool submit x.dmg
      - id: attest
        uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        continue-on-error: true
        with:
          subject-path: signed/*.dmg
      - if: steps.attest.outcome == 'failure'
        run: sleep 45
      - if: steps.attest.outcome == 'failure'
        uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        with:
          subject-path: signed/*.dmg
      - uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
        with:
          name: signed-macos-dmg
          path: signed/*.dmg
          retention-days: ${{ inputs.mac_sign_test == true && 1 || 14 }}
      - id: done
        run: echo "signed=true" >> "$GITHUB_OUTPUT"
      - name: Remove the key file
        if: always()
        run: rm -f "$RUNNER_TEMP/AuthKey.p8"
  mac-result:
    needs: [mac-gate, mac-sign, mac-notarize]
    if: ${{ !cancelled() && needs.mac-gate.result == 'success' }}
    runs-on: ubuntu-24.04
    permissions: {}
    steps:
      - run: echo "::notice title=macOS signing::macOS: ad-hoc"
"""
SMOKEJOBS = """  smoke:
    runs-on: ubuntu-24.04
    steps:
      - run: python3 tests/release_smoke.py
  smoke-mac:
    name: macOS .dmg smoke passed in the Packages run
    runs-on: ubuntu-24.04
    steps:
      - run: |
          res=$(gh api "repos/$REPO/actions/runs/$RUN/jobs" --jq '.jobs[] | select(.name | endswith("macOS .dmg smoke")) | .conclusion')
          [ "$res" != success ] && exit 1
"""
GOOD_BETA = GOOD.replace("contains(needs.locate.outputs.tag, '-') }}", "contains(needs.locate.outputs.tag, '-') && needs.locate.outputs.public-beta == 'false' }}") + """  publish-beta:
    needs: [locate, build, verify, smoke, smoke-mac]
    if: ${{ needs.verify.result == 'success' && needs.smoke.result == 'success' && needs.smoke-mac.result == 'success' && inputs.dry_run != true && contains(needs.locate.outputs.tag, '-') && needs.locate.outputs.public-beta == 'true' }}
    environment: release
    steps:
      - run: python3 tools/release/verify_staged.py dist sums --sums-only
      - env:
          UPDATE_SIGNING_KEY: ${{ secrets.UPDATE_SIGNING_KEY }}
        run: tools/release/sign_sums.sh dist
      - run: gh release create "$TAG" --draft --prerelease --latest=false
      - run: gh release edit "$TAG" --draft=false --prerelease --latest=false
"""
GOOD_SMOKE = GOOD.replace("  publish:\n    needs: [locate, build, verify, smoke]\n    environment: release\n",
                          SMOKEJOBS + "  publish:\n    needs: [locate, build, verify, smoke, smoke-mac]\n    if: ${{ needs.smoke-mac.result == 'success' }}\n    environment: release\n")
LOCATE_MAC = """  locate:
    steps:
      - env:
          MAC_SIGN_TEST: ${{ inputs.mac_sign_test }}
        run: |
          if [ "$MAC_SIGN_TEST" = true ]; then
            [ "$DRY_RUN" = true ] || { echo "::error::mac_sign_test needs dry_run=true"; exit 1; }
          fi
          python3 tools/release/staged_run.py --sha "$sha"
          if [ "$MAC_SIGN_TEST" = true ]; then
            st=$(gh api "repos/$REPO/compare/$br...$sha" --jq .status)
          fi
          if [ "$MAC_SIGN_TEST" = true ]; then
            ok=$(gh api "repos/$REPO/actions/runs/$run" --jq 'select(.path == ".github/workflows/packages.yml"
                  and (.event == "push" or .event == "workflow_dispatch") and .head_repository.full_name == "'"$REPO"'"
                  and (.head_branch == "main" or .head_branch == "staging" or (.head_branch | startswith("ci/")))) | .id')
          fi
"""
GOOD_MAC = GOOD.replace("  locate:\n    steps:\n      - run: python3 tools/release/staged_run.py --sha \"$sha\"\n", LOCATE_MAC).replace("  publish:\n    needs: [locate, build, verify, smoke]\n    environment: release\n    steps:\n", MACJOB + """  publish:
    needs: [locate, build, verify, smoke, mac-gate, mac-sign, mac-notarize, mac-result]
    if: ${{ !cancelled() && needs.verify.result == 'success' }}
    environment: release
    permissions:
      contents: write
      attestations: read
    steps:
""").replace("""      - env:
          UPDATE_SIGNING_KEY""", """      - if: needs.mac-notarize.outputs.signed == 'true'
        uses: actions/download-artifact@9000827ccba6bdab643e8b6fd33ac0654aef8333 # v8.0.2
        with:
          name: signed-macos-dmg
      - name: Swap in the signed .dmg
        if: needs.mac-notarize.outputs.signed == 'true'
        continue-on-error: true
        run: python3 tools/release/verify_staged.py dist sums --replace-dmg signed/x.dmg
      - name: Version-less copies
        run: cp a b
      - name: Checksums
        run: cd dist && sha256sum * > SHA256SUMS.txt
      - env:
          UPDATE_SIGNING_KEY""")
ATT = "actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2"
PACKAGES = """on:
  push:
    branches: [main, staging]
jobs:
  reuse:
    steps:
      - run: python3 tools/release/staged_run.py --sha "$SHA" --before-run "$RUN" --wait --full
  linux:
    permissions:
      id-token: write
    steps:
      - uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
        with:
          path: |
            build/*.deb
            build/*.mcpb
      - id: attest
        uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        continue-on-error: true
        with:
          subject-path: |
            build/*.deb
            build/*.mcpb
      - if: steps.attest.outcome == 'failure'
        run: sleep 45
      - if: steps.attest.outcome == 'failure'
        uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        with:
          subject-path: |
            build/*.deb
            build/*.mcpb
  sums:
    steps:
      - uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
"""


PK_SMOKE = PACKAGES + """  macos-smoke:
    name: macOS .dmg smoke
    needs: macos
    if: ${{ !cancelled() && needs.macos.result == 'success' }}
    steps:
      - run: |
          hdiutil attach pkg/*.dmg
          codesign --verify --deep SculptForge.app
          python3 tests/release_smoke.py --cli x
          sculptforge --ui-test tests/ui/release_smoke.sfui
"""
SIGN_IF = "if: env.SIGN == 'true'"
SP_USES = "signpath/github-action-submit-signing-request@f6d04783b4569d051e0c80105fe66e82819d0092 # v3.0"
# packages.yml with the Windows job as it signs (SIGNING=signpath): the one place the token may be read
SIGNED = PACKAGES.replace("  sums:", f"""  windows:
    permissions:
      id-token: write
    env:
      SIGN: ${{{{ vars.SIGNING == 'signpath' && (github.ref == 'refs/heads/staging' || startsWith(github.ref, 'refs/tags/v')) }}}}
    steps:
      - {SIGN_IF}
        id: in
        uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
        with:
          name: signing-binaries-unsigned
          path: signing/binaries/*
      - name: Signing - SignPath signs the binaries
        {SIGN_IF}
        uses: {SP_USES}
        with:
          api-token: ${{{{ secrets.SIGNPATH_API_TOKEN }}}}
          github-artifact-id: ${{{{ steps.in.outputs.artifact-id }}}}
      - {SIGN_IF}
        run: ./tools/ci/verify_signed.ps1 -Path build/x.exe
      - run: Write-Host "::notice title=Windows signing::$line" >> $env:GITHUB_STEP_SUMMARY
      - uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
        with:
          name: windows
          path: |
            build/*.exe
      - id: attest
        uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        continue-on-error: true
        with:
          subject-path: |
            build/*.exe
      - if: steps.attest.outcome == 'failure'
        run: sleep 45
      - if: steps.attest.outcome == 'failure'
        uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        with:
          subject-path: |
            build/*.exe
  sums:""")
# SIGNED with the input `only`: a branch's Windows packages alone, nothing of them attested, signed or cached
ONLY_WIN = SIGNED.replace("jobs:\n", "env:\n  SAVE_CACHE: ${{ github.ref == 'refs/heads/main' && github.event_name != 'pull_request' }}\njobs:\n", 1).replace(
    "startsWith(github.ref, 'refs/tags/v')) }}", "startsWith(github.ref, 'refs/tags/v')) || (" + SIGN_DISPATCH + " && " + ONLY_OFF + ") }}").replace(
    "    steps:\n      - " + SIGN_IF, "    steps:\n      - name: x\n        if: " + ONLY_REFUSED + "\n        run: throw \"no\"\n"
    "      - name: Downloads\n        if: " + ONLY_OFF + "\n        uses: actions/cache@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0\n"
    "      - uses: actions/cache/restore@55cc8345863c7cc4c66a329aec7e433d2d1c52a9 # v6.1.0\n"
    "      - if: env.SAVE_CACHE == 'true'\n        uses: actions/cache/save@55cc8345863c7cc4c66a329aec7e433d2d1c52a9 # v6.1.0\n      - " + SIGN_IF, 1)
_head, _win = ONLY_WIN.split("  windows:\n")
ONLY_WIN = _head + "  windows:\n" + _win.replace("      - id: attest\n", "      - id: attest\n        if: " + ONLY_OFF + "\n").replace(
    "      - if: steps.attest", "      - if: " + ONLY_OFF + " && steps.attest")
RELEASE_CALL = """  rebuild:
    uses: ./.github/workflows/packages.yml
    secrets:
      SIGNPATH_API_TOKEN: ${{ secrets.SIGNPATH_API_TOKEN }}
"""


INTEGRATIONS = """on:
  push:
    tags: ['blender-v[0-9]*']
permissions:
  contents: read
jobs:
  sign:
    runs-on: ubuntu-24.04
    environment: release
    steps:
      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
      - env:
          UPDATE_SIGNING_KEY: ${{ secrets.UPDATE_SIGNING_KEY }}
        run: tools/release/sign_sums.sh dist
  publish:
    needs: sign
    runs-on: ubuntu-24.04
    permissions:
      contents: write
    steps:
      - run: openssl pkeyutl -verify -pubin -rawin -in dist/SHA256SUMS.txt -sigfile dist/SHA256SUMS.txt.sig
      - env:
          GH_TOKEN: ${{ github.token }}
        run: gh release create x --latest=false
"""


T0 = """on:
  push:
    branches: [main, 't0/**']
permissions:
  contents: read
jobs:
  t0:
    runs-on: ubuntu-24.04
    continue-on-error: true
    steps:
      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
      - uses: actions/cache/restore@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0
      - if: github.ref == 'refs/heads/main'
        uses: actions/cache/save@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0
      - run: bash tools/ci/t0.sh
"""


NIGHTLY = """name: Nightly
on:
  schedule:
    - cron: '17 9 * * *'
  workflow_dispatch:
permissions:
  contents: read
jobs:
  sanitizers:
    runs-on: ubuntu-24.04
    timeout-minutes: 30
    steps:
      - uses: actions/cache/restore@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0
      - name: Compiler cache (save; main only)
        if: github.ref == 'refs/heads/main'
        uses: actions/cache/save@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0
      - run: build/sf_fuzz_parsers --seconds 900
"""
TIMING_STEP = """      - name: Test
        env: { SF_TIMING_STRICT: '0' }
        run: x
"""
CI_STATUS = """on:
  workflow_run:
    workflows: [CI, T0, Packages, Release, Nightly]
"""
CI_REMEASURE = """on:
  pull_request:
permissions:
  contents: read
jobs:
  build:
    runs-on: macos-15
    timeout-minutes: 75
    steps:
      - name: Test
        id: t
        run: python3 tools/test/run.py --remeasure-later build/r.json -- -j 4
      - name: Test budget remeasure
        if: ${{ !cancelled() && steps.t.outcome != 'skipped' }}
        timeout-minutes: 15
        run: python3 tools/test/run.py --remeasure build/r.json --time-limit 840
"""
CI_BUILD = """on:
  pull_request:
permissions:
  contents: read
jobs:
  build:
    runs-on: macos-15
    timeout-minutes: 45
    steps:
      - run: true
"""

CI_T0 = """on:
  workflow_dispatch:
    inputs:
      full:
        type: boolean
permissions:
  contents: read
jobs:
  changes:
    runs-on: ubuntu-24.04
    env:
      MATRIX: >-
        [{"name":"Linux x86_64","key":"linux-x86_64","shard":1,"shards":2},{"name":"Linux ARM64","key":"linux-arm64","shard":1,"shards":1},
        {"name":"macOS","key":"macos","shard":1,"shards":1},{"name":"Windows","key":"windows","shard":1,"shards":1}]
    steps:
      - id: diff
        run: echo
      - id: t0
        if: github.event_name == 'workflow_dispatch' && inputs.full == true && steps.diff.outputs.code == 'true'
        run: python3 -I tools/ci/t0_reuse.py
  build:
    runs-on: ${{ matrix.os }}
    timeout-minutes: 45
    strategy:
      matrix: ${{ fromJSON(needs.changes.outputs.matrix) }}
    steps:
      - run: true
"""


PYPI = """  pypi:
    needs: [locate, build, verify, publish]
    environment: pypi
    permissions:
      id-token: write
    steps:
      - run: python3 tools/release/verify_staged.py dist sums/SHA256SUMS.wheels.txt
      - uses: pypa/gh-action-pypi-publish@7245906fb61fa33a13554f9d5fb856fe61758086 # v1.14.3
        with:
          packages-dir: dist
"""


PLAY = """on:
  workflow_dispatch:
    inputs:
      track:
        type: choice
permissions:
  contents: read
jobs:
  guard:
    runs-on: ubuntu-24.04
    steps:
      - run: echo
      - name: Release notes
        run: |
          python3 -I tools/android/fastlane_changelog.py 1.2.3
          python3 -I tools/android/fastlane_changelog.py 1.2.3 --lint
  build:
    needs: guard
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
  publish:
    needs: [guard, build]
    if: ${{ !cancelled() && startsWith(github.ref, 'refs/tags/v') }}
    runs-on: ubuntu-24.04
    environment: play
    permissions:
      contents: read
      id-token: write
    env:
      PLAY_PROVIDER: projects/123456789012/locations/global/workloadIdentityPools/github/providers/sculptforge
      PLAY_SERVICE_ACCOUNT: play-publisher@sculptforge-store-publish.iam.gserviceaccount.com
    steps:
      - name: Sign
        env:
          ANDROID_UPLOAD_KEYSTORE_B64: ${{ secrets.ANDROID_UPLOAD_KEYSTORE_B64 }}
          ANDROID_UPLOAD_KEYSTORE_PASSWORD: ${{ secrets.ANDROID_UPLOAD_KEYSTORE_PASSWORD }}
          ANDROID_UPLOAD_KEY_PASSWORD: ${{ secrets.ANDROID_UPLOAD_KEY_PASSWORD }}
        run: |
          umask 077
          jarsigner -storepass:env ANDROID_UPLOAD_KEYSTORE_PASSWORD -keypass:env ANDROID_UPLOAD_KEY_PASSWORD x upload
      - name: Delete the keystore
        if: always()
        run: rm -f "$RUNNER_TEMP/android-upload.jks"
      - name: Check the commit holds
        run: python3 -I -c "import check_workflows; check_workflows.check_play_commit(x)"
      - name: Check the certificate
        if: inputs.track == 'internal'
        run: scripts/android-play-verify.sh signed/*.aab
      - uses: google-github-actions/auth@7c6bc770dae815cd3e89ee6cdf493a5fab2cc093 # v3.0.0
        with:
          workload_identity_provider: p
      - name: Play
        env:
          TRACK: ${{ inputs.track }}
        run: python3 scripts/android-play-upload.py "$TRACK"
"""

PLAY_LIVE = PLAY.replace("        type: choice\n", "        type: choice\n      live_code:\n        type: string\n        default: ''\n", 1).replace(
    "          TRACK: ${{ inputs.track }}\n", "          TRACK: ${{ inputs.track }}\n          LIVE_CODE: ${{ inputs.live_code }}\n").replace(
    'upload.py "$TRACK"', 'upload.py "$TRACK" --live-code "$LIVE_CODE"')


ANDROID_CONC = """concurrency:
  group: android-${{ github.ref }}-${{ inputs.verify_tag || 'build' }}
  cancel-in-progress: ${{ !inputs.verify_tag && !startsWith(github.ref, 'refs/tags/v') }} # (never a verify)
"""
ANDROID_DISPATCH = """  workflow_dispatch:
    inputs:
      verify_tag:
        required: false
        type: string
"""


ANDROID = """on:
  push:
    branches: [main]
    tags: ['v*']
permissions:
  contents: read
jobs:
  apk:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1
  android-release-sign:
    needs: apk
    if: startsWith(github.ref, 'refs/tags/v') && github.event_name != 'pull_request'
    runs-on: ubuntu-24.04
    environment: android-release
    steps:
      - name: Sign
        env:
          ANDROID_KEYSTORE_B64: ${{ secrets.ANDROID_KEYSTORE_B64 }}
          ANDROID_KEY_PASSWORD: ${{ secrets.ANDROID_KEY_PASSWORD }}
        run: |
          umask 077
          apksigner sign --ks-pass env:ANDROID_KEY_PASSWORD --key-pass env:ANDROID_KEY_PASSWORD x
      - name: Delete the keystore
        if: always()
        run: rm -f "$RUNNER_TEMP/android-release.p12"
      - run: scripts/android-verify.sh signed/*.apk
  release-sign-skipped:
    needs: [apk, android-release-sign]
    if: always() && !startsWith(github.ref, 'refs/tags/v')
    runs-on: ubuntu-24.04
    steps:
      - env:
          RESULT: ${{ needs.android-release-sign.result }}
        run: '[ "$RESULT" = skipped ]'
"""


IOS_SKIP = "    if: ${{ !(github.event_name == 'push' && startsWith(github.ref, 'refs/heads/') && startsWith(github.event.head_commit.message, 'Release ')) }}\n"
IOS = """name: iPad
on:
  push:
    branches: [main, staging]
    tags: ['v*']
    paths:
      - 'packaging/ios/**'
      - 'CMakeLists.txt'
  workflow_dispatch:
concurrency:
  group: ios-${{ github.event_name }}-${{ github.ref }}-${{ github.event_name == 'workflow_dispatch' && inputs.testflight && 'tf' || 'ci' }}
  cancel-in-progress: ${{ github.event_name != 'workflow_dispatch' }}
jobs:
  simulator:
""" + IOS_SKIP + """    runs-on: macos-15
    steps: []
  store-simulator:
""" + IOS_SKIP + """    runs-on: macos-15
    steps: []
  device:
""" + IOS_SKIP + """    runs-on: macos-15
    steps: []
  testflight:
    needs: [simulator]
    if: github.event_name == 'workflow_dispatch' && inputs.testflight && github.ref == 'refs/heads/main'
    runs-on: macos-15
    environment: testflight
    steps:
      - name: Archive, sign and upload
        shell: bash
        env:
          ASC_KEY_ID: ${{ secrets.ASC_KEY_ID }}
          DIST_CERT_PASSWORD: ${{ secrets.DIST_CERT_PASSWORD }}
        run: |
          scripts/ios-testflight.sh --check
          scripts/ios-testflight.sh --build 1
      - name: Remove the temporary keychain and profile
        if: always()
        run: security delete-keychain "$RUNNER_TEMP/sf-signing.keychain-db" || true
"""


def self_test():
    cases = {
        "good": ({"release.yml": GOOD}, 0),
        "unpinned": ({"release.yml": GOOD.replace("checkout@3d3c42e5aac5ba805825da76410c181273ba90b1", "checkout@v7")}, 1),
        "short sha": ({"release.yml": GOOD.replace("3d3c42e5aac5ba805825da76410c181273ba90b1", "3d3c42e")}, 1),
        "public beta": ({"release.yml": GOOD_BETA}, 0),
        "public beta: another environment": ({"release.yml": GOOD_BETA.replace("public-beta == 'true' }}\n    environment: release\n", "public-beta == 'true' }}\n    environment: member-release\n")}, 1),
        "public beta: any beta": ({"release.yml": GOOD_BETA.replace(" && needs.locate.outputs.public-beta == 'true'", "")}, 1),
        "public beta: or": ({"release.yml": GOOD_BETA.replace(" && needs.locate.outputs.public-beta == 'true'", " || needs.locate.outputs.public-beta == 'true'")}, 1),
        "public beta: in a dry run": ({"release.yml": GOOD_BETA.replace("inputs.dry_run != true && ", "")}, 1),
        "public beta: latest": ({"release.yml": GOOD_BETA.replace("--draft=false --prerelease --latest=false", "--draft=false --prerelease")}, 1),
        "public beta: no pre-release": ({"release.yml": GOOD_BETA.replace("--draft --prerelease --latest=false", "--draft --latest=false")}, 1),
        "public beta: members get it too": ({"release.yml": GOOD_BETA.replace(" && needs.locate.outputs.public-beta == 'false'", "")}, 1),
        "no environment": ({"release.yml": GOOD.replace("    environment: member-release\n", "")}, 1),
        "packages good": ({"release.yml": GOOD, "packages.yml": PACKAGES}, 0),
        "packages nightly": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("[main, staging]\n", "[staging]\n  schedule:\n    - cron: '1 2 * * *'\n")}, 0),
        "packages staging only": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("[main, staging]", "[staging]")}, 1),
        "packages not on staging": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("[main, staging]", "[main]")}, 1),
        "packages unattested": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("attest-build-provenance", "x")}, 1),
        "packages attest unpinned": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("@4d101475d8b20a2381f78447822ac1eab6504dd8", "@v4")}, 1),
        "attest: no retry": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("      - if: steps.attest.outcome == 'failure'\n        run: sleep 45\n      - if: steps.attest.outcome == 'failure'\n        uses: " + ATT + "\n        with:\n          subject-path: |\n            build/*.deb\n            build/*.mcpb\n", "")}, 1),
        "attest: first try fails the job": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("        continue-on-error: true\n", "", 1)}, 1),
        "attest: retry always runs": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("      - if: steps.attest.outcome == 'failure'\n        uses:", "      - uses:")}, 1),
        "attest: retry can fail open": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("steps.attest.outcome == 'failure'\n        uses: " + ATT + "\n", "steps.attest.outcome == 'failure'\n        uses: " + ATT + "\n        continue-on-error: true\n")}, 1),
        "attest: retry runs after success": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("steps.attest.outcome == 'failure'\n        uses:", "steps.attest.outcome == 'success'\n        uses:")}, 1),
        "attest: retry attests other files": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("steps.attest.outcome == 'failure'\n        uses: " + ATT + "\n        with:\n          subject-path: |\n            build/*.deb\n", "steps.attest.outcome == 'failure'\n        uses: " + ATT + "\n        with:\n          subject-path: |\n")}, 1),
        "attest: windows retry good": ({"release.yml": GOOD, "packages.yml": SIGNED}, 0),
        "attest: windows first try fails open elsewhere": ({"release.yml": GOOD, "packages.yml": SIGNED.replace("        continue-on-error: true\n", "        continue-on-error: true\n", 1).replace("      - run: Write-Host", "      - continue-on-error: true\n        run: Write-Host")}, 1),
        "mac: retry lost its condition": ({"release.yml": GOOD_MAC.replace("      - if: steps.attest.outcome == 'failure'\n        uses:", "      - uses:")}, 1),
        **{f"mac: {k}": ({"release.yml": GOOD_MAC.replace("          xcrun notarytool submit x.dmg\n", f"          {v}\n          xcrun notarytool submit x.dmg\n")}, n)
           for k, v, n in (("wc compared as text", """[ "$(echo "$dmg" | wc -l)" = 1 ] || exit 1""", 1), ("wc piped to grep -x", "ls x | wc -l | grep -qx 1", 1),
                           ("wc of a file compared", """[ "$(wc -l < x)" != 0 ]""", 1), ("wc trimmed", """[ "$(ls x | wc -l | tr -d ' ')" = 1 ]""", 0),
                           ("wc compared with -eq", """[ "$(ls x | wc -l)" -eq 1 ]""", 0))},
        "wc on ubuntu": ({"release.yml": GOOD, "x.yml": "jobs:\n  a:\n    runs-on: ubuntu-24.04\n    steps:\n      - run: ls x | wc -l | grep -qx 1\n"}, 0),
        "mac: retry good": ({"release.yml": GOOD_MAC}, 0),
        "packages attests less": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("            build/*.mcpb\n  sums:", "  sums:")}, 1),
        "packages only=windows": ({"release.yml": GOOD, "packages.yml": PACKAGES + "      - name: x\n        if: " + ONLY_REFUSED + "\n        run: throw \"no\"\n"}, 0),
        "only=windows: nothing lasting": ({"release.yml": GOOD, "packages.yml": ONLY_WIN}, 0),
        "only=windows attests": ({"release.yml": GOOD, "packages.yml": ONLY_WIN.replace("      - id: attest\n        if: " + ONLY_OFF + "\n", "      - id: attest\n")}, 1),
        "only=windows attests on the second try": ({"release.yml": GOOD, "packages.yml": ONLY_WIN.replace(ONLY_OFF + " && steps.attest.outcome == 'failure'\n        uses", "steps.attest.outcome == 'failure'\n        uses")}, 2),
        "only=windows attests: or": ({"release.yml": GOOD, "packages.yml": ONLY_WIN.replace("      - id: attest\n        if: " + ONLY_OFF, "      - id: attest\n        if: always() || " + ONLY_OFF)}, 2),
        "only=windows saves the downloads": ({"release.yml": GOOD, "packages.yml": ONLY_WIN.replace("      - name: Downloads\n        if: " + ONLY_OFF + "\n", "      - name: Downloads\n")}, 1),
        "only=windows saves the compiler cache": ({"release.yml": GOOD, "packages.yml": ONLY_WIN.replace("      - if: env.SAVE_CACHE == 'true'\n        uses", "      - uses")}, 1),
        "only=windows: SAVE_CACHE on branches": ({"release.yml": GOOD, "packages.yml": ONLY_WIN.replace("github.ref == 'refs/heads/main' && github.event_name", "github.event_name")}, 1),
        "only=windows signs with sign_test": ({"release.yml": GOOD, "packages.yml": ONLY_WIN.replace(SIGN_DISPATCH + " && " + ONLY_OFF, SIGN_DISPATCH)}, 2),
        "packages only=windows on tags": ({"release.yml": GOOD, "packages.yml": PACKAGES + "      - name: x\n        if: " + ONLY_REFUSED.replace(" || !startsWith(github.ref, 'refs/heads/')", "") + "\n        run: throw \"no\"\n"}, 1),
        "packages secret": ({"release.yml": GOOD, "packages.yml": PACKAGES + "        env: { K: '${{ secrets.X }}' }\n"}, 1),
        "packages paths filter": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("[main, staging]\n", "[main, staging]\n    paths: ['**', '!website/**']\n")}, 1),
        "packages paths-ignore": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("[main, staging]\n", "[main, staging]\n    paths-ignore: [website/**]\n")}, 1),
        "packages no reuse": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("staged_run.py", "x.py")}, 1),
        "packages reuse waits on newer": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace(' --before-run "$RUN"', "")}, 1),
        "signing key outside env": ({"release.yml": GOOD.replace("    environment: release\n", "")}, 1),
        "signing key at repo level elsewhere": ({"release.yml": GOOD, "x.yml": f"jobs:\n  a:\n    env:\n      K: ${{{{ {SIGNING} }}}}\n"}, 1),
        "no staged_run": ({"release.yml": GOOD.replace("staged_run.py", "x.py")}, 1),
        "no verify job": ({"release.yml": GOOD.replace("  verify:\n", "  check:\n")}, 1),
        "publish without verify": ({"release.yml": GOOD.replace("needs: [locate, build, verify, smoke]\n    environment: release", "needs: [locate, build, smoke]\n    environment: release")}, 1),
        "members without re-check": ({"release.yml": GOOD.replace("      - run: python3 tools/release/verify_staged.py dist sums --sums-only\n      - name: Publish", "      - name: Publish")}, 1),
        "other environment": ({"release.yml": GOOD.replace("member-release", "production")}, 1),
        "write token": ({"release.yml": GOOD.replace("      contents: read\n    steps", "      contents: write\n    steps")}, 1),
        "not beta-only": ({"release.yml": GOOD.replace("contains(needs.locate.outputs.tag, '-')", "true")}, 1),
        "set -x": ({"release.yml": GOOD.replace("run: gh release create", "run: set -ex; gh release create")}, 1),
        "no publisher": ({"release.yml": GOOD.replace(TOKEN, "github.token")}, 1),
        "prt": ({"release.yml": GOOD, "x.yml": "on:\n  pull_request_target:\njobs:\n  a:\n    steps: []\n"}, 1),
        "repo-level reader": ({"release.yml": GOOD, "x.yml": f"jobs:\n  a:\n    env:\n      T: ${{{{ {TOKEN} }}}}\n"}, 1),
        "integrations good": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS}, 0),
        "integrations unpinned": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1", "@v7")}, 1),
        "integrations other secret": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "github.token", "secrets.REPO_SIGNING_KEY")}, 1),
        "integrations key outside env": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "    environment: release\n", "")}, 1),
        "integrations signer can write": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "    environment: release\n", "    environment: release\n    permissions:\n      contents: write\n")}, 1),
        "integrations unverified publish": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "openssl pkeyutl -verify", "true")}, 1),
        "integrations unsigned": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "secrets.UPDATE_SIGNING_KEY", "github.token")}, 1),
        "integrations on a branch": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "    tags: ['blender-v[0-9]*']", "    branches: [main]")}, 1),
        "integrations dispatch": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace(
            "jobs:", "  workflow_dispatch:\njobs:", 1)}, 1),
        "integrations set -x": ({"release.yml": GOOD, "integrations.yml": INTEGRATIONS.replace("run: gh release", "run: set -x; gh release")}, 1),
        "mac good": ({"release.yml": GOOD_MAC}, 0),
        "mac: secret in another workflow": ({"release.yml": GOOD_MAC, "x.yml": "jobs:\n  a:\n    env:\n      K: ${{ secrets.MAC_DEVID_P12_B64 }}\n"}, 1),
        "mac: secret in another job": ({"release.yml": GOOD_MAC.replace("  publish-members:\n", "  publish-members:\n    env:\n      K: ${{ secrets.MAC_DEVID_P12_PASSWORD }}\n")}, 1),
        "mac: ASC secret in another job": ({"release.yml": GOOD_MAC.replace("  publish-members:\n", "  publish-members:\n    env:\n      K: ${{ secrets.ASC_KEY_P8 }}\n")}, 1),
        "mac: no gate job": ({"release.yml": GOOD_MAC.replace("  mac-gate:\n", "  mac-gate-x:\n")}, 1),
        "mac: gate runs on a branch": ({"release.yml": GOOD_MAC.replace("needs.locate.result == 'success' && startsWith(github.ref, 'refs/tags/') && ", "needs.locate.result == 'success' && ")}, 1),
        "mac: sign runs on a branch": ({"release.yml": GOOD_MAC.replace("!cancelled() && startsWith(github.ref, 'refs/tags/') && (needs.verify.result", "!cancelled() && (needs.verify.result")}, 1),
        "mac: gate on a macOS runner": ({"release.yml": GOOD_MAC.replace("    runs-on: ubuntu-24.04\n    environment: release\n    permissions: {}\n", "    runs-on: macos-15\n    environment: release\n    permissions: {}\n")}, 1),
        "mac: gate outside the environment": ({"release.yml": GOOD_MAC.replace("    runs-on: ubuntu-24.04\n    environment: release\n    permissions: {}\n", "    runs-on: ubuntu-24.04\n    permissions: {}\n")}, 1),
        "mac: gate can read the repo": ({"release.yml": GOOD_MAC.replace("    environment: release\n    permissions: {}\n", "    environment: release\n    permissions:\n      contents: read\n")}, 1),
        "mac: gate reads another secret": ({"release.yml": GOOD_MAC.replace("    permissions: {}\n    outputs:\n      on:", "    permissions: {}\n    outputs:\n      on:").replace("      - id: gate\n        name: Developer ID secrets present?\n        env:\n          HAVE:", "      - id: gate\n        name: Developer ID secrets present?\n        env:\n          X: ${{ secrets.ASC_KEY_ID }}\n          HAVE:")}, 1),
        "mac: gate checks out": ({"release.yml": GOOD_MAC.replace("    steps:\n      - id: gate\n        name: Developer ID secrets present?", "    steps:\n      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1\n      - id: gate\n        name: Developer ID secrets present?")}, 1),
        "mac: sign doesn't need the gate": ({"release.yml": GOOD_MAC.replace("needs: [locate, build, verify, mac-gate]", "needs: [locate, build, verify]")}, 1),
        "mac: sign runs without the gate's yes": ({"release.yml": GOOD_MAC.replace(" && needs.mac-gate.outputs.on == 'true'", "")}, 1),
        "smoke good": ({"release.yml": GOOD_SMOKE, "packages.yml": PK_SMOKE}, 0),
        "smoke: macOS entry in release.yml's smoke": ({"release.yml": GOOD_SMOKE.replace("  smoke:\n    runs-on: ubuntu-24.04\n", "  smoke:\n    runs-on: macos-15\n"), "packages.yml": PK_SMOKE}, 1),
        "smoke: no smoke-mac job": ({"release.yml": GOOD_SMOKE.replace("  smoke-mac:\n", "  smoke-mac-x:\n"), "packages.yml": PK_SMOKE}, 1),
        "smoke: smoke-mac on macOS": ({"release.yml": GOOD_SMOKE.replace("    name: macOS .dmg smoke passed in the Packages run\n    runs-on: ubuntu-24.04\n", "    name: macOS .dmg smoke passed in the Packages run\n    runs-on: macos-15\n"), "packages.yml": PK_SMOKE}, 1),
        "smoke: smoke-mac doesn't fail": ({"release.yml": GOOD_SMOKE.replace('[ "$res" != success ] && exit 1', "true"), "packages.yml": PK_SMOKE}, 1),
        "smoke: publish doesn't need smoke-mac": ({"release.yml": GOOD_SMOKE.replace("verify, smoke, smoke-mac]", "verify, smoke]"), "packages.yml": PK_SMOKE}, 1),
        "smoke: publish runs when it failed": ({"release.yml": GOOD_SMOKE.replace("needs.smoke-mac.result == 'success'", "true"), "packages.yml": PK_SMOKE}, 1),
        "smoke: packages.yml has no macos-smoke": ({"release.yml": GOOD_SMOKE, "packages.yml": PACKAGES}, 1),
        "smoke: macos-smoke renamed": ({"release.yml": GOOD_SMOKE, "packages.yml": PK_SMOKE.replace("name: macOS .dmg smoke", "name: mac check")}, 1),
        "smoke: macos-smoke runs after a failed build": ({"release.yml": GOOD_SMOKE, "packages.yml": PK_SMOKE.replace("needs.macos.result == 'success'", "true")}, 1),
        "smoke: macos-smoke tests nothing": ({"release.yml": GOOD_SMOKE, "packages.yml": PK_SMOKE.replace("release_smoke.py", "x.py")}, 1),
        "mac: not in release": ({"release.yml": GOOD_MAC.replace("    runs-on: macos-15\n    environment: release\n", "    runs-on: macos-15\n")}, 1),
        "mac: self-hosted runner": ({"release.yml": GOOD_MAC.replace("runs-on: macos-15", "runs-on: ${{ vars.SF_RUNNER_MAC }}")}, 1),
        "mac: job env": ({"release.yml": GOOD_MAC.replace("    environment: release\n    permissions:\n      contents: read\n    outputs:\n      presigned", "    environment: release\n    env:\n      A: b\n    permissions:\n      contents: read\n    outputs:\n      presigned")}, 1),
        "mac: runs for betas": ({"release.yml": GOOD_MAC.replace(" && !contains(needs.locate.outputs.tag, '-') }}\n    runs-on: macos", " }}\n    runs-on: macos")}, 1),
        "mac: runs for dry runs": ({"release.yml": GOOD_MAC.replace("(inputs.dry_run != true || inputs.mac_sign_test == true)", "inputs.mac_sign_test == true")}, 1),
        "mac: other secret": ({"release.yml": GOOD_MAC.replace("ASC_KEY_P8: ${{ secrets.ASC_KEY_P8 }}", "ASC_KEY_P8: ${{ secrets.UPDATE_SIGNING_KEY }}")}, 1),
        "mac: can write": ({"release.yml": GOOD_MAC.replace("      contents: read\n      id-token: write", "      contents: write\n      id-token: write")}, 1),
        "mac: absent secret, checkout still runs": ({"release.yml": GOOD_MAC.replace("      - if: steps.gate.outputs.on == 'true'\n        uses: actions/checkout", "      - uses: actions/checkout")}, 1),
        "mac: absent secret, keychain still runs": ({"release.yml": GOOD_MAC.replace("      - if: steps.gate.outputs.on == 'true'\n        name: keychain", "      - name: keychain")}, 1),
        "mac: step runs on a different gate": ({"release.yml": GOOD_MAC.replace("      - if: steps.gate.outputs.on == 'true'\n        name: keychain", "      - if: steps.gate.outputs.on == 'true' || always()\n        name: keychain")}, 1),
        "mac: no gate step": ({"release.yml": GOOD_MAC.replace("      - id: gate\n", "      - id: other\n")}, 1),
        "mac: gate reads the value": ({"release.yml": GOOD_MAC.replace("HAVE: ${{ secrets.MAC_DEVID_P12_B64 != '' }}", "HAVE: ${{ secrets.MAC_DEVID_P12_B64 }}")}, 1),
        "mac: gate reads another secret": ({"release.yml": GOOD_MAC.replace("        run: echo \"on=$HAVE\"", "          X: ${{ secrets.ASC_KEY_ID }}\n        run: echo \"on=$HAVE\"")}, 1),
        "mac: secret in run": ({"release.yml": GOOD_MAC.replace("run: security import", "run: security import -P ${{ secrets.MAC_DEVID_P12_PASSWORD }}")}, 1),
        "mac: secret in with": ({"release.yml": GOOD_MAC.replace("          name: signed-macos-dmg\n          path", "          x: ${{ secrets.ASC_KEY_P8 }}\n          name: signed-macos-dmg\n          path")}, 1),
        "mac: prints the key": ({"release.yml": GOOD_MAC.replace("          xcrun notarytool submit x.dmg", "          echo \"$ASC_KEY_P8\"\n          xcrun notarytool submit x.dmg")}, 1),
        "mac: keychain kept": ({"release.yml": GOOD_MAC.replace("        if: always() && steps.gate.outputs.on == 'true'\n", "        if: steps.gate.outputs.on == 'true'\n")}, 1),
        "mac: artifact taken as a package": ({"release.yml": GOOD_MAC.replace("name: signed-macos-dmg\n          path: signed", "name: macos-signed\n          path: signed")}, 1),
        "mac: no attestation": ({"release.yml": GOOD_MAC.replace("attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2", "checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1")}, 1),
        "mac: publish doesn't need it": ({"release.yml": GOOD_MAC.replace("needs: [locate, build, verify, smoke, mac-gate, mac-sign, mac-notarize, mac-result]", "needs: [locate, build, verify, smoke]")}, 1),
        "mac: publish stops when mac-sign failed": ({"release.yml": GOOD_MAC.replace("!cancelled() && needs.verify.result == 'success' }}", "!cancelled() && needs.verify.result == 'success' && needs.mac-sign.result != 'failure' }}")}, 1),
        "mac: publish doesn't need the gate": ({"release.yml": GOOD_MAC.replace("smoke, mac-gate, mac-sign, mac-notarize", "smoke, mac-sign, mac-notarize")}, 1),
        "mac: publish isn't cancelled-proof": ({"release.yml": GOOD_MAC.replace("if: ${{ !cancelled() && needs.verify.result == 'success' }}", "if: ${{ needs.verify.result == 'success' }}")}, 1),
        "mac: swap can't fall back": ({"release.yml": GOOD_MAC.replace("        continue-on-error: true\n        run: python3", "        run: python3")}, 1),
        "mac: notarize outside testflight": ({"release.yml": GOOD_MAC.replace("    environment: testflight\n", "    environment: release\n")}, 1),
        "mac: notarize without mac-sign": ({"release.yml": GOOD_MAC.replace("needs: [locate, mac-sign]", "needs: [locate]")}, 1),
        "mac: notarize keeps the key": ({"release.yml": GOOD_MAC.replace('        run: rm -f "$RUNNER_TEMP/AuthKey.p8"', "        run: true")}, 1),
        "mac: notarize on self-hosted": ({"release.yml": GOOD_MAC.replace("    runs-on: macos-15\n    environment: testflight", "    runs-on: ${{ vars.SF_RUNNER_MAC }}\n    environment: testflight")}, 1),
        "mac: notarize reads the certificate": ({"release.yml": GOOD_MAC.replace("      - name: notarize\n        env:\n          ASC_KEY_P8", "      - name: notarize\n        env:\n          P: ${{ secrets.MAC_DEVID_P12_PASSWORD }}\n          ASC_KEY_P8")}, 1),
        "mac: sign reads the notarization key": ({"release.yml": GOOD_MAC.replace("          P12_PASSWORD: ${{ secrets.MAC_DEVID_P12_PASSWORD }}", "          P12_PASSWORD: ${{ secrets.MAC_DEVID_P12_PASSWORD }}\n          ASC_KEY_ID: ${{ secrets.ASC_KEY_ID }}")}, 1),
        "mac: test signs a side branch": ({"release.yml": GOOD_MAC.replace("compare/$br...$sha", "commits/$sha")}, 1),
        "mac: test without dry run allowed": ({"release.yml": GOOD_MAC.replace('[ "$DRY_RUN" = true ] || { echo "::error::mac_sign_test needs dry_run=true"; exit 1; }', 'true')}, 1),
        "mac: test promote_run from a pull request": ({"release.yml": GOOD_MAC.replace('(.event == "push" or .event == "workflow_dispatch")', '.event != "x"')}, 2),
        "mac: test promote_run from a fork": ({"release.yml": GOOD_MAC.replace(' and .head_repository.full_name == "\'"$REPO"\'"', '')}, 1),
        "mac: test promote_run from any branch": ({"release.yml": GOOD_MAC.replace('(.head_branch == "main" or .head_branch == "staging" or (.head_branch | startswith("ci/")))', 'true')}, 3),
        "mac: test skips verify without dry run": ({"release.yml": GOOD_MAC.replace("(inputs.mac_sign_test == true && inputs.dry_run == true)", "inputs.mac_sign_test == true")}, 2),
        "mac: test step without dry run": ({"release.yml": GOOD_MAC.replace("      - if: steps.gate.outputs.on == 'true'\n        name: keychain", "      - if: steps.gate.outputs.on == 'true' && inputs.mac_sign_test != true\n        name: keychain")}, 1),
        "mac: presigned kept 3 days after a test": ({"release.yml": GOOD_MAC.replace("retention-days: ${{ inputs.mac_sign_test == true && 1 || 3 }}", "retention-days: 3")}, 1),
        "mac: signed kept 14 days after a test": ({"release.yml": GOOD_MAC.replace("retention-days: ${{ inputs.mac_sign_test == true && 1 || 14 }}", "retention-days: 14")}, 1),
        "mac: no result job": ({"release.yml": GOOD_MAC.replace("  mac-result:\n", "  mac-resultx:\n")}, 1),
        "mac: publish doesn't need the result": ({"release.yml": GOOD_MAC.replace("mac-notarize, mac-result]", "mac-notarize]")}, 1),
        "mac: swap without the gate": ({"release.yml": GOOD_MAC.replace("      - name: Swap in the signed .dmg\n        if: needs.mac-notarize.outputs.signed == 'true'\n", "      - name: Swap in the signed .dmg\n")}, 1),
        "mac: swap after the checksums": ({"release.yml": GOOD_MAC.replace("      - if: needs.mac-notarize.outputs.signed == 'true'\n        uses: actions/download-artifact@9000827ccba6bdab643e8b6fd33ac0654aef8333 # v8.0.2\n        with:\n          name: signed-macos-dmg\n      - name: Swap in the signed .dmg\n        if: needs.mac-sign.outputs.signed == 'true'\n        run: python3 tools/release/verify_staged.py dist sums --replace-dmg signed/x.dmg\n", "").replace("      - env:\n          UPDATE_SIGNING_KEY", "      - name: Swap in the signed .dmg\n        if: needs.mac-sign.outputs.signed == 'true'\n        run: python3 tools/release/verify_staged.py dist sums --replace-dmg signed/x.dmg\n      - env:\n          UPDATE_SIGNING_KEY")}, 1),
        "mac: publish can't read attestations": ({"release.yml": GOOD_MAC.replace("      attestations: read\n", "")}, 1),
        "android good": ({"release.yml": GOOD, "android.yml": ANDROID}, 0),
        "android no environment": ({"release.yml": GOOD, "android.yml": ANDROID.replace("    environment: android-release\n", "")}, 1),
        "android other environment": ({"release.yml": GOOD, "android.yml": ANDROID.replace("environment: android-release", "environment: release")}, 1),
        "android no tag if": ({"release.yml": GOOD, "android.yml": ANDROID.replace(
            "    if: startsWith(github.ref, 'refs/tags/v') && github.event_name != 'pull_request'\n", "")}, 1),
        "android on pull requests": ({"release.yml": GOOD, "android.yml": ANDROID.replace("on:\n  push:", "on:\n  pull_request:\n  push:")}, 1),
        "android on pull_request_target": ({"release.yml": GOOD, "android.yml": ANDROID.replace("on:\n  push:", "on:\n  pull_request_target:\n  push:")}, 1),
        "android key in another job": ({"release.yml": GOOD, "android.yml": ANDROID.replace(
            "  apk:\n    runs-on: ubuntu-24.04\n", "  apk:\n    runs-on: ubuntu-24.04\n    env:\n      K: ${{ secrets.ANDROID_KEY_PASSWORD }}\n")}, 1),
        "android key in another workflow": ({"release.yml": GOOD, "android.yml": ANDROID,
                                             "x.yml": "jobs:\n  a:\n    env:\n      K: ${{ secrets.ANDROID_KEY_PASSWORD }}\n"}, 1),
        "android password on the command line": ({"release.yml": GOOD, "android.yml": ANDROID.replace(
            "--ks-pass env:ANDROID_KEY_PASSWORD", "--ks-pass pass:$ANDROID_KEY_PASSWORD")}, 1),
        "android set -x": ({"release.yml": GOOD, "android.yml": ANDROID.replace("          umask 077\n", "          set -euxo pipefail\n          umask 077\n")}, 1),
        "android prints the password": ({"release.yml": GOOD, "android.yml": ANDROID.replace(
            "          umask 077\n", "          umask 077\n          echo $ANDROID_KEY_PASSWORD\n")}, 1),
        "android keystore kept": ({"release.yml": GOOD, "android.yml": ANDROID.replace("        if: always()\n", "")}, 1),
        "android no certificate check": ({"release.yml": GOOD, "android.yml": ANDROID.replace("scripts/android-verify.sh", "ls")}, 1),
        "android no umask": ({"release.yml": GOOD, "android.yml": ANDROID.replace("          umask 077\n", "")}, 1),
        "android job can write": ({"release.yml": GOOD, "android.yml": ANDROID.replace(
            "    environment: android-release\n", "    environment: android-release\n    permissions:\n      contents: write\n")}, 1),
        "android no skipped assertion": ({"release.yml": GOOD, "android.yml": ANDROID.replace("= skipped", "= x")}, 1),
        "android unpinned": ({"release.yml": GOOD, "android.yml": ANDROID.replace("@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1", "@v7")}, 1),
        "play good": ({"release.yml": GOOD, "play.yml": PLAY}, 0),
        "play no environment": ({"release.yml": GOOD, "play.yml": PLAY.replace("    environment: play\n", "")}, 1),
        "play other environment": ({"release.yml": GOOD, "play.yml": PLAY.replace("environment: play", "environment: release")}, 1),
        "play no tag if": ({"release.yml": GOOD, "play.yml": PLAY.replace("startsWith(github.ref, 'refs/tags/v')", "true")}, 1),
        "play on push": ({"release.yml": GOOD, "play.yml": PLAY.replace("on:\n  workflow_dispatch:", "on:\n  push:\n  workflow_dispatch:")}, 1),
        "play on pull requests": ({"release.yml": GOOD, "play.yml": PLAY.replace("on:\n  workflow_dispatch:", "on:\n  pull_request:\n  workflow_dispatch:")}, 1),
        "play key in the build job": ({"release.yml": GOOD, "play.yml": PLAY.replace(
            "  build:\n    needs: guard\n", "  build:\n    needs: guard\n    env:\n      K: ${{ secrets.ANDROID_UPLOAD_KEY_PASSWORD }}\n")}, 1),
        "play key in another workflow": ({"release.yml": GOOD, "play.yml": PLAY,
                                          "x.yml": "jobs:\n  a:\n    env:\n      K: ${{ secrets.ANDROID_UPLOAD_KEYSTORE_B64 }}\n"}, 1),
        "play auth in another workflow": ({"release.yml": GOOD, "play.yml": PLAY, "x.yml": "jobs:\n  a:\n    steps:\n      - uses: google-github-actions/auth@7c6bc770dae815cd3e89ee6cdf493a5fab2cc093 # v3.0.0\n"}, 1),
        "play id-token in the build job": ({"release.yml": GOOD, "play.yml": PLAY.replace(
            "  build:\n    needs: guard\n", "  build:\n    needs: guard\n    permissions:\n      id-token: write\n")}, 1),
        "play job can write": ({"release.yml": GOOD, "play.yml": PLAY.replace("      contents: read\n      id-token", "      contents: write\n      id-token")}, 1),
        "play without id-token": ({"release.yml": GOOD, "play.yml": PLAY.replace("      id-token: write\n", "")}, 1),
        "play extra permission": ({"release.yml": GOOD, "play.yml": PLAY.replace("      id-token: write\n", "      id-token: write\n      actions: read\n")}, 1),
        "play password on the command line": ({"release.yml": GOOD, "play.yml": PLAY.replace("-storepass:env ANDROID_UPLOAD_KEYSTORE_PASSWORD", "-storepass $ANDROID_UPLOAD_KEYSTORE_PASSWORD")}, 1),
        "play set -x": ({"release.yml": GOOD, "play.yml": PLAY.replace("          umask 077\n", "          set -euxo pipefail\n          umask 077\n")}, 1),
        "play prints a password": ({"release.yml": GOOD, "play.yml": PLAY.replace("          umask 077\n", "          umask 077\n          echo $ANDROID_UPLOAD_KEY_PASSWORD\n")}, 1),
        "play keystore kept": ({"release.yml": GOOD, "play.yml": PLAY.replace("        if: always()\n", "")}, 1),
        "play no commit-hold check": ({"release.yml": GOOD, "play.yml": PLAY.replace("check_play_commit", "ls")}, 1),
        "play no certificate check": ({"release.yml": GOOD, "play.yml": PLAY.replace("android-play-verify.sh", "ls")}, 1),
        "play no umask": ({"release.yml": GOOD, "play.yml": PLAY.replace("          umask 077\n", "")}, 1),
        "play without the guard": ({"release.yml": GOOD, "play.yml": PLAY.replace("needs: [guard, build]", "needs: [build]")}, 1),
        "play input in a script": ({"release.yml": GOOD, "play.yml": PLAY.replace('python3 scripts/android-play-upload.py "$TRACK"', 'python3 scripts/android-play-upload.py ${{ inputs.track }}')}, 1),
        "play key in a step that does not sign": ({"release.yml": GOOD, "play.yml": PLAY.replace(
            "      - name: Play\n        env:\n", "      - name: Play\n        env:\n          K: ${{ secrets.ANDROID_UPLOAD_KEY_PASSWORD }}\n")}, 1),
        "play placeholder provider": ({"release.yml": GOOD, "play.yml": PLAY.replace("projects/123456789012", "projects/PROJECT_NUMBER")}, 1),
        "play placeholder account": ({"release.yml": GOOD, "play.yml": PLAY.replace("play-publisher@sculptforge-store-publish", "SERVICE-ACCOUNT@PROJECT")}, 1),
        "play notes not generated": ({"release.yml": GOOD, "play.yml": PLAY.replace("fastlane_changelog.py", "x.py")}, 1),
        "play notes generated with the key": ({"release.yml": GOOD, "play.yml": PLAY.replace(
            "        run: python3 scripts/android-play-upload.py", "        run: python3 -I tools/android/fastlane_changelog.py 1.2.3 && python3 scripts/android-play-upload.py")}, 1),
        "play notes not isolated": ({"release.yml": GOOD, "play.yml": PLAY.replace("python3 -I tools/android/fastlane_changelog.py 1.2.3\n", "python3 tools/android/fastlane_changelog.py 1.2.3\n")}, 1),
        "play live code typed": ({"release.yml": GOOD, "play.yml": PLAY_LIVE}, 0),
        "play live code fixed in the script": ({"release.yml": GOOD, "play.yml": PLAY_LIVE.replace('--live-code "$LIVE_CODE"', "--live-code 16021")}, 1),
        "play live code fixed in the env": ({"release.yml": GOOD, "play.yml": PLAY_LIVE.replace("${{ inputs.live_code }}", "16021")}, 1),
        "play live code with a default": ({"release.yml": GOOD, "play.yml": PLAY_LIVE.replace("default: ''", "default: '16021'")}, 1),
        "play live code without its input": ({"release.yml": GOOD, "play.yml": PLAY_LIVE.replace("      live_code:\n        type: string\n        default: ''\n", "")}, 1),
        "play unpinned": ({"release.yml": GOOD, "play.yml": PLAY.replace("@7c6bc770dae815cd3e89ee6cdf493a5fab2cc093 # v3.0.0", "@v3")}, 1),
        "android verify_tag good": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC}, 0),
        "android verify_tag group omits it": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC.replace(
            "-${{ inputs.verify_tag || 'build' }}", "")}, 1),
        "android verify_tag can cancel": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC.replace(
            "!inputs.verify_tag && ", "")}, 1),
        "android verify_tag no concurrency": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1)}, 1),
        "android verify_tag always cancels": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC.replace(
            "${{ !inputs.verify_tag && !startsWith(github.ref, 'refs/tags/v') }}", "true")}, 1),
        "t0 good": ({"release.yml": GOOD, "t0.yml": T0}, 0),
        "t0 without t0/full": ({"release.yml": GOOD, "t0.yml": T0.replace("'t0/**']", "'t0/**', '!t0/full/**'] # why")}, 0),
        "t0 with another branch": ({"release.yml": GOOD, "t0.yml": T0.replace("'t0/**']", "'t0/**', 'x/**']")}, 1),
        "t0 on all branches": ({"release.yml": GOOD, "t0.yml": T0.replace("[main, 't0/**']", "['**']")}, 1),
        "t0 dispatch": ({"release.yml": GOOD, "t0.yml": T0.replace("permissions:", "  workflow_dispatch:\npermissions:")}, 1),
        "t0 write": ({"release.yml": GOOD, "t0.yml": T0.replace("contents: read", "contents: write")}, 1),
        "t0 secret": ({"release.yml": GOOD, "t0.yml": T0 + "        env: { K: '${{ secrets.X }}' }\n"}, 1),
        "t0 unpinned": ({"release.yml": GOOD, "t0.yml": T0.replace("@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1", "@v7")}, 1),
        "t0 cache save": ({"release.yml": GOOD, "t0.yml": T0.replace("cache/restore@", "cache/save@")}, 1),
        "t0 cache save any ref": ({"release.yml": GOOD, "t0.yml": T0.replace("      - if: github.ref == 'refs/heads/main'\n        uses", "      - uses")}, 1),
        "t0 release cache save": ({"release.yml": GOOD, "t0.yml": T0 + "      - if: ${{ !cancelled() && startsWith(github.ref, 'refs/heads/t0/release/') }}\n        uses: actions/cache/save@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0\n"}, 0),
        "t0 cache save main or any": ({"release.yml": GOOD, "t0.yml": T0 + "      - if: github.ref == 'refs/heads/main' || true\n        uses: actions/cache/save@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0\n"}, 1),
        "t0 cache save release or any": ({"release.yml": GOOD, "t0.yml": T0 + "      - if: startsWith(github.ref, 'refs/heads/t0/release/') || github.ref != 'x'\n        uses: actions/cache/save@caa296126883cff596d87d8935842f9db880ef25 # v5.1.0\n"}, 1),
        "t0 can go red": ({"release.yml": GOOD, "t0.yml": T0.replace("    continue-on-error: true\n", "")}, 1),
        "t0 set -x": ({"release.yml": GOOD, "t0.yml": T0.replace("run: bash", "run: set -x; bash")}, 1),
        "t0 other on all branches": ({"release.yml": GOOD, "t0.yml": T0, "a.yml": "on:\n  push:\n    paths: [x]\njobs:\n  a:\n"}, 1),
        "t0 other ignores t0": ({"release.yml": GOOD, "t0.yml": T0,
                                 "a.yml": "on:\n  push:\n    branches-ignore: ['t0/**']\n    paths: [x]\njobs:\n  a:\n"}, 0),
        "signing good": ({"release.yml": GOOD, "packages.yml": SIGNED}, 0),
        "signing call passes token": ({"release.yml": GOOD + RELEASE_CALL, "packages.yml": SIGNED}, 0),
        "signing release reads token in a step": ({"release.yml": GOOD + RELEASE_CALL.replace(
            "    uses: ./.github/workflows/packages.yml\n    secrets:\n      SIGNPATH_API_TOKEN: ${{ secrets.SIGNPATH_API_TOKEN }}\n",
            "    steps:\n      - env:\n          T: ${{ secrets.SIGNPATH_API_TOKEN }}\n        run: echo\n"), "packages.yml": SIGNED}, 1),
        "signing other workflow reads token": ({"release.yml": GOOD, "packages.yml": SIGNED,
                                                "x.yml": "jobs:\n  a:\n    env:\n      T: ${{ secrets.SIGNPATH_API_TOKEN }}\n"}, 1),
        "signing unpinned": ({"release.yml": GOOD, "packages.yml": SIGNED.replace("@f6d04783b4569d051e0c80105fe66e82819d0092 # v3.0", "@v3")}, 1),
        "signing step not gated": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "name: Signing - SignPath signs the binaries\n        " + SIGN_IF, "name: Signing - SignPath signs the binaries")}, 1),
        "signing token to env": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "          github-artifact-id:", "          x: ${{ secrets.SIGNPATH_API_TOKEN }}\n          github-artifact-id:")}, 1),
        "signing token to another action": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            SP_USES, "actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1")}, 1),
        "signing not verified": ({"release.yml": GOOD, "packages.yml": SIGNED.replace("verify_signed.ps1", "x.ps1")}, 1),
        "signing no summary": ({"release.yml": GOOD, "packages.yml": SIGNED.replace("title=Windows signing", "title=x")}, 1),
        "signing also on other refs": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "startsWith(github.ref, 'refs/tags/v')", "startsWith(github.ref, 'refs/tags/v') || github.event_name == 'pull_request'")}, 1),
        "signing test policy on every event": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "      SIGN: ${{", "      SIGN_POLICY: ${{ vars.SIGNPATH_TEST_POLICY_SLUG || 'test-signing' }}\n      SIGN: ${{")}, 1),
        "signing test via dispatch": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "      SIGN: ${{ vars.SIGNING == 'signpath'", "      SIGN_POLICY: ${{ (github.event_name == 'workflow_dispatch' && inputs.sign_test == true) && 'test-signing' || 'x' }}\n      SIGN: ${{ (github.event_name == 'workflow_dispatch' && inputs.sign_test == true) || vars.SIGNING == 'signpath'")}, 0),
        "signing without the variable": ({"release.yml": GOOD, "packages.yml": SIGNED.replace("vars.SIGNING == 'signpath' && ", "")}, 1),
        "signing on pull requests": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "    branches: [main, staging]\n", "    branches: [main, staging]\n  pull_request:\n")}, 1),
        "signing on main": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "(github.ref == 'refs/heads/staging'", "(github.ref == 'refs/heads/main' || github.ref == 'refs/heads/staging'")}, 1),
        "signing request may time out": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "      - name: Signing - SignPath signs the binaries\n        {SIGN_IF}\n".format(SIGN_IF=SIGN_IF),
            "      - name: Signing - SignPath signs the binaries\n        {SIGN_IF}\n        id: sb\n        continue-on-error: ${{{{ env.SIGN_TEST != 'true' }}}} # x\n".format(SIGN_IF=SIGN_IF))
            .replace("      - {SIGN_IF}\n        run: ./tools".format(SIGN_IF=SIGN_IF), "      - {SIGN_IF} && steps.sb.outcome == 'success'\n        run: ./tools".format(SIGN_IF=SIGN_IF))}, 0),
        "signing test request may time out": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "      - name: Signing - SignPath signs the binaries\n        {SIGN_IF}\n".format(SIGN_IF=SIGN_IF),
            "      - name: Signing - SignPath signs the binaries\n        {SIGN_IF}\n        continue-on-error: true\n".format(SIGN_IF=SIGN_IF))}, 1),
        "signing verify may fail": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "      - {SIGN_IF}\n        run: ./tools".format(SIGN_IF=SIGN_IF), "      - {SIGN_IF}\n        continue-on-error: ${{{{ env.SIGN_TEST != 'true' }}}}\n        run: ./tools".format(SIGN_IF=SIGN_IF))}, 1),
        "signing gate widened": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "      - name: Signing - SignPath signs the binaries\n        {SIGN_IF}\n".format(SIGN_IF=SIGN_IF),
            "      - name: Signing - SignPath signs the binaries\n        {SIGN_IF} || github.event_name == 'push'\n".format(SIGN_IF=SIGN_IF))}, 1),
        "signing in another job": ({"release.yml": GOOD, "packages.yml": SIGNED.replace("  windows:\n", "  winx:\n")}, 1),
        "signing job can go red-less": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "  windows:\n", "  windows:\n    continue-on-error: true\n")}, 1),
        "signing intermediate named windows": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "signing-binaries-unsigned", "windows-unsigned")}, 1),
        "signing intermediate attested nowhere": ({"release.yml": GOOD, "packages.yml": SIGNED.replace(
            "signing-binaries-unsigned", "binaries-unsigned")}, 1),
        "wheels check may fail alone": ({"release.yml": GOOD.replace(
            "      - run: python3 tools/release/verify_staged.py dist sums\n",
            "      - run: python3 tools/release/verify_staged.py dist sums\n      - id: wheels\n        continue-on-error: true\n"
            "        run: python3 tools/release/verify_staged.py wheels s\n", 1)}, 0),
        "wheels check holds the app": ({"release.yml": GOOD.replace(
            "      - run: python3 tools/release/verify_staged.py dist sums\n",
            "      - run: python3 tools/release/verify_staged.py dist sums\n      - id: wheels\n"
            "        run: python3 tools/release/verify_staged.py wheels s\n", 1)}, 1),
        "pypi good": ({"release.yml": GOOD + PYPI}, 0),
        "pypi without verify": ({"release.yml": GOOD + PYPI.replace("verify_staged.py", "x.py")}, 1),
        "pypi with a token": ({"release.yml": GOOD + PYPI.replace("packages-dir: dist", "password: ${{ secrets.PYPI_TOKEN }}")}, 1),
        "pypi outside its environment": ({"release.yml": GOOD + PYPI.replace("    environment: pypi\n", "")}, 1),
        "pr reads a secret": ({"release.yml": GOOD, "x.yml": "on:\n  pull_request:\njobs:\n  a:\n    env:\n      T: ${{ secrets.X }}\n"}, 1),
        "pr can write": ({"release.yml": GOOD, "x.yml": "on:\n  pull_request:\njobs:\n  a:\n    permissions:\n      contents: write\n"}, 1),
        "pr read-only ok": ({"release.yml": GOOD, "x.yml": "on:\n  pull_request:\npermissions:\n  contents: read\njobs:\n  a:\n    env:\n      T: ${{ secrets.GITHUB_TOKEN }}\n"}, 0),
        "push may write": ({"release.yml": GOOD, "x.yml": "on:\n  push:\njobs:\n  a:\n    permissions:\n      contents: write\n"}, 0),
        "workflow_run unguarded": ({"release.yml": GOOD, "x.yml": "on:\n  workflow_run:\n    workflows: [CI]\njobs:\n  a:\n    env:\n      B: ${{ github.event.workflow_run.head_branch }}\n"}, 1),
        "workflow_run guarded": ({"release.yml": GOOD, "x.yml": "on:\n  workflow_run:\n    workflows: [CI]\njobs:\n  a:\n    if: github.event.workflow_run.head_repository.full_name == github.repository\n    env:\n      B: ${{ github.event.workflow_run.head_branch }}\n"}, 0),
        "action unpinned": ({"release.yml": GOOD, "x.yml": "on:\n  push:\njobs:\n  a:\n    steps:\n      - uses: actions/checkout@v7\n"}, 1),
        "env reader ok": ({"release.yml": GOOD, "x.yml": f"jobs:\n  a:\n    environment: other-env\n    env:\n      T: ${{{{ {TOKEN} }}}}\n"}, 0),
        "nightly good": ({"release.yml": GOOD, "nightly.yml": NIGHTLY, "ci-status.yml": CI_STATUS}, 0),
        "nightly: speed checks print": ({"release.yml": GOOD, "nightly.yml": NIGHTLY + TIMING_STEP, "ci-status.yml": CI_STATUS}, 0),
        "speed checks off in ci.yml's kind of file": ({"release.yml": GOOD, "x.yml": NIGHTLY + TIMING_STEP}, 1),
        "speed checks off for a whole job": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("    steps:\n", "    env: { SF_TIMING_STRICT: '0' }\n    steps:\n"), "ci-status.yml": CI_STATUS}, 1),
        "speed checks off in another step": ({"release.yml": GOOD, "nightly.yml": NIGHTLY + TIMING_STEP.replace("Test", "Build"), "ci-status.yml": CI_STATUS}, 1),
        "speed checks with another value": ({"release.yml": GOOD, "nightly.yml": NIGHTLY + TIMING_STEP.replace("'0'", "'no'"), "ci-status.yml": CI_STATUS}, 1),
        "nightly on pushes": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("  workflow_dispatch:\n", "  workflow_dispatch:\n  push:\n    branches: [main]\n")}, 1),
        "nightly on pull requests": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("  workflow_dispatch:\n", "  pull_request:\n")}, 1),
        "nightly without its schedule": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("  schedule:\n    - cron: '17 9 * * *'\n", "")}, 1),
        "nightly secret": ({"release.yml": GOOD, "nightly.yml": NIGHTLY + "        env: { K: '${{ secrets.X }}' }\n"}, 1),
        "nightly write": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("contents: read", "contents: write")}, 1),
        "nightly no cap": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("    timeout-minutes: 30\n", "")}, 1),
        "nightly cap too long": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("timeout-minutes: 30", "timeout-minutes: 120")}, 1),
        "nightly cap an expression": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("timeout-minutes: 30", "timeout-minutes: ${{ inputs.t }}")}, 1),
        "nightly saves a cache from any branch": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("        if: github.ref == 'refs/heads/main'\n", "")}, 1),
        "nightly saves a cache from more than main": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace(
            "if: github.ref == 'refs/heads/main'", "if: github.ref == 'refs/heads/main' || github.event_name == 'workflow_dispatch'")}, 1),
        "nightly cache restore and save": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("cache/restore@", "cache@")}, 1),
        "nightly set -x": ({"release.yml": GOOD, "nightly.yml": NIGHTLY.replace("run: build/", "run: set -x; build/")}, 1),
        "nightly not recorded": ({"release.yml": GOOD, "nightly.yml": NIGHTLY, "ci-status.yml": CI_STATUS.replace(", Nightly", "")}, 1),
        "ios good": ({"release.yml": GOOD, "ios.yml": IOS}, 0),
        "ios: no tag push": ({"release.yml": GOOD, "ios.yml": IOS.replace("    tags: ['v*']\n", "")}, 1),
        "ios: no paths filter": ({"release.yml": GOOD, "ios.yml": IOS.replace("    paths:\n      - 'packaging/ios/**'\n      - 'CMakeLists.txt'\n", "")}, 1),
        "ios: the website starts it": ({"release.yml": GOOD, "ios.yml": IOS.replace("      - 'CMakeLists.txt'\n", "      - 'website/**'\n")}, 1),
        "ios: README starts it": ({"release.yml": GOOD, "ios.yml": IOS.replace("      - 'CMakeLists.txt'\n", "      - 'README.md'\n")}, 1),
        "ios: paths-ignore": ({"release.yml": GOOD, "ios.yml": IOS.replace("    paths:\n", "    paths-ignore:\n      - 'website/**'\n    paths:\n")}, 1),
        "ios: a superseded push is not cancelled": ({"release.yml": GOOD, "ios.yml": IOS.replace("cancel-in-progress: ${{ github.event_name != 'workflow_dispatch' }}", "cancel-in-progress: false")}, 1),
        "ios: the bump commit runs": ({"release.yml": GOOD, "ios.yml": IOS.replace(IOS_SKIP, "", 1)}, 1),
        "ios push cancels dispatch": ({"release.yml": GOOD, "ios.yml": IOS.replace("${{ github.event_name != 'workflow_dispatch' }}", "true")}, 1),
        "ios cancel ignores event": ({"release.yml": GOOD, "ios.yml": IOS.replace("${{ github.event_name != 'workflow_dispatch' }}", "${{ github.ref != 'refs/heads/main' }}")}, 1),
        "ios shared group": ({"release.yml": GOOD, "ios.yml": IOS.replace("ios-${{ github.event_name }}-${{ github.ref }}-${{ github.event_name == 'workflow_dispatch' && inputs.testflight && 'tf' || 'ci' }}", "ios-${{ github.ref }}-${{ inputs.testflight }}")}, 1),
        "ios waiting testflight holds the shared group": ({"release.yml": GOOD, "ios.yml": IOS.replace("-${{ github.event_name == 'workflow_dispatch' && inputs.testflight && 'tf' || 'ci' }}", "")}, 1),
        "ios dispatch never cancels": ({"release.yml": GOOD, "ios.yml": IOS.replace("${{ github.event_name != 'workflow_dispatch' }}", "false")}, 1),  # (no cancel at all is safe for dispatches but holds three macOS runners for a superseded push: ios_runs)
        "ios job env reads runner": ({"release.yml": GOOD, "ios.yml": IOS.replace("    environment: testflight\n", "    environment: testflight\n    env:\n      K: ${{ runner.temp }}/k\n")}, 1),
        "ios on pull requests": ({"release.yml": GOOD, "ios.yml": IOS.replace("  push:\n", "  pull_request:\n")}, 1),
        "ios outside its environment": ({"release.yml": GOOD, "ios.yml": IOS.replace("    environment: testflight\n", "")}, 1),
        "ios not limited to main": ({"release.yml": GOOD, "ios.yml": IOS.replace(" && github.ref == 'refs/heads/main'", "")}, 1),
        "ios set -x": ({"release.yml": GOOD, "ios.yml": IOS.replace("scripts/ios-testflight.sh --build 1", "set -x; scripts/ios-testflight.sh --build 1")}, 1),
        "ios no keychain cleanup": ({"release.yml": GOOD, "ios.yml": IOS.replace("delete-keychain", "true")}, 1),
        "ios no pipefail shell": ({"release.yml": GOOD, "ios.yml": IOS.replace("        shell: bash\n", "")}, 1),
        "ios no --check": ({"release.yml": GOOD, "ios.yml": IOS.replace("--check", "--build 0")}, 1),
        "ios secret in another job": ({"release.yml": GOOD, "ios.yml": IOS.replace("    steps: []\n  testflight", "    env:\n      K: ${{ secrets.ASC_KEY_ID }}\n    steps: []\n  testflight")}, 1),
        "ios secret in another workflow": ({"release.yml": GOOD, "ios.yml": IOS, "x.yml": "jobs:\n  a:\n    env:\n      K: ${{ secrets.DIST_CERT_PASSWORD }}\n"}, 1),
        "ci build capped": ({"release.yml": GOOD, "ci.yml": CI_BUILD}, 0),
        "ci build uncapped": ({"release.yml": GOOD, "ci.yml": CI_BUILD.replace("    timeout-minutes: 45\n", "")}, 1),
        "ci build cap too long": ({"release.yml": GOOD, "ci.yml": CI_BUILD.replace("timeout-minutes: 45", "timeout-minutes: 90")}, 1),
        "ci remeasure step": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE}, 0),
        "ci remeasure none": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.split("      - name: Test budget")[0].replace("timeout-minutes: 75", "timeout-minutes: 60")}, 1),
        "ci remeasure cap still 60 + its minutes": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("timeout-minutes: 75", "timeout-minutes: 76")}, 1),
        "ci remeasure uncapped step": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("        timeout-minutes: 15\n", "").replace("timeout-minutes: 75", "timeout-minutes: 60")}, 1),
        "ci remeasure long step": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("timeout-minutes: 15", "timeout-minutes: 30")}, 1),
        "ci remeasure no time limit": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace(" --time-limit 840", "")}, 1),
        "ci remeasure skipped on red": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("!cancelled() && ", "")}, 1),
        "ci remeasure can't fail": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("--time-limit 840", "--time-limit 840 || true")}, 1),
        "ci remeasure only on green": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("!cancelled() && ", "!cancelled() && success() && ")}, 1),
        "ci remeasure never asks about a test step": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("steps.t.outcome", "steps.u.outcome")}, 1),
        "ci remeasure in another job": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("  build:", "  other:")}, 0),
        "ci remeasure lists and nobody judges": ({"release.yml": GOOD, "x.yml": CI_REMEASURE.split("      - name: Test budget")[0]}, 1),
        "ci remeasure misses a list": ({"release.yml": GOOD, "ci.yml": CI_REMEASURE.replace("--remeasure build/r.json", "--remeasure build/x.json")}, 1),
        "ci t0 reuse good": ({"release.yml": GOOD, "ci.yml": CI_T0}, 0),
        "ci t0 reuse on pushes": ({"release.yml": GOOD, "ci.yml": CI_T0.replace("github.event_name == 'workflow_dispatch' && ", "")}, 1),
        "ci t0 reuse not full only": ({"release.yml": GOOD, "ci.yml": CI_T0.replace(" && inputs.full == true", "")}, 1),
        "ci t0 reuse or": ({"release.yml": GOOD, "ci.yml": CI_T0.replace("inputs.full == true &&", "inputs.full == true || github.event_name == 'pull_request' &&")}, 1),
        "ci t0 reuse no condition": ({"release.yml": GOOD, "ci.yml": CI_T0.replace("        if: github.event_name == 'workflow_dispatch' && inputs.full == true && steps.diff.outputs.code == 'true'\n", "")}, 1),
        "ci t0 reuse continue-on-error": ({"release.yml": GOOD, "ci.yml": CI_T0.replace("        run: python3 -I tools/ci/t0_reuse.py", "        continue-on-error: true\n        run: python3 -I tools/ci/t0_reuse.py")}, 1),
        "ci t0 reuse static matrix": ({"release.yml": GOOD, "ci.yml": CI_T0.replace("matrix: ${{ fromJSON(needs.changes.outputs.matrix) }}", "matrix:\n        include: []")}, 1),
        "ci t0 reuse lost windows": ({"release.yml": GOOD, "ci.yml": CI_T0.replace('"key":"windows"', '"key":"win"')}, 1),
        "ci t0 reuse lost x86": ({"release.yml": GOOD, "ci.yml": CI_T0.replace('"key":"linux-x86_64"', '"key":"x"')}, 1),
        "ci t0 reuse secret": ({"release.yml": GOOD, "ci.yml": CI_T0.replace("        run: python3", "        env: { K: '${{ secrets.X }}' }\n        run: python3")}, 1),
        "ci t0 reuse twice": ({"release.yml": GOOD, "ci.yml": CI_T0.replace("  build:", "      - run: python3 tools/ci/t0_reuse.py\n  build:")}, 1),
    }
    ALLOW = "# live setting\npypa/cibuildwheel@*\nsignpath/github-action-submit-signing-request@*\n"
    PEND = ALLOW + "pending-owner: google-github-actions/auth@" + "7c6bc770dae815cd3e89ee6cdf493a5fab2cc093\n"
    A40 = "7c6bc770dae815cd3e89ee6cdf493a5fab2cc093"

    def wf(*uses):
        return {"x.yml": "jobs:\n  a:\n    steps:\n" + "".join(f"      - uses: {u}\n" for u in uses)}

    allow_cases = {
        "third party unpinned": (wf("pypa/cibuildwheel@v2"), ALLOW, 1, 0),
        "third party unlisted": (wf("evil/thing@" + A40), ALLOW, 1, 0),
        "third party listed and pinned": (wf("pypa/cibuildwheel@" + A40), ALLOW, 0, 0),
        "local ok": (wf("./.github/workflows/packages.yml"), ALLOW, 0, 0),
        "github owned pinned": (wf("actions/cache/save@" + A40, "github/codeql-action/init@" + A40), ALLOW, 0, 0),
        "exact sha allowed": (wf("google-github-actions/auth@" + A40), ALLOW + "google-github-actions/auth@" + A40 + "\n", 0, 0),
        "exact sha bumped": (wf("google-github-actions/auth@" + "0" * 40), ALLOW + "google-github-actions/auth@" + A40 + "\n", 1, 0),
        "pending owner warns": (wf("google-github-actions/auth@" + A40), PEND, 0, 1),
        "pending owner other sha": (wf("google-github-actions/auth@" + "0" * 40), PEND, 1, 0),
        "pending owner other action": (wf("google-github-actions/setup-gcloud@" + A40), PEND, 1, 0),
        "unlisted without pending": (wf("google-github-actions/auth@" + A40), ALLOW, 1, 0),
        "docker unlisted": (wf("docker://alpine:3"), ALLOW, 1, 0),
        "composite unpinned": ({".github/actions/a/action.yml": "runs:\n  steps:\n    - uses: actions/checkout@v4\n"}, ALLOW, 1, 0),
        "composite third party": ({".github/actions/a/action.yml": "runs:\n  steps:\n    - uses: evil/thing@" + A40 + "\n"}, ALLOW, 1, 0),
    }
    doc_good = "condition: assertion.environment == 'play' && assertion.repository_id == '1' && assertion.repository_owner_id == '2'"
    doc_cases = {
        "wif doc good": (doc_good, 0),
        "wif doc no environment": (doc_good.replace("assertion.environment", "x"), 1),
        "wif doc no repository id": (doc_good.replace("assertion.repository_id", "x"), 1),
        "wif doc no owner id": (doc_good.replace("assertion.repository_owner_id", "x"), 1),
        "wif doc old sub": (doc_good + " or assertion.sub == 'repo:islandmed/SculptForge:environment:play'", 1),
        "wif doc immutable sub": (doc_good + " or assertion.sub == 'repo:islandmed@1/SculptForge@2:environment:play'", 0),
    }
    commit_good = ('        q = "changesInReviewBehavior=ERROR_IF_IN_REVIEW&changesNotSentForReview=true"\n'
                   '        call("POST", f"{self.api}/edits/{self.id}:commit?{q}", t, b"")\n')
    fallback = ('        def commit_unheld(self):\n'
                '            q_unheld = "changesInReviewBehavior=ERROR_IF_IN_REVIEW"\n'
                '            call("POST", f"{self.api}/edits/{self.id}:commit?{q_unheld}", t, b"")\n'
                'def require_send_all(a):\n'
                '    if a.send_all != SEND_ALL:\n'
                '        raise Fail("x")\n'
                'def guard_other_tracks(e, code, live_code):\n'
                '    pass\n'
                '    p.add_argument("--send-all", default="", help="x")\n'
                '    p.add_argument("--live-code", default="", help="x")\n'
                '        except AutoSend:\n'
                '            if a.mode == "internal":\n'
                '                require_send_all(a)\n'
                '                guard_other_tracks(e, got, a.live_code)\n'
                '                e.commit_unheld()\n')
    commit_cases = {
        "commit good": (commit_good, 0),
        "commit no param": (commit_good.replace("changesInReviewBehavior=ERROR_IF_IN_REVIEW", "x=1"), 1),
        "commit no hold": (commit_good.replace("&changesNotSentForReview=true", ""), 1),
        "commit hold conditional": (commit_good.replace('true"', 'true" if x else ""').replace("ERROR_IF_IN_REVIEW&changes", "ERROR_IF_IN_REVIEW\" + (\"&changes"), 1),
        "commit hold false": (commit_good.replace("true", "false"), 1),
        "commit bare url": (commit_good.replace("?{q}", ""), 1),
        "commit second call": (commit_good + '        call("POST", f"{a}:commit", t)\n', 1),
        "commit fallback good": (commit_good + fallback, 0),
        "commit fallback no guard": (commit_good + fallback.replace("                guard_other_tracks(e, got, a.live_code)\n", ""), 1),
        "commit fallback live code fixed": (commit_good + fallback.replace("got, a.live_code)", 'got, "16021")'), 1),
        "commit fallback live code by default": (commit_good + fallback.replace('"--live-code", default=""', '"--live-code", default="16021"'), 1),
        "commit fallback live code set in the code": (commit_good + fallback.replace("                require_send_all(a)\n", '                a.live_code = "16021"\n                require_send_all(a)\n'), 1),
        "commit fallback nobody typed it": (commit_good + fallback.replace("                require_send_all(a)\n", ""), 1),
        "commit fallback typed by default": (commit_good + fallback.replace('"--send-all", default=""', '"--send-all", default=SEND_ALL'), 1),
        "commit fallback words not compared": (commit_good + fallback.replace("if a.send_all != SEND_ALL:", "if False:"), 1),
        "commit fallback in production": (commit_good + fallback.replace('"internal"', '"production"'), 1),
        "commit fallback no mode condition": (commit_good + fallback.replace('            if a.mode == "internal":\n', "            if True:\n"), 1),
        "commit fallback no ERROR_IF_IN_REVIEW": (commit_good + fallback.replace("q_unheld = \"changesInReviewBehavior=ERROR_IF_IN_REVIEW\"", 'q_unheld = "x=1"'), 1),
        "commit fallback flagless": (commit_good + fallback.replace('q_unheld = "changesInReviewBehavior=ERROR_IF_IN_REVIEW"', 'q_unheld = ""'), 1),
        "commit fallback twice": (commit_good + fallback + fallback, 1),
        "commit cancelling": (commit_good + '        q = "changesInReviewBehavior=CANCEL_IN_REVIEW_AND_SUBMIT"\n', 1),
        "commit cancelling in a comment": (commit_good + '        # CANCEL_IN_REVIEW_AND_SUBMIT\n', 0),
    }
    pub = lambda d="dist", c="x": f"      - name: P\n        if: {c}\n        uses: pypa/gh-action-pypi-publish@{A40} # v1\n        with:\n          packages-dir: {d}\n"
    rm = lambda d="dist", c="x", more="": f"      - name: R\n        if: {c}\n{more}        run: rm -f {d}/*.publish.attestation\n"
    pw = lambda *s: {"release.yml": "jobs:\n  pypi:\n    steps:\n" + "".join(s)}
    publish_cases = {
        "publish once": (pw(pub()), 0),
        "publish twice, cleaned": (pw(pub(), rm(), pub()), 0),
        "publish twice, cleaned without a condition": (pw(pub(), rm().replace("        if: x\n", ""), pub()), 0),
        "publish twice, cleaned in a script": (pw(pub(), rm().replace("run: rm", "run: |\n          ls dist\n          rm"), pub()), 0),
        "publish twice, two folders": (pw(pub(), pub("other")), 0),
        "publish twice, not cleaned": (pw(pub(), pub()), 1),
        "publish twice, default folder": (pw(pub(), pub().replace("          packages-dir: dist\n", "          skip-existing: true\n")), 1),
        "publish twice, cleaned too early": (pw(rm(), pub(), pub()), 1),
        "publish twice, another folder cleaned": (pw(pub(), rm("other"), pub()), 1),
        "publish twice, cleaned under another condition": (pw(pub(), rm(c="y"), pub()), 1),
        "publish twice, cleaning may fail": (pw(pub(), rm(more="        continue-on-error: true\n"), pub()), 1),
        "publish twice, cleaning commented out": (pw(pub(), rm().replace("run: rm", "run: echo # rm"), pub()), 1),
        "publish three times, cleaned once": (pw(pub(), rm(), pub(), pub()), 1),
    }
    bad = [f"{k}: {check_play_commit(t)}" for k, (t, n) in commit_cases.items() if bool(check_play_commit(t)) != bool(n)]
    bad += [f"{k}: {check_second_publish(f)}" for k, (f, n) in publish_cases.items() if bool(check_second_publish(f)) != bool(n)]
    bad += [f"{k}: {check_play_docs(t)}" for k, (t, n) in doc_cases.items() if bool(check_play_docs(t)) != bool(n)]
    bad += [f"{k}: {check_allowlist(f, a)}" for k, (f, a, e, w) in allow_cases.items()
           if tuple(map(bool, map(len, check_allowlist(f, a)))) != (bool(e), bool(w))]
    bad += [f"{k}: {check(f)}" for k, (f, n) in cases.items() if bool(check(f)) != bool(n)]
    for b in bad:
        print("self-test FAIL", b)
    print("self-test", "failed" if bad else "ok")
    return 1 if bad else 0


def main():
    if "--self-test" in sys.argv:
        return self_test()
    gh = Path(__file__).resolve().parents[2] / ".github"
    files = {p.name: p.read_text(encoding="utf-8") for p in sorted((gh / "workflows").glob("*.yml"))}
    errs = check(files)
    uses = dict(files)
    for pat in ("*/action.yml", "*/action.yaml"):
        for p in sorted((gh / "actions").glob(pat)):
            uses[p.relative_to(gh.parent).as_posix()] = p.read_text(encoding="utf-8")
    allowed = gh / "allowed-actions.txt"
    if not allowed.is_file():
        errs.append(".github/allowed-actions.txt is missing (the repo's Settings > Actions allow-list, mirrored)")
    else:
        e2, warns = check_allowlist(uses, allowed.read_text(encoding="utf-8"))
        errs += [e for e in e2 if not any(x.startswith(e.split("`")[0]) for x in errs)]  # same file:line already reported
        for w in warns:
            print(w)
    doc = gh.parent / PLAY_WIF_DOC
    errs += check_play_docs(doc.read_text(encoding="utf-8")) if doc.is_file() else [f"{PLAY_WIF_DOC} is missing"]
    up = gh.parent / PLAY_UPLOAD
    errs += check_play_commit(up.read_text(encoding="utf-8")) if up.is_file() else [f"{PLAY_UPLOAD} is missing"]
    for e in errs:
        print(e)
    if not errs:
        print(f"workflows ok: release.yml pinned, INSIDERS_REPO_TOKEN only in environments ({len(files)} workflows)")
    return 1 if errs else 0


if __name__ == "__main__":
    sys.exit(main())
