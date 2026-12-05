# F-Droid

Draft metadata for listing SculptForge on [F-Droid](https://f-droid.org): `org.sculptforge.app.yml` (goes to
fdroiddata `metadata/`) and `srclibs/*.yml` (goes to `srclibs/`, unless fdroiddata already has them). The listing text,
icon and changelogs are in `fastlane/metadata/android/en-US/` in this repository. The audit and the reasoning are in
[docs/design/android-stores.md](../../docs/design/android-stores.md).

Nothing here is submitted. Steps for the owner (an account and a merge request are a sign-up, so agents stop here):

1. Create a GitLab.com account (the company's, with a shared mailbox) and fork
   <https://gitlab.com/fdroid/fdroiddata>.
2. In the fork: copy `org.sculptforge.app.yml` to `metadata/` and `srclibs/*.yml` to `srclibs/` (skip a srclib that exists).
3. Check it the way F-Droid does (needs the `fdroidserver` package and its build server image, or just push and read the
   merge request's CI): `fdroid lint org.sculptforge.app`, `fdroid rewritemeta org.sculptforge.app` (commit what it
   changes), `fdroid build -v -l org.sculptforge.app`.
4. Open a merge request against fdroiddata (template: "New app"); fill the checklist honestly: licence GPL-3.0-or-later,
   built from source, no proprietary dependencies, no tracking. Anti-features: none (the store build has no network
   permission). Reviewers answer in the merge request within days to weeks; answer each point there.
5. Tell the engineer on the Android lane what they asked for; build fixes are ours (`scripts/android-build.sh --store`).

Each release, until `AutoUpdateMode: Version` is possible: a new `Builds:` entry (`versionName`, `versionCode`
= major * 1,000,000 + minor * 1,000 + patch, `commit: vX.Y.Z`) and `CurrentVersion*`, and
`python3 tools/android/fastlane_changelog.py X.Y.Z` for the changelog file (release.sh has no step for either yet).

## What F-Droid installs

A store APK (`scripts/android-build.sh --store`): arm64-v8a and x86_64, no permissions at all, no update check (F-Droid
updates it), no payment links. It is signed with F-Droid's key, so it can't be updated over a sideloaded SculptForge or the
other way round (Android: uninstall first, and copy projects out of `Android/data/org.sculptforge.app/files/Projects`).
To publish our own signature on F-Droid's APK instead (one key everywhere), the build must be reproducible; see the
design doc, "Reproducible builds".
