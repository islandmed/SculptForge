# Google Play releases from CI

Play releases are built, signed and uploaded by `.github/workflows/play.yml`. Nobody signs or uploads by hand. The design
follows `docs/design/android-stores.md` ("Signing: design"), with two changes: Google is reached with Workload Identity
Federation (no service-account key file exists), and the lane can also promote to Production.

## How a release runs

`gh workflow run play.yml --ref vX.Y.Z` (the workflow is dispatched on the release tag, so it is the tag's own copy):

| step | what happens |
|---|---|
| `guard` | the ref is a stable `vX.Y.Z` tag; its commit is in `origin/main`; `CMakeLists.txt` says the same version; the store changelog `fastlane/metadata/android/en-US/changelogs/<versionCode>.txt` exists. Production also needs `confirm` = the tag and `rollout_percent` 1 to 100 |
| `build` (track=internal) | `scripts/android-build.sh --play` from the tag: the unsigned bundle and the native debug symbols zip. **No secret and no Google credential in this job.** Artifact kept 3 days |
| `publish` | environment `play` (input approves; deployment rule: tags `v*`). Signs with the upload key, checks the signer against `scripts/android-upload-cert.sha256`, gets a short-lived Google access token, uploads |

Tracks: `internal` (default) uploads the bundle and the symbols and releases it on Internal testing. `production` uploads nothing:
it promotes the version code Internal testing already holds, as a staged rollout (20% unless `rollout_percent` says otherwise; 100
= everyone) and refuses a code that is not on Internal or is already on Production. `check_only` lists the tracks and changes
nothing. `status=draft` is for an app Play still treats as a draft app, on either track (see "First release of the app").

The version code is derived from the tag (`major*1,000,000 + minor*1,000 + patch`, the same as the build), and the uploader refuses a
bundle whose version code differs, before anything is released.

## Where the secrets are

- Environment `play` secrets: `ANDROID_UPLOAD_KEYSTORE_B64`, `ANDROID_UPLOAD_KEYSTORE_PASSWORD`, `ANDROID_UPLOAD_KEY_PASSWORD`. Only the
  signing step of `publish` reads them. The keystore is decoded with `umask 077` into `$RUNNER_TEMP`, the passwords reach `jarsigner`
  through the environment (`-storepass:env`), and an `if: always()` step deletes the file.
- Google: `google-github-actions/auth` (pinned) exchanges the job's GitHub OIDC token for the service account's access token
  (`token_format: access_token`, scope `androidpublisher`, no credentials file). The provider and the service account are identifiers,
  not secrets, and sit in the workflow so the review sees them. `publish` is the only job with `id-token: write`.
- The service account is invited in Play Console with the testing-tracks and production-release permissions of this app only.
  The workload identity provider's attribute condition limits it to this repository (by id), the `play` environment and
  `play.yml` on a `v*` tag (see "Setup checklist").
- `tools/release/check_workflows.py` enforces all of this (and fails a second job that reads the secrets, a trigger other than
  `workflow_dispatch`, a write permission, an unpinned action, a `${{ inputs.* }}` inside a script, a missing cleanup).

## Setup checklist: the workload identity provider

The repository's OIDC tokens carry the **immutable subject** (`use_immutable_subject=true`: `repo:<owner>@<owner id>/<name>@<repo id>:...`),
so a condition written on the plain-name subject (the owner and repository by name, without their ids) never matches and the first Play run ends in
`unauthorized_client` (check_only 47669026695). Condition on the claims instead, with the ids from
`gh api repos/islandmed/SculptForge --jq '.id, .owner.id'`:

```
assertion.environment == 'play'
  && assertion.repository_id == '<repo id>'
  && assertion.repository_owner_id == '<owner id>'
  && assertion.job_workflow_ref.startsWith('islandmed/SculptForge/.github/workflows/play.yml@refs/tags/v')
```

(an immutable-subject comparison, `assertion.sub == 'repo:<owner>@<owner id>/<name>@<repo id>:environment:play'`, is the other safe form.)
Map `google.subject` to `assertion.sub`, grant the pool's principal `roles/iam.workloadIdentityUser` on the service account, then run
`gh workflow run play.yml --ref vX.Y.Z -f check_only=true` and approve it: it must list both tracks before any release. `tools/release/check_workflows.py`
fails when this page stops naming `assertion.environment`, `assertion.repository_id` and `assertion.repository_owner_id`, or writes the plain-name subject.

## First release of the app (draft, then Send for review)

Play treats an app with no published release as a draft app and refuses a staged or completed Production release on it with HTTP 400
"Staged rollout is not permitted on draft app" (Production 47681054462). The first Production release is a draft:

1. `gh workflow run play.yml --ref vX.Y.Z -f track=internal` (approve): the bundle is on Internal testing.
2. `gh workflow run play.yml --ref vX.Y.Z -f track=production -f status=draft -f confirm=vX.Y.Z` (approve): Production holds the version code
   as a **draft** (no rollout percentage).
3. Play Console > Production > the draft release > **Send for review** (a Console click; the API cannot send an app's first review).
4. After the review, every later release is the usual staged one (`track=production`, default `status=completed`, 20%).

## Why not `jarsigner -verify -strict`

The upload certificate is self-signed on purpose, and `-strict` turns that warning into exit status 4. The certificate is instead
compared with the pin (`scripts/android-play-verify.sh`: it must verify as a signed jar, have exactly one signer and match the
SHA-256 Play Console shows under App signing > Upload key certificate).

## A submission in review is never cancelled, nothing is sent for review by the API

`edits.commit` with no query defaults to `changesInReviewBehavior=CANCEL_IN_REVIEW_AND_SUBMIT`: it cancels the submission in review and
sends everything pending. Every commit of `scripts/android-play-upload.py`, on every track, therefore sends
`changesInReviewBehavior=ERROR_IF_IN_REVIEW&changesNotSentForReview=true`: if anything is in review Play answers 400
`CHANGES_ALREADY_IN_REVIEW` (the run exits non-zero, "Play has a submission in review: nothing was sent; it stays in review", the edit is
deleted); otherwise the changes wait in Play Console until the owner clicks **Send for review**. `check_play_commit` (check_workflows.py,
also the first step of play.yml's `publish`, before any upload) and tests/android_play_upload_test.py fail without both params.

Play may answer that pair with 400 "Changes are sent for review automatically. The query parameter changesNotSentForReview must not be
set.": the draft app did (runs 16009, 16010), and so did the public app (run 52699072688). Then the run **fails and nothing is sent**.

A commit without the hold sends **every waiting change of the app** for review: the store listing, countries, store settings and app content
too, not only the release (run 50993152543, 12-22: 11 of them went). The API has no call that lists those changes, so no check can know that
none is waiting. Two ways on:

- Upload the signed bundle by hand in Play Console (Internal testing > Create new release).
- Look at Play Console > Publishing overview. If everything waiting there may go to review (discard there what may not), run again with the input `send_all` =
  `send all waiting changes for review`. Mode `internal` then retries ONCE with `changesInReviewBehavior=ERROR_IF_IN_REVIEW` only, after
  `guard_other_tracks` on the same edit: production, beta, alpha and any other non-internal track hold no release, and internal holds exactly
  the uploaded version code; otherwise it exits 1 naming the track and codes and deletes the edit.
  - **Once the app is public**, Production always holds the live release. Read its version code in Play Console and type it as the input
    `live_code` too (e.g. `-f live_code=16021`). Production may then hold exactly that: one release, `completed`, older than the upload.
    A draft, a running or halted rollout, a second release or another code stops the run. Empty (the default) means Production must be empty.

Mode `production` never falls back (the first Production release goes through Play Console). `check_play_commit` allows that one flagless URL
only as `e.commit_unheld()` under `if a.mode == "internal":` right after `require_send_all(a)` and
`guard_other_tracks(e, got, a.live_code)`, and `check_workflows.py` fails when play.yml fills `send_all` or `live_code` itself or gives one a default.

**play.yml runs as the tag has it.** Tags up to v0.16.21 hold the old uploader, which sends everything without asking: never run it on them.

## Limits to know

- One GitHub account tags and approves, so the approval click is a procedure, not a second person. The real locks are the tag
  ruleset (only an admin creates `v*` tags), the environment's tag rule, the provider's attribute condition, the main-ancestor check and
  the CODEOWNERS review of this workflow.
- Data safety and the content rating in Play Console must match the billing model before the first Production run; the lane cannot check that.
- Halting a rollout is a Console click.
- Reset path: delete the three environment secrets; Play Console > App signing > Request upload key reset (Google holds the app
  signing key, so installed apps are unaffected); remove the service account's Play permissions.
