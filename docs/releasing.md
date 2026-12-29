# Releasing SculptForge

One page for whoever coordinates a release. Two commands do the work: the packages are built and tested once, on
`staging`, already carrying X.Y.Z, and the release publishes exactly those files.

```sh
scripts/release.sh X.Y.Z --stage                               # in the merger's batch checkout: bump + staging + main
HIGHLIGHTS=highlights.txt scripts/release.sh X.Y.Z --yes       # on main: promote (tag the staged commit, publish)
HIGHLIGHTS=highlights.txt scripts/release.sh X.Y.Z --rebuild --yes   # fallback, the old way: build from the tag
```

It either stops within seconds, before anything is tagged, with the fix, or runs through to the end. This page explains
the gates, what each step does, and how to recover.

## Gates (in this order; a release never skips one)

1. **Merged tree, tested once on each machine** (docs/testing-flow.md): the merger's batch goes to the branch
   `staging` (`scripts/merge-queue.sh staging --with ~/Work/.sf/t1.sh HEAD`). The whole suite runs on the PC (T1) while
   the full CI runs on staging (T2), and main fast-forwards to the batch only when both are green. Nobody runs a
   second local full ctest. Packages (packages.yml) runs on the push to staging, beside CI. **The release batch
   carries the bump**: `scripts/release.sh X.Y.Z --stage` in the batch checkout commits the bump on top of it and runs
   `scripts/merge-queue.sh staging` (with `STAGE_WITH`, default `~/Work/.sf/t1.sh .`), so staging builds and tests the
   packages of the exact commit that will be tagged (`RELEASE=X.Y.Z ~/Work/.sf/merge-batch.sh <branches>` does the
   same through `--only bump --staged`). A stage starts, and a tag is made, only with input's go for that version (`~/Work/.sf/state/batch-go/X.Y.Z`,
   one line `input: <why>`). A go is good for one staged commit: right before the push to staging it moves to `batch-go/used/X.Y.Z` with a
   `staged: <sha> <date>` line. The commit staged last can be staged again (a runner died) and is the only one the tag accepts;
   any other commit (a fix, a revert, one more branch) needs a new go. Without a stage (`--only bump --staged`, a beta) the tag uses the go up
   (`tagged: <sha>`). Input withdraws a go by deleting the file, there or in `used/`. The stage also runs the What's New, guide and release tests and the strict speed checks (docs/testing-flow.md "Timing gate") on the PC before it pushes anything. The release command afterwards finds the versions already set, reuses CI and
   promotes those packages: tag to published is verification and the smoke tests, about 5 minutes.
2. **Version and words**:
   - written by people, on main before the release: one note fragment per branch, `changes/<branch>.md`
     (changes/README.md: the What's New bullet, CHANGELOG entry and section, highlight, #testers bullets); in
     docs/guide/whats-new.md `## Version X.Y.Z` and its ```features block
     (date: unreleased, a tagline, highlights and cards: the app's What's New window, the guide, and the home page's
     card and lede come from it). The 3-5 feed highlights are the version's `highlight:` lines (What's New and
     fragments), or `HIGHLIGHTS=file` to override;
   - **the quick tour** (Help > Quick tour: `src/app/QuickTour.cpp` + `docs/guide/quick-tour.md`): a fragment with a `whats_new`
     or `highlight` also has `tour: <slide id>` (the slide that branch edited; ids in `tools/release/tour_slides.txt`) or
     `tour: none (reason)`. `tools/release/check_tour.py` (test `tour_check`, and the preflight of every release step) fails
     without it, naming the slides, and when the three slide lists disagree;
   - set by step `bump`: the fragments go into CHANGELOG `[Unreleased]` and What's New and are deleted
     (tools/release/assemble_notes.py); the version in CMakeLists.txt, CITATION.cff (with date-released), packaging/rez/package.py
     and the metainfo `<release>`; CHANGELOG `[Unreleased]` becomes `## [X.Y.Z] - date` under a new empty
     `[Unreleased]`; tests/ui/whats_new.sfui is pinned to the newest three sections (tools/release/pin_whats_new_test.py);
     website/guide is rebuilt. Don't bump version files by hand.

   Step `check` verifies all of this, plus what the steps after the tag need (PKGBUILD format, the Homebrew tap, the Scoop manifest, the
   Omarchy PR is open, the home page's version text), so nothing stops after the tag for a reason known before it.
3. **CI green on main and Packages green on staging** for exactly that commit. CI's run on main reuses the staging run of the same
   commit. For the bump commit, step `ci` and release.yml reuse the CI result of the commit before it when the bump
   only added release paperwork (`tools/release/paperwork_only.py`: exact files and lines, fails safe). Step `check` has
   already run the bump's own tests (What's New, the guide, notes) on the bumped tree. Packages still has to pass for the
   bump commit itself, or for one with the same build inputs (below):
   - **CI** (ci.yml) runs every test on Linux x86_64 and ARM64, macOS, Windows, the VFX platforms and Blender.
   - **Packages** (packages.yml) builds every release package the way it ships, with its tests.
4. **Packaged-artifact smoke tests** (release.yml `smoke`): every package is installed or unpacked on a fresh runner.
   The app opens a model and sculpts (tests/ui/release_smoke.sfui), and `sculptforge-cli` opens, sculpts, saves and
   reopens (tests/release_smoke.py). This covers the Windows installer and .zip, the .dmg, the .deb and AppImage
   (x86_64 and arm64) and the .rpm. Publishing waits for every one. The .dmg's smoke runs in packages.yml (job
   `macos-smoke`, in the Packages run that built it, so a staged release has it done before the tag); release.yml's
   `smoke-mac` only checks on ubuntu that it passed (a Packages run from before that job cannot be promoted: stage again).
   It tests the ad-hoc .dmg; the Developer ID one is checked by `mac-sign` and `mac-notarize`.
