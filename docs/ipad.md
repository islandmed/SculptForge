# SculptForge for iPad (early)

The same app as on the desktop and on Android tablets, built for every iPad that runs iPadOS 16 or later (the base iPad
from its 5th generation, every iPad Air, mini and Pro since). Milestone 1: it installs on one's own iPad (below), opens a starter
mesh, sculpts with a finger or the Apple Pencil (pressure and tilt), navigates with two fingers, undoes, and saves and
opens projects.

## Build

On a Mac with Xcode 16 (GitHub's macOS runners have it; `.github/workflows/ios.yml` builds every change to the iPad side):

```sh
scripts/ios-build.sh sim --tests        # the simulator app and the core test suite (Ninja): build-ios-sim/SculptForge.app
scripts/ios-build.sh device --build 7   # the device archive (Xcode), unsigned: build-ios-device/SculptForge.xcarchive
scripts/ios-install.sh                  # build, sign with a free Apple ID, install on a cabled iPad ("Your own iPad", below)
```

The workflow's simulator job also runs the core tests inside the simulator (`tools/ci/ios-sim-run.sh` is ctest's emulator)
and takes screenshots on a base iPad and on the biggest iPad Pro (`tools/ci/ios-sim-shots.sh`: the start screen, then
`packaging/ios/smoke.sfui` opens the bust, sculpts and undoes).

## How the desktop code runs here

- **Drawing:** OpenGL ES 3.0, the most iPadOS offers (no Metal renderer yet). The renderer is written for ES 3.2, so
  `render/GL.cpp` adds the **ES 3.0 tier** (`gl::es30Tier()`): texture buffers become 2D textures 4096 texels wide (the
  shaders' `texelFetch` on them is rewritten; each copy follows the rows its buffer changed in), and a draw's base vertex
  re-points the vertex array's attributes. What has no stand-in in ES 3.0 is left out and the app says so beside its
  switch: face group colours, the texture preview and baked normal maps (they need a geometry shader and `gl_PrimitiveID`),
  and the wireframe's fade of sub-pixel edges. `SF_GLES_LEVEL=300` runs the tier on any driver, desktop GL included:
  `ui_render_matrix_es30` draws every shading mode on every mesh path that way in T0.
- **Both ways up, full screen:** portrait and landscape, all four orientations (upside-down portrait too). The app is not a
  Split View, Slide Over or Stage Manager window (`UIRequiresFullScreen`, which is also why Apple asks for no particular set of
  orientations at upload). The layout follows the window's shape, not the device: a narrow window (under 1280 logical px, which
  is every iPad at the touch scale) holds one tray at a time, and one taller than wide by 15 % (`kUprightRatio`,
  `app/ShellGeometry.h`) shows the open tray as a **sheet along the bottom**, full width, with a handle strip above it
  (tap it to close; the other tray's tab stays on the screen edge). The sheet covers the brush row and leaves the 3D view at
  least 55 % of the window's height (the palettes sit in a centred block at most 420 px wide, `kSheetContentMaxW`). Turning the iPad resizes the drawable and the UI at once (`App::windowTurned`): a stroke
  in flight ends as a lift would (one undo step), fingers and a held pop-up of the stroke are let go, the starting model is
  framed again while nobody has moved the camera; the model, the undo history and open trays and pop-ups stay. The shell
  keeps clear of the home indicator's band at the bottom (the system's safe area), so a swipe up never lands on a tile.
  The simulator on iPadOS 26 (CI 12-08) shows the system putting even a full-screen app in a window with its own controls
  (the window follows the turn, and any size the system gives it is just another shape for the layout); the window controls
  overlap the title strip's left end there, which the layout does not yet make room for (to check on a device running 26).
  Tests: `tests/ui/hidpi/ipad_*.sfui` (`window_size` turns a window mid-script) at 11 inch, 13 inch and base-iPad sizes,
  and the simulator job turns the simulator once and takes a shot.
