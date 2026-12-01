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
    pinned actions/attest-build-provenance step.
  - Windows code signing is a run of its own after the release (windows-sign.yml, docs/releasing.md): SIGNPATH_API_TOKEN is read
    by that workflow's job `sign` only, only as the api-token of the pinned SignPath action; the workflow runs on
    workflow_dispatch only; job `sign` can't write and holds no environment, its real runs are limited to the tag it signs
    with SIGNING=signpath (the test policy to a dispatch with sign_test); every signing request is followed by
    tools/ci/verify_signed.ps1 and nothing may continue-on-error; the only job that writes the release is `swap`: in
    `environment: release` (UPDATE_SIGNING_KEY), `contents: write`, after `sign`, never for sign_test or dry_run, tags v* only,
    and it never sees the SignPath token; no other workflow (release.yml, packages.yml included) reads that token.
  - build once by key: packages.yml filters its pushes by `paths:` (tools/release/build_inputs.txt is the one list of
    build inputs; a filter skipped 0.11.14's staging push), or has no job reuse picking the earlier run with
    tools/release/staged_run.py --before-run (only older runs, so two runs never wait for each other).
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
  - Android release signing (android.yml): ANDROID_KEYSTORE_B64 / ANDROID_KEY_PASSWORD are read only by the job
    android-release-sign, which runs in `environment: android-release`, only on `refs/tags/v*` (an `if:` as well), can't
    write, never traces or puts the password on a command line, deletes the keystore in an `if: always()` step, and
    checks the certificate with scripts/android-verify.sh; android.yml has no pull_request trigger, and a job on every
    non-tag run asserts the signing job was skipped.
  - a workflow_dispatch input named *_tag (verify_tag) is in the concurrency group of its workflow and keeps
    cancel-in-progress false while it is set: dispatches run on ref main, so without it every verify and every main push
    shares one group and cancels the others (0.15.0 and 0.14.8 verifies, 11-30).

Plain text parsing (no PyYAML): workflows here keep jobs at two spaces and their keys at four.
"""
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
SUMS_JOBS = ("sums", "wheel-sums")  # packages.yml: checksums of attested files, nothing of their own to attest
ATTEST = re.compile(r"uses:\s*actions/attest-build-provenance@[0-9a-f]{40}\b")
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


def check_signing(files):
    """The SignPath token and the signing swap: see the module docstring."""
    errs = []
    pk = files.get("packages.yml")
    if pk is not None:
        names = set(re.findall(r"secrets\.(\w+)", pk))
        if names:
            errs.append(f"packages.yml: reads {sorted(names)} (staging builds see no secret; Windows signing is windows-sign.yml)")
        if re.search(r"signpath/|sign_test|SIGNPATH_", pk):
            errs.append("packages.yml: names SignPath (signing runs in windows-sign.yml, never in a build that is waited for)")
    rel = files.get("release.yml")
    if rel is not None and SIGNPATH in rel:
        errs.append("release.yml: reads SIGNPATH_API_TOKEN (only windows-sign.yml's job sign may)")
    for name, text in files.items():
        if name != "windows-sign.yml" and SIGNPATH in text:
            errs.append(f"{name}: reads SIGNPATH_API_TOKEN (only windows-sign.yml's job sign may)")
    ws = files.get("windows-sign.yml")
    if ws is None:
        if rel is not None and "windows-sign.yml" in rel:
            errs.append("release.yml: dispatches windows-sign.yml, which is missing")
        return errs
    W = "windows-sign.yml"
    on = re.search(r"^on:\s*\n(?:[ \t]+.*\n|\s*\n|#.*\n)*", ws, re.M)
    on = on.group(0) if on else ws.split("\njobs:")[0]
    if re.search(r"\b(push|pull_request|pull_request_target|schedule|issue_comment|workflow_run|workflow_call|release)\s*:", on) \
            or "workflow_dispatch" not in on or "t0/" in on:
        errs.append(f"{W}: must run on workflow_dispatch only (the SignPath token and the release key must not be reachable otherwise)")
    other = set(re.findall(r"secrets\.(\w+)", ws)) - {"SIGNPATH_API_TOKEN", "UPDATE_SIGNING_KEY", "GITHUB_TOKEN"}
    if other:
        errs.append(f"{W}: reads {sorted(other)}")
    if not re.search(r"^permissions:\s*\n\s+contents:\s*read\s*$", ws, re.M):
        errs.append(f"{W}: workflow permissions must be contents: read (a job asks for more itself)")
    if re.search(r"continue-on-error", ws):
        errs.append(f"{W}: continue-on-error (a signature that fails to come back or to verify must fail the run; the unsigned release stays)")
    if re.search(r"(^|[\s;])set\s+-[a-wyz]*x|ACTIONS_STEP_DEBUG|\becho\b.*(TOKEN|SIGNING_KEY)", ws):
        errs.append(f"{W}: shell tracing or echo near a secret")
    for n, line in enumerate(ws.splitlines(), 1):
        m = re.match(r"^\s*(?:-\s+)?uses:\s*(\S.*?)\s*$", line)
        if m and not m.group(1).startswith("./") and not PINNED.match(m.group(1)):
            errs.append(f"{W}:{n}: `uses: {m.group(1)}` is not pinned to a full commit SHA")
    # a dispatch input is attacker-chosen text: never interpolated into a script (it goes through env)
    lines_ws = ws.splitlines()
    for i, l in enumerate(lines_ws):
        m = re.match(r"^(\s+)(?:- )?run:(.*)$", l)
        if not m:
            continue
        block, ind = [m.group(2)], len(m.group(1))
        for nxt in lines_ws[i + 1:]:
            if nxt.strip() and len(nxt) - len(nxt.lstrip()) <= ind:
                break
            block.append(nxt)
        if re.search(r"\$\{\{[^}]*\b(github\.event\.inputs|inputs)\.", "\n".join(block)):
            errs.append(f"{W}:{i + 1}: a run: step interpolates ${{{{ inputs.* }}}} (pass it through env:)")
    wj = jobs(ws)
    for job, lines in wj.items():
        body = "\n".join(lines)
        writes = re.search(r"contents:\s*write|:\s*write-all|permissions:\s*write-all", body)
        if job == "sign":
            if writes or environment(lines):
                errs.append(f"{W}: job sign holds the SignPath token, so it can't write or sit in an environment")
            iff = [l for l in lines if re.match(r"^    if:", l)]
            if len(iff) != 1 or "inputs.sign_test == true" not in iff[0] or "vars.SIGNING == 'signpath'" not in iff[0] \
                    or "github.ref == format('refs/tags/{0}', inputs.tag)" not in iff[0]:
                errs.append(f"{W}: job sign needs `if:` = inputs.sign_test == true || (vars.SIGNING == 'signpath' && github.ref == format('refs/tags/{{0}}', inputs.tag))")
            for l in lines:
                if re.search(r"test-signing|SIGNPATH_TEST_POLICY_SLUG", l) and not l.lstrip().startswith("#") \
                        and "inputs.sign_test == true &&" not in l:
                    errs.append(f"{W}: the SignPath test policy must be limited to inputs.sign_test == true")
            steps = re.split(r"\n(?=      - )", body)
            # provenance: the run whose files are signed is checked (tools/release/check_signing_inputs.py) before any SignPath step
            first = next((i for i, st in enumerate(steps) if SIGNPATH in st or "signpath/" in st), None)
            prov = next((i for i, st in enumerate(steps) if "check_signing_inputs.py" in st and "--run-id" in st
                         and "--unsigned" in st and "--pack" in st), None)
            if prov is None or (first is not None and prov > first):
                errs.append(f"{W}: job sign must run tools/release/check_signing_inputs.py (the run's provenance, the published hashes) "
                            "in a step before the first SignPath step")
            actions = 0
            for st in steps:
                if SIGNPATH not in st:
                    continue
                actions += 1
                toks = [l.strip() for l in st.splitlines() if SIGNPATH in l]
                if len(toks) != 1 or not re.fullmatch(r"api-token:\s*\$\{\{\s*secrets\.SIGNPATH_API_TOKEN\s*\}\}", toks[0]):
                    errs.append(f"{W}: SIGNPATH_API_TOKEN must only be the api-token: input of a signing step")
                if not re.search(r"uses:\s*signpath/github-action-submit-signing-request@[0-9a-f]{40}\b", st):
                    errs.append(f"{W}: SIGNPATH_API_TOKEN goes only to signpath/github-action-submit-signing-request, pinned by SHA")
            if actions == 0:
                errs.append(f"{W}: job sign passes no api-token")
            if body.count("verify_signed.ps1") < actions:
                errs.append(f"{W}: every SignPath signing step must be followed by tools/ci/verify_signed.ps1")
            if "title=Windows signing" not in body or "GITHUB_STEP_SUMMARY" not in body:
                errs.append(f"{W}: job sign has no 'Windows: signed' summary and notice")
            if not re.search(r"attest-build-provenance@[0-9a-f]{40}", body):
                errs.append(f"{W}: job sign doesn't attest the signed files")
        else:
            if SIGNPATH in body or "signpath/" in body:
                errs.append(f"{W}: job {job} uses SIGNPATH_API_TOKEN / the signing action (only job sign may)")
            if job == "swap":
                if environment(lines) != "release":
                    errs.append(f"{W}: job swap isn't in `environment: release` (the only holder of UPDATE_SIGNING_KEY; tags v* only)")
                if not re.search(r"contents:\s*write", body):
                    errs.append(f"{W}: job swap can't write the release")
                if not re.search(r"^    needs:.*\bsign\b", body, re.M):
                    errs.append(f"{W}: job swap doesn't need job sign")
                iff = [l for l in lines if re.match(r"^    if:", l)]
                if len(iff) != 1 or not all(x in iff[0] for x in ("inputs.sign_test != true", "inputs.dry_run != true", "startsWith(github.ref, 'refs/tags/v')")):
                    errs.append(f"{W}: job swap must be limited to `inputs.sign_test != true && inputs.dry_run != true` on a tag (startsWith(github.ref, 'refs/tags/v'))")
                if "swap_windows_assets.sh" not in body:
                    errs.append(f"{W}: job swap doesn't run tools/release/swap_windows_assets.sh (all or nothing)")
            else:
                if writes or environment(lines) or SIGNING in body:
                    errs.append(f"{W}: job {job} can write, sits in an environment or reads UPDATE_SIGNING_KEY (only job swap may)")
    if "sign" not in wj or "swap" not in wj:
        errs.append(f"{W}: needs the jobs sign and swap")
    return errs


JOB_CAP_MINUTES = 60  # free standard runners: a hung job stops here instead of after GitHub's 6 hours (45 until 12-01: the slowest test shard reached 46.5 min; retros row)


def job_cap(lines):
    """A job's timeout-minutes: set, a plain number, at most JOB_CAP_MINUTES."""
    got = [re.match(r"^    timeout-minutes:\s*(\S+)", l) for l in lines]
    got = [m.group(1) for m in got if m]
    if not got:
        return [f"no timeout-minutes (at most {JOB_CAP_MINUTES})"]
    if not got[0].isdigit() or int(got[0]) > JOB_CAP_MINUTES:
        return [f"timeout-minutes {got[0]} (at most {JOB_CAP_MINUTES})"]
    return []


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
    errs += check_android(files)
    errs += check_tag_inputs(files)
    errs += check_signing(files)
    pk = files.get("packages.yml")
    if pk is not None:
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
        if not re.search(r"^on:\s*\n\s+push:\s*\n\s+branches:\s*\[\s*main,\s*'t0/\*\*'\s*\]\s*$", on, re.M) or re.search(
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
      - uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
        with:
          subject-path: |
            build/*.deb
            build/*.mcpb
  sums:
    steps:
      - uses: actions/upload-artifact@cf430e030ddbb5b0abf93d22962f4752f3646cd9 # v7.0.2
"""


SP_USES = "signpath/github-action-submit-signing-request@a2c5b60d9c75f073142b653c354b632eedce097b # v3.2"
# windows-sign.yml as it is: the one place the SignPath token may be read, and the one job that writes the release
WINSIGN = f"""on:
  workflow_dispatch:
    inputs:
      tag:
        required: true
permissions:
  contents: read
jobs:
  sign:
    if: ${{{{ inputs.sign_test == true || (vars.SIGNING == 'signpath' && github.ref == format('refs/tags/{{0}}', inputs.tag)) }}}}
    runs-on: windows-2022
    permissions:
      contents: read
      id-token: write
    env:
      SIGN_POLICY: ${{{{ inputs.sign_test == true && (vars.SIGNPATH_TEST_POLICY_SLUG || 'test-signing') || vars.SIGNPATH_SIGNING_POLICY_SLUG }}}}
    steps:
      - env:
          RUN_ID: ${{{{ inputs.run_id }}}}
        run: python tools/release/check_signing_inputs.py --repo r --tag $TAG --run-id $RUN_ID --unsigned unsigned --pack pack
      - name: SignPath signs the binaries
        uses: {SP_USES}
        with:
          api-token: ${{{{ secrets.SIGNPATH_API_TOKEN }}}}
      - run: ./tools/ci/verify_signed.ps1 -Path x.exe
      - run: Write-Host "::notice title=Windows signing::$line" >> $env:GITHUB_STEP_SUMMARY
      - uses: actions/attest-build-provenance@4d101475d8b20a2381f78447822ac1eab6504dd8 # v4.2.2
  plan:
    needs: sign
    if: ${{{{ inputs.sign_test == true }}}}
    permissions:
      contents: read
    steps:
      - run: tools/release/swap_windows_assets.sh --dry-run
  swap:
    needs: sign
    if: ${{{{ inputs.sign_test != true && inputs.dry_run != true && startsWith(github.ref, 'refs/tags/v') }}}}
    environment: release
    permissions:
      contents: write
    steps:
      - env:
          UPDATE_SIGNING_KEY: ${{{{ secrets.UPDATE_SIGNING_KEY }}}}
        run: tools/release/swap_windows_assets.sh --tag "$TAG"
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
CI_STATUS = """on:
  workflow_run:
    workflows: [CI, T0, Packages, Release, Nightly]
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


def self_test():
    cases = {
        "good": ({"release.yml": GOOD}, 0),
        "unpinned": ({"release.yml": GOOD.replace("checkout@3d3c42e5aac5ba805825da76410c181273ba90b1", "checkout@v7")}, 1),
        "short sha": ({"release.yml": GOOD.replace("3d3c42e5aac5ba805825da76410c181273ba90b1", "3d3c42e")}, 1),
        "no environment": ({"release.yml": GOOD.replace("    environment: member-release\n", "")}, 1),
        "packages good": ({"release.yml": GOOD, "packages.yml": PACKAGES}, 0),
        "packages unattested": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("attest-build-provenance", "x")}, 1),
        "packages attest unpinned": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("@4d101475d8b20a2381f78447822ac1eab6504dd8", "@v4")}, 1),
        "packages attests less": ({"release.yml": GOOD, "packages.yml": PACKAGES.replace("            build/*.mcpb\n  sums:", "  sums:")}, 1),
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
        "android verify_tag good": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC}, 0),
        "android verify_tag group omits it": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC.replace(
            "-${{ inputs.verify_tag || 'build' }}", "")}, 1),
        "android verify_tag can cancel": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC.replace(
            "!inputs.verify_tag && ", "")}, 1),
        "android verify_tag no concurrency": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1)}, 1),
        "android verify_tag always cancels": ({"release.yml": GOOD, "android.yml": ANDROID.replace("permissions:", ANDROID_DISPATCH + "permissions:", 1) + ANDROID_CONC.replace(
            "${{ !inputs.verify_tag && !startsWith(github.ref, 'refs/tags/v') }}", "true")}, 1),
        "t0 good": ({"release.yml": GOOD, "t0.yml": T0}, 0),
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
        "signing good": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN}, 0),
        "signing packages reads a secret": ({"release.yml": GOOD, "packages.yml": PACKAGES + "      - env: { T: '${{ secrets.X }}' }\n"}, 1),
        "signing packages names the token": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN, "packages.yml": PACKAGES + "      - env: { T: '${{ secrets.SIGNPATH_API_TOKEN }}' }\n"}, 1),
        "signing release passes the token": ({"release.yml": GOOD + "    secrets:\n      SIGNPATH_API_TOKEN: ${{ secrets.SIGNPATH_API_TOKEN }}\n", "windows-sign.yml": WINSIGN}, 1),
        "signing other workflow reads token": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN,
                                                "x.yml": "jobs:\n  a:\n    env:\n      T: ${{ secrets.SIGNPATH_API_TOKEN }}\n"}, 1),
        "signing token in another job of the workflow": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "    steps:\n      - run: tools/release/swap_windows_assets.sh --dry-run",
            "    steps:\n      - env: { T: '${{ secrets.SIGNPATH_API_TOKEN }}' }\n        run: tools/release/swap_windows_assets.sh --dry-run")}, 1),
        "signing token in the swap job": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "      - env:\n          UPDATE_SIGNING_KEY", "      - env:\n          T: ${{ secrets.SIGNPATH_API_TOKEN }}\n          UPDATE_SIGNING_KEY")}, 1),
        "signing unpinned": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("@a2c5b60d9c75f073142b653c354b632eedce097b # v3.2", "@v3")}, 1),
        "signing token to env": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "        with:\n          api-token:", "        with:\n          x: ${{ secrets.SIGNPATH_API_TOKEN }}\n          api-token:")}, 1),
        "signing token to another action": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            SP_USES, "actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1")}, 1),
        "signing not verified": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("verify_signed.ps1", "x.ps1")}, 1),
        "signing no summary": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("title=Windows signing", "title=x")}, 1),
        "signing not attested": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("actions/attest-build-provenance", "actions/x")}, 1),
        "signing on push": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("  workflow_dispatch:\n", "  push:\n  workflow_dispatch:\n")}, 1),
        "signing on pull requests": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("  workflow_dispatch:\n", "  pull_request:\n  workflow_dispatch:\n")}, 1),
        "signing on workflow_run": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("  workflow_dispatch:\n", "  workflow_run:\n  workflow_dispatch:\n")}, 1),
        "signing job on any ref": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            " && github.ref == format('refs/tags/{0}', inputs.tag)", "")}, 1),
        "signing job without the variable": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("vars.SIGNING == 'signpath' && ", "")}, 1),
        "signing test policy on every run": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "inputs.sign_test == true && (vars.SIGNPATH_TEST_POLICY_SLUG || 'test-signing') || vars.SIGNPATH_SIGNING_POLICY_SLUG",
            "vars.SIGNPATH_TEST_POLICY_SLUG || 'test-signing'")}, 1),
        "signing job can write": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "      contents: read\n      id-token: write", "      contents: write\n      id-token: write")}, 1),
        "signing job in the release environment": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "    runs-on: windows-2022\n", "    runs-on: windows-2022\n    environment: release\n")}, 1),
        "signing may continue on error": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "      - name: SignPath signs the binaries\n", "      - name: SignPath signs the binaries\n        continue-on-error: true\n")}, 1),
        "signing swap outside the environment": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("    environment: release\n", "")}, 1),
        "signing swap runs for the test policy": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("inputs.sign_test != true && ", "")}, 1),
        "signing swap runs for a dry run": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("inputs.dry_run != true && ", "")}, 1),
        "signing swap on any ref": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            " && startsWith(github.ref, 'refs/tags/v')", "")}, 1),
        "signing swap without sign": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "  swap:\n    needs: sign\n", "  swap:\n")}, 1),
        "signing swap not all or nothing": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "swap_windows_assets.sh --tag", "gh release upload --tag")}, 1),
        "signing plan can write": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "  plan:\n    needs: sign\n    if: ${{ inputs.sign_test == true }}\n    permissions:\n      contents: read",
            "  plan:\n    needs: sign\n    if: ${{ inputs.sign_test == true }}\n    permissions:\n      contents: write")}, 1),
        "signing plan holds the key": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "      - run: tools/release/swap_windows_assets.sh --dry-run",
            "      - env: { K: '${{ secrets.UPDATE_SIGNING_KEY }}' }\n        run: tools/release/swap_windows_assets.sh --dry-run")}, 1),
        "signing reads another secret": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN + "      - env: { K: '${{ secrets.INSIDERS_REPO_TOKEN }}' }\n"}, 1),
        "signing without provenance": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace("check_signing_inputs.py", "x.py")}, 1),
        "signing provenance after the request": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "      - env:\n          RUN_ID: ${{ inputs.run_id }}\n        run: python tools/release/check_signing_inputs.py --repo r --tag $TAG --run-id $RUN_ID --unsigned unsigned --pack pack\n", "").replace(
            "      - run: ./tools/ci/verify_signed.ps1", "      - run: python tools/release/check_signing_inputs.py --repo r --run-id 1 --unsigned u --pack p\n      - run: ./tools/ci/verify_signed.ps1")}, 1),
        "signing input in a script": ({"release.yml": GOOD, "windows-sign.yml": WINSIGN.replace(
            "run: ./tools/ci/verify_signed.ps1 -Path x.exe", "run: throw \"run ${{ inputs.run_id }}\"")}, 1),
        "signing workflow missing": ({"release.yml": GOOD + "        run: gh workflow run windows-sign.yml\n"}, 1),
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
        "ci build capped": ({"release.yml": GOOD, "ci.yml": CI_BUILD}, 0),
        "ci build uncapped": ({"release.yml": GOOD, "ci.yml": CI_BUILD.replace("    timeout-minutes: 45\n", "")}, 1),
        "ci build cap too long": ({"release.yml": GOOD, "ci.yml": CI_BUILD.replace("timeout-minutes: 45", "timeout-minutes: 90")}, 1),
    }
    bad = [f"{k}: {check(f)}" for k, (f, n) in cases.items() if bool(check(f)) != bool(n)]
    for b in bad:
        print("self-test FAIL", b)
    print("self-test", "failed" if bad else "ok")
    return 1 if bad else 0


def main():
    if "--self-test" in sys.argv:
        return self_test()
    root = Path(__file__).resolve().parents[2] / ".github" / "workflows"
    files = {p.name: p.read_text(encoding="utf-8") for p in sorted(root.glob("*.yml"))}
    errs = check(files)
    for e in errs:
        print(e)
    if not errs:
        print(f"workflows ok: release.yml pinned, INSIDERS_REPO_TOKEN only in environments ({len(files)} workflows)")
    return 1 if errs else 0


if __name__ == "__main__":
    sys.exit(main())
