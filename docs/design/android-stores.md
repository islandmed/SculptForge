# Android stores: Google Play (F-Droid dropped)

Status 12-05 (owner 22:50): **Android ships through Google Play only**, for members (store billing: 7-day trial, then Member
$5/mo or $48/yr). There is **no sideload `.apk`** for now: the public ones were deleted from the releases, and `release_apk`
publishes nothing unless `SF_APK_PUBLISH=1` (insiders only; the switch for when the `.apk` carries the membership gate, slice 3).
The build and signing jobs stay. Until the Play listing is public the site says "coming to Google Play" and links nothing.
**F-Droid is dropped**: F-Droid builds the GPL source itself and would ship without the membership gate, so there is no
submission and no metadata (`packaging/fdroid` is gone). What stays: the `--store` build and the `reproducible` job (a
byte-identical build also helps Play and the signing check). The F-Droid text below is kept as the record of what was found.
Not tried yet in Play Console: it needs the owner's account (steps below).

## One build, three flavours

| | sideload APK (not published now) | `--store` (was F-Droid) | Google Play |
|---|---|---|---|
| command | `android-build.sh` | `android-build.sh --store` | `android-build.sh --play` |
| output | signed APK, arm64 + x86_64 | unsigned APK (F-Droid signs) | unsigned `.aab` (upload key signs) |
| update check | on (turn off in Preferences) | none, the store updates | none |
| payment links | on | off | off (Play's payments policy) |
| membership | the website's | none | none: a 7-day app trial, then a one-time purchase |
| permissions | INTERNET (the update check) | none | BILLING, ACCESS_NETWORK_STATE (the billing library's) |
| targetSdk | 35 | 35 | 36 (Play's rule since 2026-08-31) |
| commit stamp, source paths in the binary | as before | none, mapped out (reproducible) | same as F-Droid |

`--store` changes only CMake options that already existed (`SCULPTFORGE_ANDROID_UPDATE_CHECK`,
`SCULPTFORGE_EXTERNAL_PAYMENT_LINKS`, `SCULPTFORGE_DEV_BUILD`), a manifest overlay that removes INTERNET
(`android/app/src/store/AndroidManifest.xml`, Gradle `-PsfStore`), and `-ffile-prefix-map`. `--deps DIR` builds from SDL,
ImGui and GLM sources on disk (F-Droid's srclibs; the versions `cmake/Fetch.cmake` pins) so the build downloads nothing.
For all flavours the native libraries are now linked for 16 KiB memory pages (`ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES`, NDK
r27): Google Play's rule for Android 15 targets, and phones that run with 16 KiB pages. CI's `store` job checks the ELF
segment alignment of every library.

## F-Droid audit

What F-Droid asks, and what we found:

- **Licence and source:** GPL-3.0-or-later, public repository, tags `vX.Y.Z`. Fine.
- **Non-free dependencies:** none in the Android build. Linked: SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), and the vendored
  stb, ufbx, xatlas, MikkTSpace, tinyexr, zstd, qrcodegen, Lucide (MIT, BSD, zlib, public domain, ISC; `THIRD_PARTY_NOTICES.md`).
  Embedded data: Inter, JetBrains Mono, Noto CJK subsets (OFL), Poly Haven HDRIs and MakeHuman meshes (CC0), ICT-FaceKit
  (MIT). No AI model is bundled.
- **Prebuilt binaries / blobs:** none in the repository (no `.so`, `.a`, `.jar`, `.aar`). The one prebuilt library we use
  elsewhere, wasmtime, is off on Android (`-DSCULPTFORGE_PLUGINS=OFF`), as is WebRTC. Python scripting is off on Android.
- **Proprietary SDKs:** no Play Services, Firebase, ads, analytics or crash reporter (searched the manifest, Gradle files,
  Java and C++). The Gradle project has no app dependencies at all, only the Android Gradle Plugin.
- **Downloads during the build:** SDL, ImGui and GLM were fetched by CMake (pinned by SHA-256). Fixed: `--deps` with srclibs.
  `android-build.sh` downloads Gradle itself only when none is on PATH: F-Droid's metadata puts its own Gradle there.
- **Network and anti-features:** the Android app's only network use is the daily update check (sideload builds). The store
  build has no INTERNET permission, so it can't connect at all: no anti-feature to declare. The AI features and the brush
  gallery are not in the Android app yet; **when they come, a store build either leaves them out or gets the
  `NonFreeNet` anti-feature** (services the user chooses) and the data-safety answers below change.
- **Payment links:** off in the store build. (F-Droid allows donation links; ours is a membership ask, and Play does not.)
- **No hard-coded keys, tokens or tracking:** none found.

### Reproducible builds (so F-Droid can ship our signature)

F-Droid signs with its own key unless its build matches ours byte for byte. Then users keep one key whether they got
SculptForge from F-Droid or from our releases, and updates cross over. We prepared for it (store builds drop the commit stamp and map the checkout's path out of the code, the source folder is no
longer compiled into the app, and `android-release-sign` signs AGP's unsigned bytes unchanged). **Proven in CI for two
folders** (12-05, android.yml run 47575069272, job `reproducible`: the arm64 store APK built from two copies of the tree in different
folders, all 17 entries identical). Not yet proven: F-Droid's own build server (other JDK, Gradle, NDK build and folder) and the
two-ABI APK. Rerun it with `gh workflow run android.yml --ref <branch> -f reproducible_check=true` after any build change; a red run
lists the entries that differ and what differs inside them. (F-Droid was the reason for this; dropped 12-05, so nothing publishes the store APK next to the sideload one.)

### Blockers and risks (honest list)

1. Never run on F-Droid's buildserver: NDK `r27c` (must exist there), CMake from Debian, Gradle 8.9+ (`/opt/gradle/versions`),
   and `sdkmanager`'s platform 35 build tools are assumptions. Fix by editing `org.sculptforge.app.yml`; the merge request's
   CI shows the first failure.
2. fdroiddata may already have srclibs named `SDL3`, `imgui`, `glm`: reuse theirs if the tags match.
3. Screenshots: the repository has none from a device, and public pictures wait for the owner's art approval.
   `fastlane/metadata/android/en-US/images/` has the icon only; add `phoneScreenshots/` (real device captures from testers).
4. A store APK and the sideloaded APK can't update each other (two keys) until the build is reproducible and signed with ours.

## Google Play

### What is ready

- `android-build.sh --play`: an Android App Bundle (`SculptForge-X.Y.Z-android-arm64-v8a+x86_64-play.aab`), unsigned, targetSdk
  36, 16 KiB pages, no permissions. CI builds one on every Android change on main (`store` job, artifact
  `sculptforge-android-store`, 14 days).
- Listing text: `fastlane/metadata/android/en-US/` (title 11 characters, short description 78, full description under 4,000,
  changelogs `<versionCode>.txt`, icon 512 px). It is also the text F-Droid shows. `tools/android/fastlane_changelog.py X.Y.Z`
  writes a release's changelog (the Android lines of CHANGELOG.md, then one line pointing at the full list).
- Privacy policy URL: `https://sculptforge.app/privacy.html` (covers Android; says "No telemetry, no analytics, no crash upload").

### Needs the owner (company)

1. Play Console developer account **as an organisation** (SculptForge Technologies Ltd.; Google asks for the legal name,
   a D-U-N-S number, a website, a phone and the registration papers; the one-time fee is paid by the company; ID checks take days).
   Organisation accounts skip the 12-testers-for-14-days closed test that new personal accounts need.
2. Create the app (name SculptForge, App, Free, English (United States)), accept Play App Signing (default and required for
   bundles). Do not use the sideload key as the upload key.
3. Paste the forms below; add screenshots and the feature graphic (see "Pictures").
4. First release (0.15.6, version code 15006): Internal testing track, the bundle signed by hand by the owner with an upload key he
   keeps offline (RSA 4096, `keytool` then `jarsigner -sigalg SHA256withRSA -digestalg SHA-256`; he types the passwords), uploaded
   by hand, then Production after a tester run on a real tablet. The CI custody below stays design only.

### Pictures Play wants (owner approval first: public art rule)

Icon 512 (have), feature graphic 1024 x 500 (have, owner OK'd 12-05: `images/featureGraphic.png`, the cube, the wordmark and the
tagline), 2 to 8 phone screenshots, 4 or more 7-inch and 10-inch tablet screenshots (Play ranks tablet-ready apps with them).
Screenshots are real captures from a release build (a consenting artist's scene), then the owner's OK. Internal testing needs none.

### Signing: design (cto reviewed 12-05; nothing below is in the repository or in CI)

Design only until the owner OKs key custody (the upload key as a GitHub environment secret); his OK for the Play and GitLab
accounts does not cover it. If he says yes, it is built on a follow-up branch and cto reviews that.

- Play App Signing: Google keeps the key that signs what users install. We keep an **upload key**: a fresh **RSA 4096** key
  (`jarsigner -sigalg SHA256withRSA` does not work with an EC key), not the key pinned in `scripts/android-cert.sha256`, generated
  offline by the owner and kept as a secret in a second GitHub environment.
- A job `android-play-sign` next to `android-release-sign`, with the same locks:
  - `environment: android-play`: the owner is its only required reviewer (he approves each run), with a deployment rule for `v*`
    tags as well as an `if:` limiting the job to `refs/tags/v*`.
  - Permissions: `contents: read` and `actions: read`, nothing else (no write of any kind).
  - Secrets `ANDROID_UPLOAD_KEYSTORE_B64` and `ANDROID_UPLOAD_KEY_PASSWORD`, read by this job only.
  - It signs only **the tag's own bundle**: it downloads it from the `store` run of that tag and checks that the run's `head_sha`
    equals the tag's commit; never "the latest" bundle.
  - It decodes the keystore with `umask 077` into `$RUNNER_TEMP`, runs `jarsigner -sigalg SHA256withRSA -digestalg SHA-256
    -keystore ... -storepass:env ANDROID_UPLOAD_KEY_PASSWORD`, and fails closed in this order: `jarsigner -verify -strict`, then
    the signer certificate against a pin (`scripts/android-upload-cert.sha256`, new), and only then uploads the signed `.aab` as
    an artifact kept 3 days at most. The keystore is deleted in an `if: always()` step. No `set -x`, no password in an argument,
    no automatic upload to Play.
- `tools/release/check_workflows.py` today allows exactly one key-reading job (`android-release-sign`). It gets the same rules for
  `android-play-sign`, a rule that the two new secret names may appear **only** in that job, and a test that a second job reading
  them fails. `tests/release_apk_test.sh`'s run-name and concurrency lines stay as they are.
- The `store` job must also run on tags (today it skips them) so the sign job has the tag's bundle. It must not hold up the release
  train: `scripts/release.sh` does not wait for it.
- Upload: by hand in Play Console (the owner, per release) at first. Automatic upload needs a Play API service account key
  (a third secret, and a payment-adjacent account permission): decided later, by the owner.
- Updating: Play delivers every update, so a Play install never gets the in-app banner (store builds have no update check).

### Store listing text

In `fastlane/metadata/android/en-US/` (single source). Category: **Art & Design**. Tags: 3D, sculpting, art, drawing tools.
Contact: the support address from the website (email needs JavaScript there: use the shared mailbox the company sets up) and
`https://sculptforge.app/`. No "alternative to", no other product's name. Price copy (owner 12-11: no "free" beside Android; the listing says "7-day trial, then Member" and that nothing is charged during it): 7-day trial, then Member $5 a month or
$48 a year, billed through Google Play; open source stays a stated fact (GPL v3 or later), not a price claim. The line about members who
joined on the site signing in waits for the member sign-in (slice 3).

### Content rating (IARC questionnaire: draft answers)

Category **Utility, productivity, communication or other**, an app for creating 3D art.

| Question | Answer |
|---|---|
| Violence, blood, fear | No |
| Sexual content or nudity | No sexual content. The starter human meshes (head, bust, torso, body) are unclothed anatomical sculpting bases with no textures: **owner to confirm** the answer before submitting |
| Profanity, controlled substances, gambling | No |
| User-generated content or user-to-user communication | No. Nothing is shared inside the app; projects stay on the device |
| Shares the user's location | No |
| Digital purchases | Yes: the Member subscription through Google Play Billing (no other payment, no payment links) |
| Ads | No |
| Expected rating | Everyone (IARC) / PEGI 3 |

Other declarations: no ads; target audience 13 and over (a professional tool, not for children: it avoids the Families
policy); app access: nothing is locked, no login; government app: no; health: no; financial features: no; news: no.

### Data safety (draft answers, store build)

**Provisional (12-05, owner: members-only with a Play subscription).** The answers below were written for a free app with no account.
Redo them against the final billing model before Production: Play Billing runs through the Play Store app, so the store build keeps
INTERNET stripped and adds only `com.android.vending.BILLING`; check the merged manifest (`aapt2 dump permissions` on the bundle's APK set,
the `store` job's permission check must then expect exactly that one permission and still fail on INTERNET) and read Google's current
guidance on whether purchases made through Play Billing are declared. The member sign-in (slice 3) needs INTERNET, a cto security review
and the owner's OK, and changes the form again (account identifiers, network traffic).

The Play build has no INTERNET permission, so it cannot send anything.

| Question | Answer |
|---|---|
| Does the app collect or share any of the required user data types? | **No** |
| Is all data encrypted in transit? | Not applicable (no data leaves the device) |
| Can users ask for their data to be deleted? | Not applicable (no data collected); projects are files on the device, uninstalling removes them |
| Account creation | None |
| Independent security review | No |

Files the user opens come through Android's document picker and stay on the device. Crash logs stay on the device too.

**Opt-in network features, for honesty and for the day they reach Android** (the desktop app has them; the Android app does not
yet, and a Play build that adds one must update the form *before* the release and say it here first):

- Update check (sideload builds only): fetches `latest.json` from sculptforge.app once a day; sends nothing but what any
  web request carries (the IP address); turned off in Preferences. Not in the Play or F-Droid builds.
- AI features (Brush Lab, Generate 3D): the text or image the user typed or chose goes to the AI service the user picked,
  when they press Send. Would be declared as "App activity / user content, shared, optional, not required".
- Community brush gallery: lists and downloads brushes while its window is open; sends nothing about the user.
- Phone link: a local pairing between the user's own devices.

## Membership in the Play build

The Play build is members-only (owner, 12-05): sculpting needs an active Member subscription bought in the app through Google
Play Billing, its 7-day free trial included (Play's payments policy: digital features are paid for through Play only, and the
app neither links to nor mentions another way to pay). Website members get a free Play promo code until the member sign-in
exists. F-Droid and the desktop builds have no billing code at all; a sideloaded APK comes back only with this same gate.

How it works (`src/core/StoreMembership.h`, `src/app/StoreBilling.h`, `android/app/src/play/java/org/sculptforge/app/PlayBilling.java`):

- **Products:** two subscriptions, `org.sculptforge.app.member.monthly` (base plan `monthly`) and
  `org.sculptforge.app.member.yearly` (base plan `yearly`), at the Play price that matches the website's Member price. An
  optional free-trial offer on either base plan shows in the app as "Free for the first N days".
- **Who is a member:** a purchase Play reports as PURCHASED (not pending) for one of the two products, whose signature checks out
  against the Play licence key (`android/play-license-key.txt`, public) and whose package is ours. Only then is it acknowledged
  (Play refunds a purchase nobody acknowledges within 3 days). With no licence key in the build, nothing counts.
- **When the app asks Play:** at start, on returning to the foreground, every 6 hours, after a purchase, and on Restore
  purchases. A cancelled subscription stays listed until the paid period ends; a refund, an expiry or an account hold drops it at
  the next answer.
- **Offline:** while Play doesn't answer, the last confirmed membership holds for 14 days on this device, and not at all once the
  clock is more than a day behind the latest time the app has seen.
- **Network:** none of our own. The library talks to the Play Store app on the device; the Play build still has no INTERNET
  permission, so the Data safety answers above stay "no data collected" for the app itself.
- **The gate** (CMake `SCULPTFORGE_STORE_GATE`, on in `--play` once `android/play-license-key.txt` holds the key; CMake refuses it
  without): a screen in front of everything explains the free trial, the price and how to cancel (Google Play > Subscriptions),
  sells the two plans, restores purchases, and keeps the person's own files at hand (Open, Save As, Export OBJ / GLB). While it
  is closed every input goes to that screen and nothing else (no tool, menu, shortcut or canvas). It opens the moment Play reports
  a membership; it closes only at start or on coming back to the front, on Play's answer given after that moment, and never under
  a held stroke: nobody is locked out mid-session. A membership that ended (cancelled to the end, expired, refunded, on hold)
  shows "Your membership has ended" with the plans to subscribe again. Play unreachable at start with nothing remembered: the
  screen says so and offers Try again (never a silent lock); after 10 s with no answer it decides from what is remembered.
- **Not done here:** server-side receipt checks (none in v1), the App Store (StoreKit 2, after Apple's enrolment), and a sign-in
  for website members (a separate, reviewed design).

### App trial and one-time unlock (`SCULPTFORGE_STORE_OWN`)

What `scripts/android-build.sh --play` builds (owner 12-20; `SF_STORE_OWN=0` turns it off; CMake `SCULPTFORGE_STORE_OWN`, Gradle
`-PsfStoreOwn`): a free download with a 7-day trial of the whole app, owned with one purchase. No plans are sold in it, and a
subscription Play still lists counts for nothing (`core/StoreMembership.h` `ownOnce`). Off, it is the members-only build above:
it queries no one-time product, keeps no trial and backs up nothing.

- **Owning it:** a managed (one-time) product `app_unlock`, never consumed (`PlayBilling.buyUnlock`). The app asks Play twice
  per refresh (subscriptions, then one-time products) and counts a purchase only when it is PURCHASED and its signature,
  package and product check out; an answer is whole only when both queries answered (else `purchases=error` and the app keeps
  what it remembered). It is not a membership (no betas, votes, requests or credits) and has no expiry offline. Its price text
  is Play's, and the button shows only while Play returns the product. Console: In-app products > Create product
  `app_unlock` (managed, active; its price is set there, nothing about it is stored in this repository).
- **The trial:** Play sells nothing for free, so the app keeps it (`PlayBilling.startTrial`): its start and the latest time it
  has reached, in preferences of their own (`sf_trial`). Those are the only file Android's backup takes from the Play build
  (`android/app/src/play/res/xml/`), so a reinstall or a new phone on the same Google account finds them; no server, permission
  or id. The app counts from the latest time reached (the clock, the time spent running, the install's last update), so a clock
  set back adds nothing. What this can't stop: "Clear storage" in Android's settings, a reinstall before the backup ran or with
  backup off, another Google account, and a changed or rooted install.
- **Yearly members keep the app for good** (services/member-worker), with their member code. The Play build has no sign-in (no
  INTERNET permission), so on Android they use the members' APK, which stays theirs after the plan ends too.
- A Play build with member sign-in (`SF_PLAY_SIGNIN=1`) backs up nothing at all, the trial's file included.

### Owner: setting up the products in Play Console (the company account)

1. **Payments profile:** Play Console > Settings > Payments profile: the company's legal name, bank account and tax forms
   (W-8BEN-E; the GST/HST number). Sales can't start without it.
2. **Upload a build first:** Play only lets you create subscriptions once a bundle with the BILLING permission is uploaded.
   Testing > Internal testing > Create new release > upload the signed `-play.aab` (any version) > Save > Review release >
   Start rollout to Internal testing.
3. **Monthly:** Monetize with Play > Products > Subscriptions > Create subscription. Product ID
   `org.sculptforge.app.member.monthly` (it can never change), Name "SculptForge Member (monthly)" > Create. Then
   Add base plan: Base plan ID `monthly`, type Auto-renewing, Billing period Monthly, Grace period 3 days, Account hold on,
   Resubscribe allowed > Set prices > the US price matching the website's monthly Member price > Update prices for the other
   countries (Play converts) > Save > Activate.
4. **Yearly:** the same with Product ID `org.sculptforge.app.member.yearly`, Name "SculptForge Member (yearly)", base plan ID
   `yearly`, Billing period Yearly, the website's yearly Member price > Save > Activate.
5. **Free trial (required, on both subscriptions):** on each base plan > Add offer > Offer ID `trial-7d`, Eligibility "New
   customer acquisition: never had this subscription", Phase Free trial, 7 days > Save > Activate. The app's first screen
   promises it ("Try it free for 7 days"); it shows the trial only when Play offers it to that account.
6. **Licence key:** done 12-05 (in `android/play-license-key.txt`; Monetize with Play > Monetization setup > Licensing).
   **Promo codes for website members:** Monetize with Play > Products > Promo codes > Create promotion > subscription, the
   monthly product, free period; one code per website member (sent privately).
7. **Testers:** Settings > License testing: add the testers' Google accounts (License response: RESPOND_NORMALLY). Their test
   purchases cost nothing; a monthly test subscription renews every 5 minutes.

Leave Family Library off and real-time developer notifications empty (no server in v1).

### Internal track end-to-end (before Production)

Run on a real device with a licence tester account, on the Internal testing track, and write each result (pass/fail, device,
time) in the release's notes for the owner. Production waits for all of them.

1. Fresh install, not a member: the gate screen shows the trial, the price and how to cancel; no tool, menu or shortcut acts
   behind it. Open, Save As and Export (OBJ, GLB) of your own file work and the files round-trip.
2. Start the monthly trial: unlocked at once; Play Console > Order management shows it acknowledged; nothing refunded after 3 days.
3. Kill the app, reopen offline: still a member. Clock back 2 days: refused. Clock forward past 14 days: locked at the next start.
4. Cancel in Play: stays a member until the test period ends (5 minutes), then the gate closes at the next start or return to
   the front, with "Your membership has ended" and the plans to subscribe again. Never mid-stroke.
5. Refund or revoke in Play Console: closed at the next start or return to the front.
6. Account hold or a declined payment (test card "always declines"): closed after Play's grace period.
7. Restore on a second device with the same Google account: unlocked. A different account: not unlocked.
8. Yearly after monthly (upgrade or downgrade): one membership, never locked between the two.
9. A pending purchase (test card "slow, approves"): "waiting to be completed", not a member until PURCHASED, then unlocked.
10. Play Store app disabled or updating, or an old Play Store: a clear message and Try again, never a crash; a remembered
    member stays in.
11. The Play bundle installed on a device without Play (or a build with an empty key): fail closed with a message, no crash.
12. Promo code redeemed in the Play Store app: unlocked (Restore purchases if the app was open).
13. Resubscribe after the end: unlocked at once.
14. `adb logcat` for the whole run holds no purchase token, order id or purchase JSON.

### Play Console declarations to change in the release that first ships billing

The declarations filed for the free, offline store build say otherwise; change them together with the first Play release that
has the Membership window:

- **Content rating** (IARC): "Purchase digital goods" becomes **Yes**.
- **App access** (Sign in details): restricted: everything but the gate screen needs a membership. Give Google's reviewers a
  path: a licence tester account (test purchases cost nothing), or a promo code, with the steps "Start the free trial".
- **Data safety:** re-check with the billing library in the build: purchases go through Google Play (Play's own processing),
  the app has no INTERNET permission and sends nothing itself; if a website member sign-in ever ships, it collects an
  identifier and the form changes again before that release.
- **Monetization:** the "Digital purchases" row in the content-rating table above.

## Releasing

Per release: the version code is `major * 1,000,000 + minor * 1,000 + patch` (0.15.5 is 15005), the same for every
flavour. `python3 tools/android/fastlane_changelog.py X.Y.Z` writes the store changelog (and `--check` fails when it is
stale: wire it into `release.sh` next). The `--play` build also writes `SculptForge-X.Y.Z-android-...-native-debug-symbols.zip` (the libraries before the strip, one folder
per ABI; CI artifact `sculptforge-android-store`, next to the bundle). It is uploaded by hand with each bundle (Play Console, App
bundle explorer, Downloads, Native debug symbols) so Play can read crash reports. Play refuses angle brackets in release notes:
`fastlane_changelog.py` writes none. A sideload build and a store build of one tag come from the same source and differ
only as the table above says.

## Next, in order

1. Run the `store` job and the `reproducible` job on this branch (`gh workflow run android.yml --ref chore/android-fdroid`
   with and without `-f reproducible_check=true`): nothing here was built on this machine (no SDK or NDK).
2. A tester installs the `--play` bundle's APK set (`bundletool build-apks`) on a Pixel and a Samsung tablet at targetSdk 36
   (edge-to-edge insets are enforced there; the window must not draw under the system bars).
3. Owner: Play Console account (company), per the steps above.