5. **Lockstep**: the site, update feed, live guide, AUR, Homebrew and Omarchy all say X.Y.Z, and issue replies are
   drafted. Read the drafts, then post them.
   - **Discord**: the #announcements post is automatic once the `DISCORD_ANNOUNCE_WEBHOOK` secret is set
     (.github/workflows/discord-announce.yml). It waits for step `site` to put this version's highlights in
     website/latest.json (up to 45 minutes), then for the release card at website/media/release-X.Y.Z.jpg to be live on
     the site (up to 20 more; the launch kit commits it, site lane) and posts ONE short message, never the full notes:
     the text of `.github/announcements/release-X.Y.Z.md` (step `bump` writes it from the launch file's `post`), else the
     headline and up to 3 more highlights; then the masked Download / What's new links, and the card. A wrong post is fixed in place: Actions > Discord announcement with
     `edit_message_id` and `text` (or `file`). While `website/media/TEXT_ONLY.md` exists the post is text only (no card wait,
     no embed; a manual run with an `image` is refused); delete the file to allow cards again. Other posts: .github/announcements/*.md, Actions > Discord announcement.
     One post per release: a successful post leaves a `discord-posted-<tag>` artifact, and a run (or rerun) that finds
     it posts nothing. Once the Release workflow has started, nobody posts the release by hand; posting by hand is the
     fallback only after the announcement run has failed, and then that run is never rerun.

## Build once, promote

`--stage` lands the bump through staging; the push to `staging` runs Packages for that commit. A push to main
builds none. `scripts/release.sh X.Y.Z` then only promotes: step `bump` checks main already carries X.Y.Z, step `ci`
waits for staging's Packages run and checks it, step `tag` tags **exactly that commit** (main must be it). The Release
workflow takes that run's packages unchanged, verifies them, smoke-tests them, signs and publishes.

**Main is held from the stage to the end of the promote.** `--stage` writes `~/Work/.sf/hold-main` (who, why, since) at its
start, the file `sitepush.sh` and `queue-merge.sh` check, and keeps it after the stage (main is the staged commit until
the tag); `--yes`, run to its last step, lifts it. A stage that stops leaves it and prints `rm ~/Work/.sf/hold-main` for
giving up on the version. A hold set by hand is never replaced or lifted by the script.

**The next batch stages while this one promotes.** A promote holds a lock (`sf-promoting` in the git common dir,
with its pid) from start to end. `scripts/release.sh X.Y+1 --stage` may run at the same time: staging, its CI, its
packages and T1 go ahead, and only main's fast-forward waits for the lock (`SF_PROMOTE_WAIT_MIN`, default 180).
If the promote pushed release paperwork to main meanwhile (site, feed, What's New: `tools/release/paperwork_only.py`),
the batch lands as a merge on top of it; anything else on main stops as before. A dead holder's lock doesn't count.

**Build inputs, built once.** A commit's build-input key (tools/release/build_key.py) is a SHA-256 of `git ls-tree -r`
over the files that go into the packages: every file except those tools/release/build_inputs.txt lists (the website but
website/link/ and website/founding.json, release paperwork). Version files are inputs. Same key = every input file byte
for byte the same, so the packages are the same build. packages.yml runs on every push to staging and nightly on main (no
`paths:` filter: one skipped 0.11.14's staging push and the release rebuilt from the tag for a queue.html edit); its
job `reuse` looks for an earlier green run with the same key (staged_run.py --before-run: only older runs, so two never
wait for each other; one in progress is waited for) and then skips every build ("reuses run N" in the summary). The
binaries carry the commit they were built from (proof mode's `SF_GIT_COMMIT`), which for a reused run is that run's
commit: same inputs, another SHA.

What makes a run promotable (tools/release/staged_run.py, used by release.sh steps ci and tag, release.yml
`locate` and packages.yml `reuse`; refused otherwise, nothing is rebuilt silently):
- packages.yml of this repository, triggered by a **push** to `staging` or `main` for the tagged commit, or for a
  commit with the same build-input key, computed from git there (never read from the run; release.yml `locate`
  checks it again and logs both): never a pull_request, a workflow_dispatch or a fork's run. The exact commit wins,
  then the newest;
- pushed and (re)run by islandmed (`actor` and `triggering_actor`);
- concluded `success` (or ended failed or cancelled with every job that is not a Python wheels job green: "Python wheels ...",
  "Record wheel checksums", pypi; the wheels are optional, a hung one must not hold the app), at most 7 days old (`SF_STAGED_MAX_DAYS`; artifacts are kept 14), every package artifact and
  `staged-sums` still there;
- CI passed on main for the commit (or for its parent, when the bump only added paperwork).

Before anything is published (release.yml `verify`, tools/release/verify_staged.py): the downloaded files are exactly
those packages.yml's job `sums` recorded, each with the recorded SHA-256, and each has a GitHub artifact attestation
(actions/attest-build-provenance in every build job, tried twice: Sigstore's transparency log sometimes answers HTTP 500, and a second failure fails the job) that `gh attestation verify` accepts for packages.yml, the
commit that run built, that run and, promoted, its branch (`refs/heads/staging` or `refs/heads/main`) and a push. `publish` re-checks the checksums of the files it
uploads. Any mismatch stops the release.

Signing happens only at promotion: `UPDATE_SIGNING_KEY` is a secret of the environments `release` (job `publish`,
deployments from tags `v*` only) and `member-release` (betas), never of the repository, so no staging or branch run can
read it. Step `check` refuses otherwise. packages.yml reads no secret but the SignPath token, in the Windows job's signing
steps only (tools/release/check_workflows.py; "Windows code signing" below).

Unreleased builds: nothing is released, drafted or put in the feed before the tag. Staging's packages exist only as
that run's Actions artifacts (14 days). In this public repository signed-in GitHub users can download Actions
artifacts, as they always could for main's Packages runs; the attestations (public, in Sigstore's log) carry only
checksums and the commit.

**--rebuild** (fallback): bump pushed to main, no main or staging run for that commit's build inputs, so release.yml builds the packages from
the tag (about 40 minutes), attests and verifies them the same way, then smoke-tests and publishes.

Compiler caches: release builds restore main's caches, and nothing run from a tag or a pull request ever saves one.
Tokens: only `publish` holds a token that can write.

## Windows code signing (SignPath Foundation)

Packages are built once and promoted unchanged, so Windows signing happens in packages.yml's Windows job, not at
promotion (macOS: "macOS signing and notarization" below). The repository variable **`SIGNING`** switches it on:
`signpath` signs, anything else (the default) is the unsigned path, unchanged. With it on, on runs for `staging` and
`v*` tags only (what a release promotes or builds from the tag; main's runs never ask for an approval):

1. `sculptforge.exe`, `sculptforge-cli.exe` and any DLL in `build/Release` go to SignPath (artifact configuration
   `SIGNPATH_CONFIG_BINARIES`, default `binaries`) and come back signed, **before** cpack makes the installer and
   `.zip` (and build_mcpb.py the `.mcpb`), so all three carry signed exes.
2. The NSIS installer goes (artifact configuration `SIGNPATH_CONFIG_INSTALLER`, default `installer`) and comes back signed.
3. `tools/ci/verify_signed.ps1` (Get-AuthenticodeSignature = Valid, with a timestamp) checks every returned file, then
   the exes and our DLLs inside the installer's `.zip` and the `.mcpb` (not the Python and MSVC runtime DLLs). A signature
   that came back and doesn't verify fails the job.
4. The job's summary and a notice say `Windows: signed (SignPath, <subject>)`, `Windows: partly signed (...)`,
   `Windows: unsigned (<why>)` or `Windows: unsigned (SIGNING off)`; `release.sh --stage` prints that line.

**Approvals never block the train.** The release policy needs the maintainer's approval in SignPath for every request
(two per release: the binaries, then the installer), and we release daily. So:
- Each request waits at most `SIGNPATH_TIMEOUT` seconds (default 1800, 30 minutes). Not approved in time, denied or
  failed (SignPath down), the step fails *without* failing the job (`continue-on-error`, release policy only) and the
  unsigned build ships, exactly as before signing existed: binaries not signed = the whole Windows build unsigned (no
  installer request then); installer not signed = `partly signed` (signed exes in an unsigned installer, .zip and .mcpb
  signed). The test policy's dry run still fails loudly.
- `release.sh --stage` (and `--rebuild`, whose Release run builds and signs) watches its run while it waits (one API read
  every 90 s, only with `SIGNING=signpath`). When the Windows job starts a request it wakes **input** through herdr
  (`SignPath approval needed for SculptForge X.Y.Z (the binaries): approve the request waiting in
  https://app.signpath.io/Web/<org>/SigningRequests as hello@ by HH:MM ...`). input approves it in Chrome, signed in as
  hello@ (the approver account). SignPath also mails hello@ about it.
- Not fully signed is a warning, never a stop: `release.sh --stage` prints it, and the release checklist (step `status`)
  prints `Windows: NOT FULLY SIGNED this release: <why>` with the line to put in the release notes and #announcements.
  The next release asks again.
- A test-signed package is always refused: `release.sh --stage` stops, and release.yml's `verify` (`verify_staged.py`)
  refuses SignPath's test certificate in the installer, .zip or .mcpb. Unsigned passes `verify` (`--require-signed`, by
  hand only, refuses that too).

SignPath artifact configurations (project SculptForge; both zips are flat, files at the root). SignPath Foundation requires the
product name and version on every signed file, set and enforced: the exes (and the installer's NSIS version resource,
CMakeLists.txt) carry `SculptForge` and the build's version, tools/ci/check_pe_metadata.ps1 fails the job before a request
if they don't, and the workflow passes the version as the parameter `version`. `binaries`:

```xml
<artifact-configuration xmlns="http://signpath.io/artifact-configuration/v1">
  <parameters><parameter name="version" required="true" /></parameters>
  <zip-file>
    <pe-file-set product-name="SculptForge" product-version="${version}">
      <include path="*.exe" max-matches="unbounded" />
      <include path="*.dll" min-matches="0" max-matches="unbounded" />
      <for-each><authenticode-sign /></for-each>
    </pe-file-set>
  </zip-file>
</artifact-configuration>
```

`installer`:

```xml
<artifact-configuration xmlns="http://signpath.io/artifact-configuration/v1">
  <parameters><parameter name="version" required="true" /></parameters>
  <zip-file>
    <pe-file path="SculptForge-*.exe" product-name="SculptForge" product-version="${version}">
      <authenticode-sign />
    </pe-file>
  </zip-file>
</artifact-configuration>
```

These two need parameters and metadata restrictions, which SignPath's free trial does not offer ("The element 'parameters' cannot
be used because the corresponding feature is not available with your current subscription type"). On the trial keep the
configurations without them (`binaries`: the `<zip-file>` with `<pe-file-set>`, the two `<include>` lines and
`<for-each><authenticode-sign/></for-each>`, no `<parameters>` and no `product-*` attributes; `installer`: `<zip-file><pe-file
path="SculptForge-*.exe"><authenticode-sign/></pe-file></zip-file>`) and leave the repository variable `SIGNPATH_PARAMS` unset:
the workflow then sends no parameters, and tools/ci/check_pe_metadata.ps1 alone keeps the product name and version right.
Once the Foundation's OSS subscription is active, paste the XML above and set `SIGNPATH_PARAMS=1` (the workflow then passes
`version`). Both together, never one without the other: a `${version}` configuration given no parameter is refused.

(No third-party DLL is shipped: SDL and every other dependency are linked into the exes. Upstream binaries must never go
to SignPath under our subscription.)

**Test signing** (a policy `test-signing` with a self-signed certificate, "Test certificate for 'SculptForge [OSS]'", looks
worse to users than unsigned): Actions > Packages > Run workflow with *sign_test* ticked, on any branch. Only a maintainer's workflow_dispatch can
do it (check_workflows.py), the notice says `Windows: test-signed (not for release ...)`, `verify_signed.ps1 -Test` accepts the
untrusted root and requires the signer, and such a run can never be promoted (not a push to staging or main;
`release.sh --stage` and `verify_staged.py` refuse the test certificate anyway).

**Only the Windows packages of a branch**, to try them on a PC: `gh workflow run packages.yml --ref <branch> -f only=windows` (one job
instead of all platforms; the run is named "Packages, Windows only, <branch>"). Such a trial build is never
attested, signed or cached (check_workflows.py). Refused on `main`, `staging` and tags, and never promotable: a release takes only staging and main pushes, and `release.yml`'s `promote_run` wants the run's green "Record checksums" job, which needs every platform.

**One-time setup in SignPath (the maintainer; the workflow only submits requests).** In the SculptForge organization:
0. Install the **SignPath GitHub App** (github.com/apps/signpath) on this repository only. Without it every request fails
   with "Failed to retrieve GitHub App token" (seen in the 11-18 dry run).
1. *Trusted build systems*: add **GitHub.com** to the organization and link it to the project. Without it the first request
   fails with "Trusted build system is not allowed to log into the organization" (seen in the 11-17 dry run).
2. *Artifact configurations* `binaries` and `installer` (the XML above, with the `version` parameter), set as the project's.
3. *Signing policies*: `test-signing` (self-signed certificate; the dry run) and the release policy (the Foundation certificate,
   *Verify origin* on, the maintainer as approver). Put the release policy's slug in `SIGNPATH_SIGNING_POLICY_SLUG`.
4. A CI user whose API token is the repository secret `SIGNPATH_API_TOKEN`, allowed to submit to both policies.
The plumbing around the signatures (verify_signed.ps1, check_pe_metadata.ps1) is exercised without SignPath or a secret by
Actions > Signing self-test (a throwaway self-signed certificate). Then the dry run: Actions > Packages > Run workflow on a branch with *sign_test* ticked (it must end `Windows: test-signed`);
only after that, and the release policy's first approved request, is `SIGNING=signpath` set on the repository.

Variables: `SIGNING`, `SIGNPATH_PARAMS` (`1` with the versioned configurations), `SIGNPATH_ORGANIZATION_ID`, `SIGNPATH_PROJECT_SLUG`, `SIGNPATH_SIGNING_POLICY_SLUG` (the release policy), optionally
`SIGNPATH_TEST_POLICY_SLUG`, `SIGNPATH_CONFIG_BINARIES`, `SIGNPATH_CONFIG_INSTALLER`, `SIGNPATH_TIMEOUT`. Secret: `SIGNPATH_API_TOKEN` (repository
secret, read only by the two signing steps, which run only when `SIGN` is true; the workflow never runs on pull requests or
`t0/**`; release.yml passes it to the `--rebuild` call of packages.yml). Pinned action, token and gating are enforced by
check_workflows.py. The intermediate artifacts are named `signing-*` (never `windows*`: job sums and verify take those
for packages) and kept one day.

## macOS signing and notarization (Developer ID)

Packages are built once and promoted, so the Developer ID signature is put on at promotion, in two release.yml jobs on
GitHub-hosted `macos-15` runners (never the self-hosted one), tags `v*` only: **`mac-sign`** (environment `release`: the
certificate) and **`mac-notarize`** (environment `testflight`: the App Store Connect key). Two jobs so that neither secret
reaches the other's job; the key is the one the iPad's TestFlight upload already uses, so nothing is copied between
environments. packages.yml and the staged packages never see a macOS secret, and cmake/MacSign.cmake stays ad-hoc (CI,
staging, every branch build). Stable releases only: dry runs and betas skip the jobs (one exception: `mac_sign_test`, below).
An ubuntu job `mac-gate` (same environment as `mac-sign`, reads only whether the first secret exists) decides whether they
run at all: with no secrets no macOS runner is used, so publish never waits for one (0.16.8: 32 minutes queued behind iPad and
branch CI to find the secrets absent).

**Secrets.** In environment `release` (the owner adds them; nobody else reads or handles the values): `MAC_DEVID_P12_B64` (the
Developer ID Application certificate "Developer ID Application: SCULPTFORGE TECHNOLOGIES LTD. (8BGN35RF53)" with its key, as a
base64 .p12) and `MAC_DEVID_P12_PASSWORD`. In environment `testflight` (already there for ios.yml): `ASC_KEY_ID`, `ASC_ISSUER_ID`,
`ASC_KEY_P8`. The team ID is read from the certificate. The .p12 must hold exactly one "Developer ID Application" identity.
**Environment setting the owner makes once:** Settings > Environments > `testflight` > Deployment branches and tags > add a
rule of type **Tag**, pattern `v*` (today it allows only the branch `main`, so `mac-notarize` is refused on a tag). That
environment also has a required reviewer: each release's `mac-notarize` waits for that approval click (like the member-release
runs), so a release waits there until it is given (the reviewer stays: the certificate and the notary key stay in two
environments, never one).

**Dormant until the secrets exist.** `mac-gate` only asks whether `MAC_DEVID_P12_B64` exists; `mac-sign`'s first step (`gate`)
asks again and every other step runs only if it does. Without it nothing runs but the notice `macOS: ad-hoc (no Developer ID
secret)`, `publish` swaps nothing, and the release is what it was before.

With the secrets, `mac-sign` (after `verify`):
1. checks the staged .dmg is the one `verify` checked (its recorded SHA-256), and imports the certificate into a temporary
   keychain (random password, masked; the keychain and the key file are removed in a final `always()` step);
2. copies the volume out and re-signs the app inside-out: every Mach-O file deepest first (libraries, Python extension
   modules, then executables, which get packaging/macos/entitlements.plist), nested bundles, then the app: `codesign --force
   --options runtime --timestamp`. Then runs the signed app (CLI and MCP smoke, the UI smoke test): the hardened runtime must
   not break it;
3. rebuilds the .dmg (same name, volume name `SculptForge`, same contents, UDZO), signs it, and uploads it as `mac-presigned-dmg`
   with its SHA-256 as a job output.

`mac-notarize` (needs `mac-sign`; never sees the certificate):
1. checks the .dmg is byte for byte what `mac-sign` signed, submits it with `notarytool submit --wait` (on a failure it prints
   `notarytool log`), staples it, and checks it the way Gatekeeper does: `spctl -a -vvv -t install` and
   `spctl --assess --type open --context context:primary-signature` on the .dmg, `spctl -a -vvv -t exec` on the app inside (both
   `Notarized Developer ID`), `codesign --verify --deep --strict`, hardened runtime and a secure timestamp present, still universal;
2. attests the signed .dmg (this run, release.yml) and uploads it as `signed-macos-dmg` (never a name `publish` would take as a
   package); the key file is removed in an `always()` step.

**Fail open** (unlike the checks that stop a release): if signing or notarization fails for any reason (a bad secret, Apple's
service, a refused environment), the release still ships with the ad-hoc .dmg exactly as before signing existed, nothing half
signed: `publish` runs whatever `mac-sign` and `mac-notarize` did and swaps only when `mac-notarize` produced the signed file,
and a refused swap changes nothing in `dist`. The job `mac-result` writes the one-line annotation `macOS signing`
(`macOS: Developer ID + notarized`, `macOS: ad-hoc (no Developer ID secret)` or `macOS: NOT SIGNED (signing X, notarization Y)`);
`release.sh` (step `status`) prints it and, for NOT SIGNED, wakes `input` once with the failed run's link.

`publish` swaps that one file in **before** the version-less copies and `SHA256SUMS.txt`, so the checksums, their signature (and
with it the update feed, which is read from them), `SculptForge-macos.dmg`, the Homebrew cask checksum and the site all carry the
signed file, all or nothing. `tools/release/verify_staged.py --replace-dmg` is the only door: `dist` must still be exactly the
recorded files, the new file must be named like the one recorded .dmg and have an attestation from release.yml in this run for
the tagged commit, and afterwards that file's SHA-256 is the only difference from the record. Nothing else is accepted.
`tools/release/check_workflows.py` (tests `release_workflows`, `release_workflows_self_test`, `release_verify_staged`) keeps the
jobs locked down: the MAC_DEVID_* secrets only in `mac-sign`/`mac-gate`, the ASC_* ones only in `mac-notarize` (besides ios.yml's
upload), secrets only as step env, the gate on every `mac-sign` step (it simulates a missing secret: any step that would still run
fails the check), cleanup, the fail-open `publish` and the ordering in it.

**Trying it before a release (`mac_sign_test`).** A maintainer's dry run on a `v*-signtest.N` tag ref signs and notarizes the
.dmg of a Packages run and publishes nothing:
`gh workflow run release.yml --ref v0.0.0-signtest.1 -f tag=<a stable commit sha> -f dry_run=true -f promote_run=<Packages run id> -f mac_sign_test=true`
`locate` refuses it unless it is a dry run on a `v*` tag ref with a `promote_run`, of a stable commit, and unless that run is a
Packages run of a push or dispatch on `main`, `staging` or `ci/**` of this repository that built every platform, and the commit signed must already be on `main` or `staging` (never a pull request or a fork's head: our
signature never goes on those). The .dmg is the run's, its sums unchecked, so it carries that run's version. A `-signtest` tag
starts no release, Android or iOS run (their tag triggers exclude it) and a non-dry run on it is refused; delete the tag afterwards.
The run's `mac-result` job fails if the signing did not work; the notarize job's log has the `spctl` output; the signed .dmg is the
artifact `signed-macos-dmg` for one day (download it and open it on a Mac to see the Gatekeeper dialog gone). The first real signed
release is the next daily cut after cto approved this change and the test run was green.

Not covered: members' betas (`publish-members`) stay ad-hoc unless the environment `member-release` gets the same secrets and a
signing job of its own. The entitlements (hardened-runtime exceptions) are `allow-jit` (WebAssembly plugins),
`allow-unsigned-executable-memory` (the bundled CPython: ctypes) and `disable-library-validation` (extension modules a user
installs); change them only with a failing signed smoke run in hand. The .mcpb bundle's `sculptforge-cli` is not re-signed.

## The script

```sh
scripts/release.sh 0.10.4 --stage                         # bump + staging (in the batch checkout)
HIGHLIGHTS=highlights.txt scripts/release.sh 0.10.4 --yes   # all steps (promote)
HIGHLIGHTS=highlights.txt scripts/release.sh 0.10.4 --from site                    # resume
scripts/release.sh 0.10.4 --only replies
```

The home page's What's New area (between the `whats-new` markers in website/index.html) is written by
`tools/guide/build_site.py` from whats-new.md: the newest three versions as cards, older ones as groups.

| step | does | skips when |
|---|---|---|
| bump | refuses without What's New, its UI test, CHANGELOG entries, the version's features block and HIGHLIGHTS; then sets the version files, CHANGELOG section and the features block's date, rebuilds the guide and the home page's What's New area, commits as islandmed (--stage: in the batch; --rebuild: pushes main; promoting: only checks main has it) | each file already at X.Y.Z |
| stage | (--stage only) scripts/merge-queue.sh staging on the bumped batch: CI there, STAGE_WITH here, main fast-forwards | never |
| check | gate 2 and every precondition of the later steps, on a clean, up-to-date main, with gh logged in as islandmed | never (read-only) |
| ci | waits for CI on main's commit and for staging's Packages run, and checks it is promotable (--rebuild: CI only) | the tag exists |
| tag | checks main is the staged commit with a promotable run, asks, then tags it and pushes the tag (this publishes) | the tag is on GitHub |
| prep | right after the tag, beside the Release build: what needs the tag but none of its assets. Release card to main, the AUR PKGBUILD (source tarball checksum), the Omarchy PR bump and the reply drafts. Soft: a failure here only prints; the later step does it again and stops if it still fails. Never the feed, home page text, AUR/Homebrew/Scoop/winget publishing or the social post | each part already done |
| release | waits for the Release run, then checks the assets and SHA256SUMS.txt | the release has SHA256SUMS.txt |
| site | update feed (version + your highlights), home page version text, pushes (only once the assets are published). The Website deploy is not waited for here: the package steps run beside it | latest.json says X.Y.Z |
| aur | packaging/arch/PKGBUILD: pkgver and the source checksum, computed by downloading the tag's tarball, and `.SRCINFO`; then, once `~/Work/.sf/aur-publish` exists (packaging/arch/SUBMIT.md), pushes both to the AUR | already at X.Y.Z with that checksum (and the AUR at X.Y.Z) |
| brew | Homebrew cask through tools/publish/setup-channels.sh, after checking the .dmg's checksum here | the cask is at X.Y.Z |
| scoop | packaging/scoop/sculptforge.json: version, url, checksum of the portable .zip (checked against SHA256SUMS.txt), pushed to main; then a copy to the islandmed/scoop-sculptforge bucket once that repository exists (ScoopInstaller/Extras updates itself from checkver once it accepts the manifest) | the manifest and the bucket are at X.Y.Z |
| winget | packaging/winget (installer, locale, version manifests) rendered for X.Y.Z by `tools/release/winget_manifest.py` (installer URL, checksum from SHA256SUMS.txt, release date), pushed to main; then to microsoft/winget-pkgs through the islandmed fork (sparse blobless clone in `~/Work/.sf/winget`, normal push): while the first PR (#464465) is open, one "Replace A with X.Y.Z" commit on its branch and a new title; once merged, a branch sculptforge-X.Y.Z off upstream master and a PR of its own (skipped when winget-pkgs or a PR has it). `SF_WINGET_DRY=1` renders into `~/Work/.sf/winget/dry/X.Y.Z` and diffs, changing nothing | never fails the release: prints `winget: why` + the manual command, and status lists it |
| omarchy | bumps the PKGBUILD on our branch of omacom/omarchy-pkgs#1800 (author islandmed noreply) | the PR is at X.Y.Z |
| replies | writes `release-replies-X.Y.Z.md`: a draft per issue named in the CHANGELOG section; posts nothing (step prep already wrote it: this step keeps it) | never |
| sitelive | waits for the Website run of the feed commit, then for the live feed (10 min) and guide (5 min); runs after the package steps, before the social post | the feed and guide are live |
| ideas | moves the ideas this release ships to Shipped (`~/Work/.sf/ship-sync.py X.Y.Z`: the queue file, the queue page's Shipped section, the idea's Discord post) from the CHANGELOG's `queue:` tokens and `#N`; never blocks | never |
| status | winget PR state (from step winget), links, reminders | never |

The highlights and What's New's words are writing: the script never invents them. It checks they exist before
tagging.

Scripting rule: under `set -o pipefail`, never end a pipe with `grep -q` or `head` (they close the pipe early and the
writer fails); capture to a variable or file first, or let grep read everything (`grep ... >/dev/null`).

## Hotfix (a patch that doesn't touch performance, without the PC suite)

```sh
HIGHLIGHTS=f scripts/release.sh X.Y.Z --stage --hotfix vX.Y.W <sha>...   # W = the last tag, Z = W + 1 (never a minor or major)
HIGHLIGHTS=f scripts/release.sh X.Y.Z --yes --hotfix                     # from that checkout: tag, publish, merge into main
```

Step `pick` makes `hotfix/X.Y.Z` from the tag and `cherry-pick -x`es each `<sha>` (already on origin/main: T0, READY, rows); a conflict or a sha not on main stops it, nothing is resolved by hand.
`tools/release/hotfix_eligible.py` allows only the iOS/Android shell, UI and strings, tests/ui, docs, notes, store text and site files (DENY wins: engine, renderer, I/O, AI, link, Python, shaders, brush/asset data, build files, dependencies, workflows; anything unlisted is out) and names each offending path with "use the full train".
Every other gate runs on the hotfix head (bump with CHANGELOG from the picked notes, T0 full, staging's full CI and Packages); only the PC suite is skipped, recorded as "hotfix: PC suite skipped (eligible: N files, all allowlisted)" in the stage output and `~/Work/.sf/state/hotfix/X.Y.Z.txt`, and main does not move.
The promote tags that commit, then step `merge` lands the branch on main with `--no-ff` (only release paperwork may differ): the tag is main's ancestor, the next train is X.Y.(Z+1).
The picks must carry the What's New section for X.Y.Z (docs are allowlisted: land it on main, pick it too), and the tag W must itself contain this tooling.

## Betas (members only)

A beta is the next release, published early for members (Member and Studio; docs/design/release-train.md §1). Since
0.11.1 betas are not public: they go to the private repository sculptforge/sculptforge-insiders (org sculptforge).
Members get read access through the org team `insiders` (closed, `pull` on that repository only): member onboarding
adds each paying member's confirmed GitHub username to the team and removes it when the membership ends.

```sh
scripts/release.sh 0.12.0-beta.1 --yes                      # a beta (also 0.12.0-rc.1)
HIGHLIGHTS=highlights.txt scripts/release.sh 0.12.0 --yes   # later: the stable release, on main as it is then
gh api -X PUT orgs/sculptforge/teams/insiders/memberships/USERNAME -f role=member   # by hand, if ever needed
```

Members get access **only** through the team, which has `pull` (read: download releases, nothing else); never add
them as collaborators, never `push`, `maintain` or `admin`. Org settings: base permission none, members can't create
or fork repositories. Check with `gh api orgs/sculptforge/teams/insiders/members --jq '.[].login'` and
`gh api orgs/sculptforge/teams/insiders/repos --jq '.[]|.full_name+" "+.role_name'` (only `sculptforge-insiders read`).

Steps for a beta: `bump check ci tag release status` (no `prep`, no `sitelive`).

- **bump** writes the note fragments into CHANGELOG `[Unreleased]` and What's New `0.12.0` (date stays `unreleased`), and
  saves their testers bullets to `release-testers-0.12.0-beta.1.md` first. It sets CMakeLists.txt to
  `VERSION 0.12.0` and `set(SCULPTFORGE_PRERELEASE "beta.1")`. The app reads "0.12.0 Beta 1" in the title bar and
  About; packages are named `SculptForge-0.12.0-*`. CITATION, rez, metainfo, the CHANGELOG section and the home page
  stay at the stable release (`build_site.py` leaves the home page alone while a prerelease is set).
- **check** checks CMakeLists.txt (version and prerelease), the guide, the DPI manifest (the DPI UI tests are CI's: step **ci** waits for them, nothing is built here; only `--rebuild` still builds), the workflows (below, "Secrets"),
  that the `member-release` environment has the `INSIDERS_REPO_TOKEN` secret and that gh can see the private repository. A beta skips the site/AUR/Homebrew/Omarchy
  checks.
- **tag / release**: `v0.12.0-beta.1` (the tag is public, like the source). release.yml checks that the tag equals the
  version plus the prerelease, then its job `publish-members` waits for the maintainer's approval (one click in the
  run, or `gh run view`), publishes a **pre-release in sculptforge/sculptforge-insiders** with
  `INSIDERS_REPO_TOKEN` (a fine-grained token for that repository only, Contents: read and write), and posts it in
  #members (`DISCORD_MEMBERS_WEBHOOK`). Nothing is published in the public repository, and the update feed is
  untouched: the app's Preview channel offers only what the feed names.
  After the release is complete, `release_apk` adds the Android APKs (arm64-v8a, x86_64) from the android.yml run of the
  tag to that private release, with `SHA256SUMS-android.txt` (the signed `SHA256SUMS.txt` is left alone). They are signed
  with the permanent Android key by the job `android-release-sign` (environment `android-release`, tags `v*` only, the
  owner approves each run; secrets ANDROID_KEYSTORE_B64 and ANDROID_KEY_PASSWORD, read by that job alone), and
  `scripts/android-verify.sh` checks every APK against the pin in `scripts/android-cert.sha256` in the job and again
  before the upload (a mismatch uploads nothing). A machine without an apksigner (the laptop has no Java) trusts the signing
  job's own record instead: after `android-verify.sh` passes, the job writes `VERIFIED-SHA256SUMS` (`sha256sum *.apk` plus
  a `cert <pin>` line) into the same artifact, and `release_apk` accepts the APKs only when the run is android.yml's push
  run of the tag's commit and tag, the job `Sign the release APKs` succeeded, the cert line is the pin at the tag, and every
  APK's hash matches with none unlisted and none missing; otherwise `REFUSED`, nothing uploaded. A tag built before the
  manifest (v0.14.7, v0.14.8, v0.15.0): `gh workflow run android.yml --ref main -f verify_tag=vX.Y.Z` (release_apk starts it
  when none exists) re-runs `android-verify.sh` on that tag's signed artifact and uploads the manifest as
  `sculptforge-android-verified-<tag>`, accepted from a successful run on main under the same checks. **Off by default:**
  Android ships through Google Play only (owner 12-05 22:50; the public `.apk` files were deleted from the releases), so
  `release_apk` prints one line and uploads nothing unless `SF_APK_PUBLISH=1`, the one switch to turn back on when the
  `.apk` carries the membership gate. On, a stable release gets the APKs on its own release in the same private repository
  (made when missing), never the public release, and #members gets the link. No run, a red run, a run still waiting for the
  approval, expired artifacts (14 days) or a failed upload is a warning and the release ships without them (approve the
  deployment, then `--only release` adds them; never `--from release` on an older tag: it re-runs the site and feed steps).
- **status** prints the private release link, the invite command and the testers checklist (post it in #members).
- No site, feed, AUR, Homebrew, Omarchy, winget or issue replies for a beta.

### A beta from a branch

For code members may try that is not on main (12-23: the preview of the new brush work). Main keeps going without it, and a stable release may run
beside it. The branch, its history and the tag are public, like any source.

```sh
git worktree add -b beta/0.17.0-beta.1 ../beta-0.17.0 <the tested commit>    # its full T0 and ci.yml with full=true are green
git merge v0.16.24                                                           # when a stable release came out since (only its paperwork is new)
scripts/release.sh 0.17.0-beta.1 --on-branch --yes                           # bump check ci tag release status, from that worktree
```

- The checkout is on `beta/X.Y.Z-beta.N`, contains the newest stable tag and has a higher version than it (members' apps would be offered the
  stable release otherwise). The bump is committed there and pushed only as part of the tag. Main is never pushed, no lock or `hold-main` is taken.
- Steps **ci** and **tag** want a green full matrix (tools/ci/full_reuse.py) on exactly this tree, or on a commit before it that differs only by
  release paperwork. There are no staged packages: release.yml builds them from the tag (about 40 minutes), smoke-tests and publishes as above.
- Input's go (`batch-go/0.17.0-beta.1`) is asked for as for every tag, and `~/Work/.sf/private-tree.sh` must exist and pass the commit (the tag publishes the branch's whole history).
- To keep the preview for the next stable release, its branch lands on main the normal way; the beta's bump commit never does.

### A public beta

`scripts/release.sh X.Y.Z-beta.N --on-branch --public --yes`: a beta from a branch, for everybody. Its page is a pre-release of this repository,
never `latest`; feed, site, stores, package managers and Discord stay as they are, so stable users are offered nothing.
- Its six files say which beta they are: `SculptForge-X.Y.Z-beta.N-x86_64.AppImage` (the packages themselves carry the plain version; the job
  `publish-beta` names them). A members' beta keeps the plain names: the one-click update asks for those.
- The tagged commit carries `packaging/public-beta-notes.md`: the first line is exactly `<!-- public beta X.Y.Z-beta.N -->`, the rest is the
  release text, approved by the owner. Flag and file must agree; a file that names another version leaves the tag a members' beta.
- Only files that sit beside the stable app go out: the portable .zip, the .dmg, two AppImages, two .tar.gz, and the signed checksums.
- To save the build from the tag, push the bumped commit to `staging` (packages) and dispatch ci.yml there with full=true: the tag then
  publishes those very packages. A later change of the notes file alone needs neither again. The .dmg is ad-hoc signed, as every beta's.
- Taking it back: `gh release edit vX.Y.Z-beta.N --draft=true` hides the page.

**Promoting** is the normal stable release of `0.11.0`. Its bump clears `SCULPTFORGE_PRERELEASE`, so it is a new commit
after the beta's. Step `site` removes any older `channels.preview` entry (from the public betas before 0.11.1). In the
app, Preview never offers anything older than stable. The beta's tag doesn't get in the way: stable releases take
the guide from the newest tag without a `-` (pages.yml). A second beta is `0.12.0-beta.2`.

### Secrets (the members' publishing path)

What keeps the insiders token from leaking; `tools/release/check_workflows.py` (run by release.sh check and ctest
`release_workflows`) fails when the workflow side of it breaks.

- `INSIDERS_REPO_TOKEN` exists only as a secret of the environment **`member-release`**, never at repository level:
  deployment only from tags `v*`, required reviewer islandmed (self-review allowed: solo maintainer). Only release.yml's
  `publish-members` uses it; a workflow_dispatch from a branch can't. It is a fine-grained token with resource owner
  **sculptforge**, only sculptforge-insiders, Contents: read and write, 1-year expiry. Set or rotate (never echo it):
  `wl-paste -n | gh secret set INSIDERS_REPO_TOKEN --env member-release -R islandmed/SculptForge`.
  (The daily-drop workflow and the preview-build workflow were retired with the Insider tier; betas are the members' builds.)
- member-requests.yml's `publish` job is the only other user, also in `member-release` (one approval a month); it
  runs from `main`, so the environment's deployment rule lists `main` besides tags `v*`. Its `public` job, which
  writes the `packs` branch, has no environment and never sees the token.
- release.yml: top-level `permissions: contents: read`; `publish-members` reads only, runs only for betas, and passes
  the token as an env var to its one publishing step; every `uses:` pinned to a full commit SHA with the version in a
  comment (update by resolving the new tag: `gh api repos/OWNER/REPO/git/ref/tags/vX.Y.Z --jq .object.sha`); checkouts
  don't persist credentials; no `set -x`.
- Third-party actions: the repo's Settings > Actions allow-list refuses any action not on it, and the run dies at startup
  (play.yml, 12-06). `.github/allowed-actions.txt` mirrors that list; check_workflows.py fails any `uses:` in a workflow or
  composite action that is neither local, GitHub-owned (`actions/*`, `github/*`) nor on the list, and any not SHA-pinned.
  A `pending-owner:` line warns without failing (the action is used, the owner hasn't allowed it yet). Only the owner
  edits the setting; then the line goes into the file. The lint never calls the GitHub API.
- No workflow uses `pull_request_target`; fork pull requests get no secrets (GitHub's default for `pull_request`), and
  every outside contributor's run waits for approval.
- Repository: secret scanning and push protection on, Dependabot alerts and security updates on, the default workflow
  token read-only, Actions may not create or approve pull requests.
- sculptforge/sculptforge-insiders: private, members only through team `insiders` (`pull`), ruleset on `main`: no force
  push, no deletion.

## Integration releases (Blender add-on, Maya script)

They have their own versions and ship when they change, not with the app (docs/design/release-lanes.md §2):
`version` in `addons/blender/sculptforge_bridge/blender_manifest.toml` (and `bl_info`), `__version__` in
`integrations/maya/sculptforge_maya.py`. To release one, land the version bump on main like any change (notes in
`changes/<branch>.md`), then the release coordinator tags that commit:

```sh
git tag blender-v1.1.0 origin/main && git push origin blender-v1.1.0     # or maya-vX.Y.Z
```

`.github/workflows/integrations.yml` checks the tag is on main and matches the file, runs the checks, signs
SHA256SUMS.txt with the release key exactly like an app release (`tools/release/sign_sums.sh`, job `sign` in the
environment `release`; the add-on runs inside people's Blender and Maya, so it gets the app's trust), re-checks the
signature against the key compiled into the app, publishes the zip(s), SHA256SUMS.txt and its .sig as a GitHub release
of that name (never "latest": that stays the app), and redeploys the website, whose download links then name it (pages.yml, "Integration downloads": every site download link, the app's too, names the versioned file of its release, `tools/release/site_download_names.py`; the Maya zip is `sculptforge_maya-X.Y.Z.zip` plus a version-less copy). Each app release still carries the
add-on and the script as they are on its commit. Compatibility is the bridge manifest's `version` (`VERSION` in
`bridge_protocol.py` and the Maya script; the app checks it in src/io/BlenderBridge.cpp): raise it only for a change the other
side can't read, and both sides already say "update SculptForge" / "update this script" for a newer one.

One-time setting (the maintainer, GitHub > Settings > Environments > release > Deployment branches and tags): besides
`v*`, allow the tags `blender-v*` and `maya-v*`. Until then job `sign` is refused and nothing is published (never
unsigned). `tools/release/check_workflows.py` keeps integrations.yml locked down like release.yml.

## MCP registry (by hand, the maintainer's account)

Each release carries the Claude Desktop bundles (`SculptForge-<version>-<os>.mcpb`, tools/release/build_mcpb.py,
built and run by packages.yml) and `server.json` describing them (tools/release/mcp_server_json.py). To list the
version in the official registry (registry.modelcontextprotocol.io): download that `server.json`, then
`mcp-publisher login github` (as islandmed) and `mcp-publisher publish server.json`. Nothing is submitted
automatically.

## Membership upkeep (by hand)

- **Founding Members:** `website/founding.json` (`limit` 100, `taken`, `names`). Founding is for **yearly** members only
  (owner 12-08): onboard.py gives the next number (and the Founder role) to a yearly Member while places are left, a monthly
  member gets none until they switch to yearly, and the first 25 keep theirs whatever they pay. `taken` + 1 with it, and their
  name in `names` only if they want it listed. The website's
  counter and Members page read it live; the app compiles it in (Help > About, and the membership card's founding
  note, which stops once `taken` reaches `limit`).
- **Monthly challenge results:** on the 1st, when the winner is announced (submissions close on the 27th, vote until the end of the
  month in a Discord poll; `~/Work/.sf/challenge.py` on sf-challenge.timer runs it, ties go to the coordinator), add
  `"challenge": {"id": "YYYY-MM", "title": "<theme>"}` to `website/latest.json` (push main; the site deploys). The
  app's daily update check reads it once per id: the small membership card's challenge moment ("The <theme>
  challenge results are in, on Discord").
- **The membership card's honest line (optional):** `website/latest.json` may carry
  `"support": {"funded_this_month": ["<what members funded>", ...], "founding": {"taken": N, "limit": 100},
  "member_requests_this_release": N}` (any part may be left out). The app's daily update check keeps it, and the small
  card shows one true line from it in turn ("Members funded this month: ...", "Founding Members so far: N of 100...",
  "N changes in this release were members' requests."); without the block the card keeps its usual Founding Members
  line. Only real numbers: `founding` from `website/founding.json`; `member_requests_this_release` is automatic: the bump counts the fragments with
  `member_request: true` (`assemble_notes.py X.Y.Z --member-requests`) before it deletes them, and the feed step writes the
  number (and drops last release's when there are none).
  Never anything that reads as urgency.
- **Member Requests:** each approved request goes into sculptforge/sculptforge-insiders as
  `requests/YYYY-MM/<slug>/request.json` + its file (+ `preview.png`), `"approved": true` once the requester has
  OK'd the preview (format: `tools/member-requests/requests.py`). On the 1st, member-requests.yml packs last month's,
  waits for the `member-release` approval, releases `requests-YYYY-MM` there, posts in #members, and schedules the
  pack in the public listing (`packs` branch) for a month later.

## Studio builds

A Studio member's build is public SculptForge at a pinned tag with the studio's profile baked in (docs/guide/studios.md
"Your studio build"; src/core/StudioProfile.h). The code is the public, GPL code; only the studio's own files are
private, in one private repository per studio.

```
<private org>/studio-<id>          private; the studio's IT invited with permission=pull
  studio/studio.json               the profile (tools/studio/check_profile.py checks it)
  studio/packs/<id>.sfpack         brushes, alphas, Lit Spheres, keymaps, macros (made with File > New Pack)
  studio/ui.json, studio/logo.png  first-start interface settings, branding
  .github/workflows/release.yml    tools/studio/studio-release.yml, copied
```

- **Build:** Actions > Studio release > Run workflow with the tag (the current release, or the studio's LTS line). It
  checks out islandmed/SculptForge at that tag and the studio repo, runs `check_profile.py`, builds with
  `-DSCULPTFORGE_STUDIO_PROFILE=studio/studio.json` (the profile is compiled in, the folder is installed as
  `share/sculptforge/studio`), packages Linux tar.gz and Windows zip, and publishes a private release in the studio
  repository with `SHA256SUMS.txt` and `SHA256SUMS.txt.sig`. Add macOS when a studio asks for it.
- **Signing:** the same key as public releases. `UPDATE_SIGNING_KEY` is a secret of the environment `studio-release` in
  each studio repository (required reviewer islandmed; never at repository level); `tools/release/sign_sums.sh`
  refuses a key that isn't the app's `kUpdatePublicKeyHex`. Give the studio's IT the public key as a PEM to check
  installers offline.
- **Updates:** the build reads only `updates.feed` / `updates.mirror` from its profile. For each new studio release,
  write a `latest.json` (the public feed's format, core/UpdateCheck.h) to the studio's channel; the studio copies it to
  its mirror when it wants to move. One-click update stays off in studio builds (it downloads only public releases).
- **Security fixes:** backported only to the current release and ONE LTS line (`lts/X.Y` branches, tagged
  `vX.Y.Z`); every studio is on one of the two. Rebuild each studio on the new tag the day the fix ships.
- **Privacy:** a studio's files never go into public builds, packs or the public repository, and are never run (data
  only). Studio mode is tested: `ctest -R studio` (no request or socket leaves the machine).

## Python package (PyPI)

`pip install sculptforge` (pyproject.toml, docs/guide/python-package.md). packages.yml job **wheels** builds the engine-only
wheels with cibuildwheel: CPython 3.12-3.14 on Linux x86_64 and aarch64 (manylinux_2_28), macOS universal2 (11.0+)
and Windows x64, each installed in a clean environment and tested there (`pytest tests/python`), attested like every
package; job **wheel-sums** records their SHA-256 (staged-sums-wheels). Both are `continue-on-error`: a red wheel never
holds the app's release, it only means no Python package for that version.

The release page carries the wheels too: job **verify** checks them against staged-sums-wheels and their
attestations, and **publish** re-checks them and adds them to `dist/`, so they are in SHA256SUMS.txt and its signature
(`pip install <wheel link>`). A run without wheel checksums releases the app without wheels, with a warning.

release.yml job **pypi** runs after the GitHub Release, for stable tags only, while the repository variable
`PYPI_PUBLISH` is `true`: it re-checks the wheels against the recorded checksums and attestations
(verify_staged.py), uploads to TestPyPI, installs from there in a clean venv and runs a sphere, removes TestPyPI's `*.publish.attestation` files
(the upload action refuses to start beside them), then uploads to PyPI.
Trusted Publishing: no token anywhere; the job is in the GitHub Environment `pypi` (deployment: tags `v*` only) and
reads no secret (check_workflows.py). Versions are the app's; a version on PyPI can never be replaced, only yanked
(pypi.org > project > Manage > Releases): fix forward in the next point release.

One-time setup (the maintainer's account): on pypi.org and test.pypi.org, **Your projects > Publishing > Add a new
pending publisher**: PyPI project name `sculptforge`, owner `islandmed`, repository `SculptForge`, workflow
`release.yml`, environment `pypi`. In GitHub, **Settings > Environments > pypi**: deployment branches and tags, tag
rule `v*`. Then `gh variable set PYPI_PUBLISH --body true`.

## When a step fails

The script stops with a line starting `fix:` and the exact command to resume (`--from <step> --yes`, with this run's
HIGHLIGHTS and BUILD_DIR). Fix that one thing, then resume. A CI or Packages run that failed on an HTTP 5xx download
is rerun once by step `ci` before it stops (the downloads themselves retry and are cached: cmake/Fetch.cmake,
tools/ci/fetch.sh). Every step checks what is already done first, so re-running is always safe. Fix problems as they come;
don't pile them up for later.

| failure | do |
|---|---|
| bump/check: What's New, its features block, its test or HIGHLIGHTS missing | write it, commit, push main (or pass HIGHLIGHTS), run again |
| check: a version file missing | run step bump (`--only bump`), then resume from check |
| ci: a CI or Packages job failed | runner hiccup (network, a timeout): `gh run rerun <id> --failed`. Real failure: fix on a branch, merge, start from check |
| release: a smoke test failed | the package is broken: fix on main, delete the tag (`git push origin :vX.Y.Z; git tag -d vX.Y.Z`), release again |
| ci/tag: no promotable staging run | stage again (`--stage` in the batch), or a runner hiccup: rerun it; or `--rebuild` |
| release: verify refused | something differs from what staging built: investigate before anything else; never skip it |
| release: publish failed after smoke passed | `gh workflow run release.yml --ref vX.Y.Z -f tag=vX.Y.Z` (on the tag: the `release` environment takes only tags; it promotes the same packages) |
| site: live site still old | check the Website workflow (`gh run list -w pages.yml`) and re-run it |
| omarchy: the PR merged or closed | open a bump PR there and update `OMARCHY_PR` in the script |

**Trying the pipeline without releasing:**

```sh
gh workflow run release.yml -f tag=vX.Y.Z -f dry_run=true
```

A dry run from a branch builds the packages (the --rebuild path) and runs `verify` on them. Add
`-f promote_run=<Packages run id>` to smoke-test the packages of any Packages run instead (unverified). A dry run never
publishes.

## Runners

The build and test jobs run on GitHub's standard runners: free and unlimited for this public repository, up to
20 jobs at once (5 macOS). To move them to other runners (bigger GitHub runners, or a provider's), set repository
variables. No workflow edit is needed, and deleting a variable goes back to the default.

| variable | used by | default |
|---|---|---|
| `SF_RUNNER_LINUX` | CI Linux x86_64, VFX and Blender jobs, Flatpak x86_64, Linux smoke tests | `ubuntu-24.04` |
| `SF_RUNNER_LINUX_ARM` | CI Linux ARM64, arm64 VFX and Flatpak, arm64 smoke test | `ubuntu-24.04-arm` |
| `SF_RUNNER_LINUX_OLD` / `SF_RUNNER_LINUX_OLD_ARM` | the .deb / AppImage builds (older glibc on purpose) | `ubuntu-22.04` / `ubuntu-22.04-arm` |
| `SF_RUNNER_MAC` | CI macOS, the .dmg build and smoke test | `macos-15` |
| `SF_RUNNER_WIN` | CI Windows shards, the Windows build and smoke test | `windows-2022` |

Set one with `gh variable set SF_RUNNER_WIN -b <label> -R islandmed/SculptForge`, or under Settings > Secrets and
variables > Actions > Variables.

Some jobs always stay on GitHub's own runners: the ones that read the repository's change list (CI `changes`,
Release `locate`), the required-check result jobs, and `publish`, the only job with a token that can write. Build
and test jobs get no secrets, only a read-only token, so a third-party runner holds nothing that can change the
repository.

## The plugin runtime (every release)

Plugins run in wasmtime (docs/design/plugins.md), the one dependency that is a security boundary. Before each
release: if the upstream watch reports a newer wasmtime (or it has a security advisory), set `SF_WASMTIME_VERSION`
in cmake/Fetch.cmake, replace the five `SF_PIN_wasmtime_*` SHA-256s (`sha256sum` of each `*-c-api.tar.xz` / `.zip`
from its GitHub release), the Flatpak manifest's two wasmtime sources and the version in THIRD_PARTY_NOTICES.md and
packaging/upstream.json, then run the plugin tests (the `plugin_` cases of the test binary) and tests/ui/plugins.sfui.
A security advisory doesn't wait for the train: it ships as its own fix release.

