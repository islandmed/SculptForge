# Member sign-in (Android)

SculptForge on Android is for members. The Google Play build sells the membership through Play Billing
([android-stores.md](android-stores.md)); members who joined on the website sign in with the **member code** from their
welcome mail. The members' APK (a sideloaded build, downloaded from the members' page of the website) has only the sign-in.
Desktop builds have none of this: they stay free and never contact the service.

## How it works

1. A member types the code once (Help > Membership, or the membership screen). It is 26 letters and digits (128 random
   bits); case, spaces and dashes don't matter.
2. The app sends `{code, install_hash, app_version, device_key, device_name, ts, sig}` to
   `https://member.sculptforge.app/v1/token`. `install_hash` is the SHA-256 of a random install id made on first start (a
   new one after a reinstall; never a hardware id); the install id itself never leaves the device. `device_key` is the
   public half of an EC P-256 key made in the Android Keystore (never exportable) and `sig` its signature over the request
   time and the install: the service keeps the key the device first signed in with, so a copied install id or token
   can't be refreshed from another device. `device_name` is the model (`Build.MODEL`), shown in the device list below.
3. The service ([services/member-worker](../../services/member-worker/README.md)) checks the membership and answers with a
   **token** signed with Ed25519: who (an opaque id), which install, issued at, ends at. The app checks the signature with
   a public key compiled into it ([src/core/MemberToken.h](../../src/core/MemberToken.h)) before it reads anything else.
4. The app asks again at start, when it comes back to the front, and every 12 hours while it runs. Nothing else goes out:
   no analytics, no telemetry.

## Rules

- **A token lasts at most 14 days** (the app enforces it too). A renewing membership gets the full 14 days, so a device
  offline for up to two weeks keeps working; three days before the end it says "Connect once to keep your membership
  active". A cancelled membership ends at the end of the period paid for; a failed payment gets three more days.
- **Only a signed refusal ends access early** (the membership ended, the code was replaced, the device was signed out).
  Anything else, an error page, a timeout, a rate limit, a failed TLS connection, a token that doesn't verify, counts as
  *offline*: the token already held stays until its end. A refusal ends a pass only if it carries that member's opaque id
  (the service adds it once the device has proved its key); a refusal for an unknown code carries none and applies only
  while no pass is held. So someone on the network can make the app think it is offline, never lock a paying member out.
- **Locked still means your files:** the membership screen opens, saves and exports your own scenes; only sculpting and
  other scene-changing tools wait for a membership. The gate never closes in the middle of a session, only at start or
  when the app comes back to the front.
- **The clock:** a token is refused while the device's clock reads more than a day before the latest time the app has
  reached. The time the app spent running counts too (saved once an hour), so a clock that stands still uses a token up. A
  newer genuine token resets that time, so a clock once set forward recovers at the next answer.
