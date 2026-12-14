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
  seen. A newer genuine token resets that time, so a clock once set forward recovers at the next answer.
- **3 devices per membership.** On a 4th, nobody is signed out: the app lists the three (model, the day each was last
  used) and the member signs one out, which gets the refusal at its next check. Members can ask for a new code (the old one
  stops at its next check).
- **Refunds and disputes:** a refund or a dispute on the latest payment ends the membership at the next check, like a
  cancellation that reached its end.
- **A typo never signs anyone out:** a new code is kept only once the service grants it.

## Owning the app (store apps: membership is optional)

One paid yearly period or four paid monthly ones make the app the member's to keep. The counting rules, what the service
answers and its switch are in the [service's README](../../services/member-worker/README.md#keep-the-app). In the app it is a
separate question: `appOwned()` beside `entitled()`; ownership never makes anyone a member.

- **Token kind 3:** the app is theirs and they are not a member; at most 90 days. A member's grant says the same with flag 8
  (holds until issue + 90 days, past the grant's own end). Flag 16 (the service could not count) keeps the ownership already
  held, to its own end, never longer and never new. A plain grant or a signed refusal ends it. Kind 1 stays at 14 days.
- **Older apps** refuse kind 3 as unknown and count it as offline: they gain no membership, and a grant they hold runs to
  its end. They ignore flags 8 and 16.
- **Read again, not stored:** the app keeps the signed token that said it, and reads the end date from that token at start.
  The install, stale, replay, other-member and clock rules of grants apply.
- **Counted only where the app is sold** (builds with `SCULPTFORGE_STORE_OWN`): there it opens the gate like a purchase,
  with no member thanks or perks. Every other build answers such a code as not active, and it opens nothing.
- **A typed code never takes away:** its answer is folded into what the device holds (so a grant with flag 16 keeps the
  ownership), and another member's ownership code leaves an active membership in place.

## On the device

- The code and the install id are encrypted with an AES-GCM key in the Android Keystore (StrongBox when present), in the
  app's private storage. The token is not secret (signed, bound to the install) and sits with the app's preferences.
- No backups or device transfers of any of it (`allowBackup=false`, data extraction rules exclude everything).
- HTTPS with the platform's own stack and the system's certificate authorities only; cleartext off; no certificate pinning
  (answers are signed, and a pin rotation mistake would lock every member out). One host, compiled in. Answers over 4 KB
  are refused. Nothing about the sign-in is logged.

## The service

A Cloudflare Worker with one SQLite Durable Object. It keeps, per code, the SHA-256 of the code (never the code), the
member's billing customer id, a random opaque id for tokens, and for up to 3 devices: the install hash, the device's
public key, its model and the day it was last seen. Rate limits are keyed by an HMAC of
the IP with a random salt that changes daily and is deleted within two days, and per account (code). No request logs;
hourly counts only, and per member a daily count of 4th-device attempts kept 8 days, for a weekly private report that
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
- A leaked code works until it is replaced, on at most 3 devices (a member who finds theirs signed out learns of it at
  once), and for at most 14 days after the replacement (ownership: 90).
- **Refund or dispute after qualifying:** the next check online recounts and ends the ownership; a device kept offline
  holds it until its token ends, at most 90 days.
- **Code sharing:** a code still reaches 3 devices at a time. A device signed out to make room, then kept offline, holds its
  ownership to the token's end (at most 90 days); sign-outs are limited to 10 a day per code.
- **Replay:** a token is bound to one install and an older answer than the one held is ignored. Someone who puts an earlier
  app-private file back on their own device regains what that token said, never past its own end.
- The service is new attack surface. It takes three small JSON or form requests with fixed fields, has no other input,
  and its tests cover every route, limit and refusal.

## Tests

`tests/test_member_token.cpp` reads tokens made by the service's own encoder (`tests/member_token_fixtures.h`): active,
offline grace, expired, cancelled, past due, signed refusal (and a replayed old one), ownership (kind 3, flags 8 and 16,
restore), tampered bits, foreign keys and installs, key rotation, the clock turned back and set forward, the 4 KB cap. `tests/fuzz/fuzz_parsers.cpp` fuzzes the
reader. `tests/test_store_membership.cpp` covers the gate with sign-in. `services/member-worker/test/` covers the service (grants, refusals, 3 devices and signing one out, device keys, refunds and
disputes, limits, enrol, the report, the APK download).
