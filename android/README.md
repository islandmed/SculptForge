# SculptForge for Android (early)

The same app as on the desktop, built for Android tablets and phones (arm64, Android 9 or later, OpenGL ES 3.2).
Milestone 1: it installs, opens a starter mesh, sculpts with a finger or a stylus (pressure), navigates with two
fingers, undoes, and saves and opens projects. A tablet layout of its own comes next.

## Build

```sh
scripts/android-build.sh                 # build-android/SculptForge-X.Y.Z-android-arm64-v8a-test.apk
scripts/android-build.sh --debug         # with debug info in the native code (ndk-stack)
scripts/android-build.sh --unsigned      # for scripts/android-sign.sh
scripts/android-build.sh --abi x86_64    # Intel/AMD Chromebooks and the emulator
```

It needs the Android SDK (`ANDROID_HOME`, platform 35 and build-tools), an NDK, Java 17, CMake, Ninja and Gradle;
GitHub's Ubuntu runners have them all, and `.github/workflows/android.yml` builds the APK on every push that changes
the Android side. What it does: CMake with the NDK's toolchain builds the app as `libmain.so` (with `SDL3` beside it),
then the Gradle project here wraps it with SDL's Java activity (copied from the SDL release the build fetched, so the
two always match).

## Store builds (Google Play)

`scripts/android-build.sh --store` builds the store APK (the build F-Droid would have used; F-Droid is dropped, Android ships through Google Play for members) and `--play` the Android App Bundle for Google Play: no update check
(the store updates the app), no payment links, no permissions at all (`src/store/AndroidManifest.xml` removes INTERNET), unsigned.
`--deps DIR` builds from SDL, ImGui and GLM sources already on disk instead of downloading them. The listing text is in
`fastlane/metadata/android/en-US`, the audit, the signing design and the Play answers in
[docs/design/android-stores.md](../docs/design/android-stores.md). android.yml's `store` job builds both on every Android change.

## Devices we test on

The big tablet makers, their pens and their graphics, so every family is covered by at least one tester:

| Maker (families) | Pen | Graphics | Notes |
|---|---|---|---|
| Samsung (Galaxy Tab S, Tab S FE, Tab A) | S Pen (EMR: hover, side button, no eraser end) | Adreno (Snapdragon), Xclipse/Mali (Exynos) | DeX desktop mode: windows, keyboard and mouse, density changes |
| Lenovo (Tab P, Tab M, Yoga Tab, Legion Tab) | Precision Pen (AES / USI) | Mali/PowerVR (MediaTek), Adreno | budget Tab M models are the floor tier |
| Xiaomi / Redmi (Pad) | Focus / Smart Pen | Adreno, Mali (MediaTek) | HyperOS kills background apps fast: the background save matters |
| OnePlus / OPPO / Realme (Pad) | Stylo | Mali/Immortalis (MediaTek), Adreno | |
| Google (Pixel Tablet) | USI 2.0 pens | Mali (Tensor) | stock Android: the reference |
| Amazon (Fire HD, Fire Max) | none (fingers) | Mali | Fire OS: no Google Play, sideload works; the lowest memory |
| Honor / Huawei (Pad, MatePad on Android/EMUI) | Magic-Pencil / M-Pencil | Mali, Maleoon | HarmonyOS NEXT can't run APKs |
| Chromebooks (Intel/AMD and ARM) | USI pens | Intel/AMD (x86_64 APK), Mali/Adreno | free-form windows, keyboard and trackpad |

Every pen arrives as Android's stylus input (pressure, tilt where the pen has it, hover where it has it, the side
button); a pen without an eraser end (S Pen) erases with its side button once the tablet layout maps it. All of them
need OpenGL ES 3.2, which every tablet of these families since about 2018 has.

## How the desktop code runs here

- **Drawing:** OpenGL ES 3.2 (`SCULPTFORGE_GLES`). The shaders stay written once as GLSL 3.30 and `src/render/GL.cpp`
  compiles them as GLSL ES 3.20; the four desktop-only calls have stand-ins there. Wireframe draws filled for now.
  `cmake -DSCULPTFORGE_GLES=ON` builds the same path on a Linux desktop (Mesa), to test it without a device.
- **Files:** settings, the log, autosaves and the brush library live in the app's own storage. **Save** writes to
  the app's `Projects` folder (on the device: `Android/data/org.sculptforge.app/files/Projects`, reachable over USB);
  **Open** shows the system's document picker and opens a copy of the chosen file. No storage permission.
- No cloud backup (`allowBackup="false"`, no backup rules): projects stay on the device until the user exports one. The one
  exception is off today: a Play build with `SF_STORE_OWN=1` backs up its app trial's two dates, and nothing else
  (`app/src/play/AndroidManifest.xml`).
- **Left out:** the plugin runtime, the live face feed and the tools that run other programs (splat training, photo
  scans, video): starting one says it can't run on Android. The AI features and the brush gallery need a network
  transport the Android build doesn't have yet.
- **Update check:** once a day (at most) the app fetches `latest.json` from sculptforge.app (the same file as the desktop
  app, then its GitHub copy if that fails): no query, no ids, nothing about you or the device, the fixed `SculptForge/0.1`
  user agent. A newer version shows the usual banner with a link to the download page; the APK is not installed from
  inside the app. **Edit > Preferences > Updates** (and the welcome window) turns it off. It goes through the activity's
  `HttpURLConnection` (`SculptForgeActivity.updateFeedGet`, `src/app/AndroidHttp.cpp`), which accepts only those two
  https addresses. `-DSCULPTFORGE_ANDROID_UPDATE_CHECK=OFF` builds without it, for a store build whose store does the updating.
- **Permissions:** `INTERNET`, for that request only.

## Signing

Tester APKs (CI's artifact on branches and main) carry the build machine's throwaway debug key: they install as they are,
but one from another build machine needs the old one uninstalled first (projects in its Projects folder go with it: copy
them off). Release APKs (a `v*` tag) are signed by android.yml's job `android-release-sign` with the permanent key
(GitHub environment `android-release`: the owner approves each run; the keystore is a secret that only that job reads).
`scripts/android-verify.sh APK...` checks the certificate against the pin in `scripts/android-cert.sha256`; the workflow and
`scripts/release.sh` both run it, and release.sh uploads nothing that fails. `scripts/android-sign.sh` is the old
by-hand signing with a local key and is not used for releases.
