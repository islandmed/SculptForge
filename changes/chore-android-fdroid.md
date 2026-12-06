---
whats_new: **Android**: the app's native libraries now run on phones and tablets that use 16 KB memory pages (Android 15 and newer on recent hardware).
added: **Android store builds**: `scripts/android-build.sh --store` (F-Droid) and `--play` (an Android App Bundle for Google Play) build the app with no update check, no payment links and no permissions at all, from sources on disk without downloading anything (`--deps`). F-Droid metadata and the store listing text are in `packaging/fdroid` and `fastlane/`; the audit, the signing design and the Play answers are in `docs/design/android-stores.md`. The sideloaded APK is unchanged, apart from no longer carrying the build machine's source folder path.
changed: **Android**: the native libraries are linked for 16 KB memory pages (Google Play requires it for Android 15 targets; recent phones can run with 16 KB pages).
testers:
  - Android 15 or newer (a Pixel 8 or newer with the 16 KB option on, or the emulator's 16 KB image): install the APK, open a starter mesh, sculpt a stroke; it starts and draws.
---
Nothing was built on the author's machine (no SDK or NDK there): android.yml's `store` job and the `reproducible` dispatch are the first builds.