- **One-time codes** (the service's `ONE_TIME` switch): a code opens one new device within 7 days. The device goes on with it; a
  second one gets its own code: typing the used one there is refused like an unknown code, and a new one goes to the member's mail
  address on record, never into an answer. Rules: services/member-worker/README.md.
- **2 devices per membership.** On a third, nobody is signed out: the app lists the two (model, the day each was last
  used) and the member signs one out, which gets the refusal at its next check and can't sign out others. Members can ask
  for a new code: every device signed in with the old one gets the refusal at its next check.
- **6 new devices per member in any 90 days,** across code changes: a 7th isn't signed in and the app says why. Devices signed
  in already go on.
- **Refunds and disputes:** a refund or a dispute on the latest payment, or on any payment for the current period, ends
  the membership at the next check, like a cancellation that reached its end.
  A goodwill or partial refund in the current period counts too: access ends until the next paid period.
- **Yearly members keep the app:** one paid yearly membership makes the store app theirs, also after the plan ends.
  The service works it out from Stripe's paid invoices and keeps the payment's id and date. Only the full price paid in money
  counts (no coupon, trial or credit), and any refund or an open or lost chargeback of it, with no other paid year, takes it back
  (rules: services/member-worker/README.md). A member's token says it with a flag; after the membership a token of its own kind
  does, which gives no member perks. Either holds for 90 days and is renewed silently at every check online; two weeks before
  the end, and after it, the app says to go online once. It opens the store builds that sell
  the app (iPad) and the members' APK. A monthly member tries or buys the app in the store like anyone.
- **A typo never signs anyone out:** a new code is kept only once the service grants it.

## On the device

- The code and the install id are encrypted with an AES-GCM key in the Android Keystore (StrongBox when present), in the
  app's private storage. The token is not secret (signed, bound to the install) and sits with the app's preferences.
- No backups or device transfers of any of it (`allowBackup=false`, data extraction rules exclude everything).
- HTTPS with the platform's own stack and the system's certificate authorities only; cleartext off; no certificate pinning
  (answers are signed, and a pin rotation mistake would lock every member out). One host, compiled in. Answers over 4 KB
  are refused. Nothing about the sign-in is logged.

## The service

A Cloudflare Worker with one SQLite Durable Object. It keeps, per code, the SHA-256 of the code (never the code), the
member's billing customer id, a random opaque id for tokens, and for up to 2 devices: the install hash, the device's
public key, its model and the day it was last seen. A replaced code keeps only its hash and the member's opaque id (the
last 8 per member, for 100 days), so its refusal ends the passes made with it. For a yearly member, the payment's id and
date. Per member, the install hashes of new devices and when they came, for 90 days. Rate limits are keyed by an HMAC of
the IP with a random salt that changes daily and is deleted within two days, and per account (code). No request logs;
hourly counts only, and per member daily counts of third-device attempts and sign-outs kept 8 days, for a weekly private report that
also lists refund-then-resubscribe patterns. The report only flags: nothing acts on a member automatically. Every
refusal is the same signed answer after the same minimum time, so it doesn't tell a guesser which case it was. The billing
check uses a restricted, read-only key. The signing key exists only as a Worker secret plus two encrypted offline backups;
it is not the app-signing or update-signing key. Codes are registered by the onboarding tool with requests signed by a
separate enrol key, each at most 5 minutes old and usable once; one code per member.

## The members' APK

Downloaded from the website's members' page: the member enters their code, the service checks it and sends the browser to
a download link of its own, signed and good for 5 minutes, that streams the APK from the service's storage (each release
replaces it). There is no public APK URL. The members' APK has no
update check (members hear about each release in the members' channel) and its one permission is INTERNET.

## Google Play

The Play build keeps Play Billing for buying. The code box there is for existing members only and names no price, link or
other way to pay. Turning sign-in on in the Play build (`SF_PLAY_SIGNIN=1`) brings the INTERNET permission back, so its
Data safety answers change first: collected: app activity (membership state) and a user id (the install hash), linked to
the member, for app functionality, not for tracking, encrypted in transit, deleted on request (rate-limit data within two
days; install hashes, device keys and models until the device is signed out or the code is replaced, or on request); and
device or other ids (the device model).

## Accepted risks

- A patched source build or a rooted device can unlock locally. The source is open; the gate is for the official builds.
- With one-time codes a leaked code is worth at most one sign-in, and the member gets a mail that names the device. Without them it works until it is replaced, on at most 2 devices (a member who finds theirs signed out learns of it at
  once). After the replacement a device using it ends at its next check; one kept offline, after at most 14 days (90 for a yearly
  member's app).
- The service is new attack surface. It takes three small JSON or form requests with fixed fields, has no other input,
  and its tests cover every route, limit and refusal.

## Tests

`tests/test_member_token.cpp` reads tokens made by the service's own encoder (`tests/member_token_fixtures.h`): active,
offline grace, expired, cancelled, past due, signed refusal (and a replayed old one), tampered bits, foreign keys and
installs, key rotation, the clock turned back and set forward, the 4 KB cap. `tests/fuzz/fuzz_parsers.cpp` fuzzes the
reader. `tests/test_store_membership.cpp` covers the gate with sign-in. `services/member-worker/test/` covers the service (grants, refusals, the device limit and signing one out, device keys, refunds and
disputes, limits, enrol, the report, the APK download).
