---
tour: none (CI only)
changed: **Android**: a release that reaches Google Play no longer stops for want of its store release-notes file; the notes are made from the release's own changelog, and every release now carries that file.
---
Play release workflow only (.github/workflows/play.yml job guard "Release notes", artifact sculptforge-play-notes -> publish; scripts/release.sh
step bump writes changelogs/<code>.txt and step check --check/--lint it; paperwork_only.py allows the file; check_workflows.py rules + self-tests;
tests/android_fastlane_changelog_test.py runs the guard step on a tag with, without and with a bad notes file). 16003-16005.txt added for the record.
Retro 120 (0.16.5's Play run died: no 16005.txt in the tag). A dispatch on an existing tag runs THAT tag's play.yml, so this holds from the next tag on.
