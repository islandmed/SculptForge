---
changed: Repo tooling only: Play release notes, the Play upload check and the first-release steps. No app change.
---
Reviewers: tools/android/fastlane_changelog.py keeps the text after an "Android:" label (0.15.8's notes were three bare "• Android" lines) and fails (also in release.sh's check step) on a note line that is only a label; scripts/android-play-upload.py production --status draft (play.yml's status input now covers Production) for an app with no published release; docs/design/android-play-ci.md has the workload identity condition (environment, repository id, owner id) and the first-release steps, and check_workflows.py checks the page for it. Fake-API and unit tests; the real Play API is never called.