- **Membership (the App Store's in-app purchase):** see "Membership" below. The app has no other way to pay: no
  prices or links to the website's membership (App Store rules).
- **Pencil and touch:** SDL's pen events (pressure, tilt, roll; hover on the Pencils that have it), the same path as
  Android's styluses; the touch layout, palm rejection and the 1.5x touch scale are Android's.
- **Files:** settings, the log and autosaves in the app's Library; **Save** writes to the app's Documents folder, which the
  Files app shows as *On My iPad > SculptForge*; **Open** shows the system's document picker and keeps a copy of the chosen
  file in the app's storage. No cloud backup of its own, no permissions asked.
- **In the background:** the app saves the sculpt and the preferences, and draws nothing until it is in front again
  (iPadOS ends an app that draws with OpenGL in the background).
- **Left out:** the plugin runtime (iPadOS allows no JIT), the live face feed, the update check (the install script renews the
  build), the camera and game controllers (SDL's camera and HID support are off: no permission prompts), and
  everything that runs another program (splat training, photo scans, video, the local generator command, the command line).

## Membership

Every build the scripts make is the members-only build (CMake `SCULPTFORGE_STORE_BILLING` + `SCULPTFORGE_STORE_GATE`, set by
`scripts/ios-build.sh`) and needs
a membership to sculpt, the same product rules as the Google Play build: a 7-day free trial, then Member monthly or yearly;
cancelling ends access when the period you paid for ends; a refund ends it at the next check. Opening, saving and exporting
your own files never wait for it. The gate is on in the TestFlight
build and the App Store build alike; the member code and the subscription both open it. Switches for dev and simulator builds
only: `--no-store` (or `SF_IOS_STORE=0`; the CI smoke run uses it, and **Actions > iPad > Run workflow** has the "members-only
build" box to untick) leaves out the gate and the sign-in, `--no-member-code` (or `SF_IOS_MEMBER_CODE=0`) leaves out the
member code only (the App Review fallback: the subscription is then the only way in).

- **Products** (subscription group "SculptForge Membership", created in App Store Connect by the owner; family sharing off,
  billing grace 3 days): `app.sculptforge.ipad.member.monthly` and `.yearly`, each with a free 7-day introductory offer.
  Prices and the trial line come from StoreKit (localized), never from the app.
- **Who is a member** (`core/StoreMembership.cpp` `appleSnapshot`, unit tested on every platform; the Swift side,
  `src/app/IosStoreKit.swift`, holds no policy and only reports facts): a transaction StoreKit **verified** on the device, of
  our two plans, bought by this Apple Account itself (not family-shared), not superseded by an upgrade, subscribed or in
  Apple's billing grace. Billing retry, expired, refunded and unverified ones lock. StoreKit is read at launch, on coming back
  to the front, every 6 hours and whenever `Transaction.updates` delivers one; the gate closes only at the app starting or
  coming to the front, never in the middle of a stroke.
- **Offline:** the last confirmed membership holds 14 days (core/StoreMembership.h); a clock turned back is refused, and the
  newest time the App Store itself signed floors the clock, so setting it back can't stretch the 14 days. A StoreKit error at
  the start keeps a recent membership; a first start with no answer and nothing remembered shows the membership screen.
- **The membership screen** (App Review): the plans with the store's price and period, the trial line, **Restore Purchases**
  (`AppStore.sync()`), the subscription terms (price, period, auto-renewal, how to cancel), **Manage Subscription**
  (`AppStore.showManageSubscriptions`), **Privacy Policy** and **Terms of Use** links. No cheaper website price, no link to
  buy outside the app.
- **Testing without sandbox accounts:** `packaging/ios/SculptForge.storekit` has both products with their introductory offers.
  Build the Xcode project (`scripts/ios-build.sh device` writes it under `build-ios-device/xcode`, or run CMake with `-G Xcode
  -DSCULPTFORGE_STORE_BILLING=ON -DSCULPTFORGE_STORE_GATE=ON`), then Edit Scheme > Run > Options > StoreKit Configuration >
  SculptForge.storekit; Debug > StoreKit > Manage Transactions refunds, expires or fails a payment, and speeds up renewals.
  Sandbox purchases (TestFlight) need the Paid Apps Agreement active and the products created in App Store Connect; the
  membership screen then says "App Store: Sandbox" under the terms.
- **CI:** the iPad workflow's `store-simulator` job compiles the Swift glue, links it and starts the members-only build in the
  simulator (`tools/ci/ios-store-sim.sh`: the app must stay up and shows the screen). The gate decision itself is the
  `apple_fold_*` tests in `tests/test_store_membership.cpp` (no StoreKit in them).
- **Member code:** members who joined on the website sign in with the member code from their welcome mail (App Store rule
  3.1.3(b): allowed because the app also sells the membership), next to the purchase on the same screen; a signed-in member counts
  like a subscriber. `src/app/IosMemberSignin.swift` is the iPad's port of Android's `MemberSignin.java` and speaks the same
  protocol to `services/member-worker` (design: docs/design/member-signin.md): the code, a random install id and the device key sit
  in the Keychain (this device only, never backed up or synced); the device key is EC P-256, in the Secure Enclave (a software key
  in the simulator), signing each request; one fixed https host (App Transport Security, no exception), no redirect is ever
  followed, no cookies or cache, 4 KB cap, nothing logged. The app verifies the signed answer itself (`core/MemberToken.h`);
  the Swift side never decides who is a member.

### App trial and one-time unlock (off: `SCULPTFORGE_STORE_OWN`)

A later switch, not in any build today. With CMake `-DSCULPTFORGE_STORE_OWN=ON` (`SF_STORE_OWN=1 scripts/ios-build.sh`) the app
has a 7-day trial of its own and is owned with one purchase, and the membership becomes an optional add-on that includes the app
while it runs. Off (the default), the app queries neither product and behaves as described above. Opening, saving and exporting
never wait for any of it.

- **The trial** (`app_trial7`, a free non-consumable named "7-day Trial", App Review 3.1.1): offered on the first screen with
  its length, what stops afterwards and the price to own. It starts at the transaction's signed `originalPurchaseDate`, so it
  follows the Apple Account across reinstalls and devices. The app counts from the latest time the trial has reached (the
  clock, or time spent running since), so a clock set back adds nothing; more than a day behind that time, the screen asks for
  today's date.
- **Owning the app** (`app_unlock`, a non-consumable, family sharing off): one purchase, no membership. `appleSnapshot` counts
  a verified, own (not family-shared) transaction in the state `owned` (a refund says `revoked`); it never expires, so the
  remembered purchase (project.json `store_app_unlocked`) holds offline with no limit and is cleared only by a store answer
  that no longer lists it. The button shows only while StoreKit returns the product (its price is the store's).
- **The keep rule:** 4 paid months or 1 paid year of the membership and the app is the person's own. Counted on the device
  from `Transaction.all` (core/StoreMembership.h `appleSnapshot`): distinct periods, money actually paid only (no offer of
  any kind, so no free trial, discount or code; nothing from the sandbox or TestFlight; nothing revoked, refunded, upgraded
  away or family-shared). A refund that takes the count below the threshold ends it at the next check.
- **The membership's own free week** is not the app trial: with both on offer a person could take one after the other.
- **The first screen** then leads with **Try free for 7 days** (with its length, what stops afterwards and the price to own,
  App Review 3.1.1) and **Own it**; the membership follows as optional.
- **To switch on:** create both products in App Store Connect first; `packaging/ios/SculptForge.storekit` has them for local
  testing (its prices are placeholders, the real ones come from the store).

## The base iPad (floor tier)

The floor is the base iPad: A13 to A16, 3 to 6 GB of memory (4 GB for the A14 iPad most people have). iPadOS gives one app
about half of the memory before it ends it, so about 2 GB there. What that means for the hardware tiers
(core/HardwareTier.h): every base iPad and iPad Air is **Floor** (Standard wants 16 GB), the 16 GB iPad Pro is Standard.

| | base iPad (4 GB) | iPad Pro M4 16 GB |
|---|---|---|
| Plain meshes | to a few million triangles | as the Standard desktop tier |
| Micro levels (Forge Ink detail) | Floor budgets: 512 MB resident cache, the levels past it streamed out | Standard budgets |
| Focus Detail, 1B scenes | no: past the app's memory limit | not yet measured |

The ES 3.0 tier keeps a second copy of every texture buffer (the 2D stand-in), so a Micro level's GPU data costs twice what
it does on the desktop: the memory guard steps the tier down earlier there. These are estimates until the first build
runs on a base iPad (the budgets to measure: RSS at a 2M-triangle mesh and at a Micro level 3, and the frame time
while sculpting). Next: the increased-memory-limit entitlement (an App ID capability) would roughly double what fits.

## Your own iPad (no paid account)

A free Apple ID is enough to put the app on one iPad, from a Mac with Xcode 16 or later (the profile lasts 7 days; the same
command renews it, and the projects on the iPad stay):

```sh
scripts/ios-install.sh --check   # lists what is missing: Xcode opened once, an Apple ID in Xcode, the iPad paired, Developer Mode
scripts/ios-install.sh           # builds (Xcode, automatic signing with the Personal Team), installs and starts it
scripts/ios-install.sh --no-store # the same without the membership gate (a dev install has no products to buy: "Membership", below)
```

The owner's steps, once: install Xcode and open it (licence, components); Xcode > Settings > Accounts > add a separate free Apple ID (never the one the company's developer enrolment will use: the script refuses any paid team);
cable the iPad, unlock it, tap Trust; on the iPad Settings > Privacy & Security > Developer Mode > On (it restarts). The
first launch may ask to trust the developer: Settings > General > VPN & Device Management. The bundle id here is
`app.sculptforge.ipad.dev`, so it never clashes with a store build later. No signing secrets are involved: Xcode keeps the
certificate in the Mac's keychain. Run the script in Terminal on the Mac itself (or a double-clicked `.command` that runs it):
over ssh the login keychain stays locked and signing fails with `errSecInternalComponent`. If `xcode-select` still points at the
command line tools, the script uses `/Applications/Xcode.app` by itself.

## Releasing the iPad app (TestFlight)

`.github/workflows/ios.yml` builds the iPad app on every change. A maintainer starts the upload: **Actions > iPad > Run workflow**
on `main`, tick *Upload this build to TestFlight*, and the owner approves the `testflight` environment. Nothing else is needed in
App Store Connect. `scripts/ios-testflight.sh` builds with the newest Xcode 26 on the runner (Apple takes only builds from the iOS 26 SDK; it stops early if the SDK is older), fails the job when the export or upload fails (`scripts/ios-testflight-export.sh`), and then runs `scripts/ios-testflight-group.py` with the same API key, which

1. waits (at most 40 minutes, printing only changes) until Apple has processed the build, and fails with Apple's state if it is INVALID;
2. answers export compliance if Apple still asks (the app says `ITSAppUsesNonExemptEncryption = false` in its Info.plist: the iPad
   build has no encryption of its own, only the system's HTTPS; the phone link's Mbed TLS / AES-GCM is not built there);
3. makes sure the internal group **Core team** exists (every new build goes to it by itself) and adds the testers;
4. writes the build's *What to test* (version and short commit) and adds the build to the group.

It reads before it writes, so running it again changes nothing, and it never deletes a group, tester or build. Testers come from
the `TESTFLIGHT_TESTERS` secret of the `testflight` environment (e-mails are personal data, and variables are not masked): a comma list of e-mails (kept out of the repository
and never printed in the public log; the log says "tester 2 of 2"). Unset, the team's admin users are added when the key may list
users. An internal tester has to be an App Store Connect user already; one that is not is logged ("tester N of M is not an App
Store Connect user") and skipped. `tests/ios_testflight_group_test.py` (test name `ios_testflight_group`)
runs the script against a fake App Store Connect. Members join later through External Testing, by e-mail invitation only.

## Testers

Testers get nothing from a store yet: a tester with an iPad and a Mac installs it themselves (above) or the owner does, and
works through the iPad section of TESTERS.md.
