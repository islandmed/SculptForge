# Monthly Member Pack: how a member's app gets it (design note; no network code until it is approved)

**Ask:** approve Phase 1 below (a user-clicked "Get this month's pack" on the Library shelf that reuses the member-builds
sign-in, its token and its signed-download path). **No new endpoint, port, host, credential or background job.** Phase 0 already
works and ships with this branch.

## What exists and what each gives us

| Mechanism | Member-gated? | Fit for a pack |
|---|---|---|
| Private repo `sculptforge/sculptforge-insiders` releases, read with the member's GitHub device-flow token (`core/MemberBuilds.h`: Contents: read, token sent only to `isMemberApiUrl` / `isMemberAssetUrl`), assets verified by the signed `SHA256SUMS.txt` (`core/SelfUpdate.h`) | yes (org team "insiders") | **best**: gate, host, token scope and signature check are all there |
| Member Worker (`services/member-worker`: Android token, `/v1/apk` signed 5-minute link) | yes | would need a new `/v1/pack` route = new surface (owner deploys the Worker) |
| Public feed `latest.json` | no | not a gate |
| The members' channel / members page: the file by hand, then **Install Pack...** | yes (people) | works today, no code |

## Plan

**Phase 0 (this branch, no network):** the pack is a normal `.sfpack` with `channel: "insider"`, id `member-pack-N`. The members
post it in the members' channel; the shelf tells a member where to find it and has a working **Install Pack...** (the existing
review screen: what is inside, credit, license; nothing installs before the click). Desktop, tablet and phone all work.

**Phase 1 (cto decides): a "Get this month's pack" button on the shelf, desktop members signed in for member builds.**
1. Each month's pack is one release in `sculptforge-insiders` with the tag `pack-N` and three assets: `member-pack-N.sfpack`,
   `SHA256SUMS.txt`, `SHA256SUMS.txt.sig` (the same signing step as builds, the same key).
   `parseMemberReleases` already skips any tag that is not `v<version>` (`MemberBuilds.cpp`), so a `pack-N` release is invisible to
   the update check, and no build ever sees it as an update.
2. Click only (never in the background, never at start): the app reads the release list it already reads
   (`kReleasesUrl`), picks the newest `pack-N` not yet installed, downloads its three assets through the existing
   downloader (`isMemberAssetUrl`, token header on those URLs only), verifies the signature and the SHA-256 exactly as for a build,
   then hands the file to `reviewPackFile`: the member still sees the review and clicks **Install**.
3. New code is the client half only: find the `pack-N` release, name the assets, call the existing verify and review. The reader
   (`core/Pack.cpp`) keeps its limits (128 MB archive, hostile-input checks); we also refuse a pack over 20 MB here.
4. Failure modes say one plain line (not signed in, no pack yet, offline, bad signature) with a retry button; nothing polls.
5. Cost: publishing each pack is one member-release run (the owner's approval, as for a member build), no new secret.

**Phase 2 (only if wanted, owner deploys): Android and iPad members.** Store builds have no GitHub sign-in (their membership is the
store's, or the Android member token). Options: keep Phase 0 for them, or a `/v1/pack` route beside `/v1/apk` (a signed 5-minute
link behind the member token, hourly counts only). Not recommended before Phase 1 proves the monthly rhythm.

## What a non-member sees

The shelf card **"Members get a new pack each month"** (brushes, alphas, materials made by SculptForge, with the artist's credit;
"sculpting itself stays free for everyone") and two working buttons: **See membership** (the existing tagged page) and **I'm already
a member** (the existing sign-in). A store build shows the line and "It comes with the membership you hold in this app" and names no
website link (`kSiteMembershipShown`). The one-time app unlock gets none of it. Never a dead button, never a locked tool.

## Honest limits (as in `docs/pack-format.md`)

- No DRM: `channel: "insider"` is a label. Delivery is the gate, not the file; a member can share a pack. Pack 1 is CC-BY-4.0, and the
  generator is in the repo, so the value of membership is the monthly curated delivery and credit, not secrecy. (Owner call: a stricter
  license text would not stop copying either; the pack's license line is the one place to change it.)
- A lapsed member keeps what they installed (data only); they just stop getting new packs.
- Packs hold no code: nothing in one runs (macros ask first; plugins are sandboxed and none are in pack 1).

## Decisions wanted from the cto

1. Phase 1 as written (release tag `pack-N`, same signing, click-only)? 2. Same signing key as builds, or a separate pack key
(recommend the same: one trust root, one ceremony)? 3. Phase 2 later, yes or no?
