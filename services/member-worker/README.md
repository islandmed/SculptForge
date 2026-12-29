# SculptForge member sign-in service (Cloudflare Worker)

Android builds are for members. A member types the member code from their welcome mail into the app once; the app asks
this service, which checks the membership and answers with a token signed with Ed25519 that says until when this install
counts as a member (at most 14 days, so a phone offline for two weeks keeps working) and whether the app is theirs to
keep ([below](#yearly-members-keep-the-app)). The app checks the signature with
the public key compiled into it. Design and threat model: [docs/design/member-signin.md](../../docs/design/member-signin.md).

| Request | |
|---|---|
| `POST /v1/token` | `{"code","install_hash","app_version","device_key","device_name","ts","sig"}` (JSON, 1 KB max; `sig` = ECDSA P-256 by the device's Keystore key over the route, install and time) → `200` the token (base64url text), a grant, "the app is yours" or a signed refusal; `409` `{"devices":[…]}` the membership is at the device limit (MAX_DEVICES, 2 by default); `423` too many new devices for this member lately; `400` malformed; `403` not signed by this device's key; `429` rate limited; `503` membership can't be checked right now (the app treats 400/403/429/503 as offline) |
| `POST /v1/devices/remove` | the same fields plus `remove` (a device id from the 409), signed by the new device → signs that device out (a signed-out device can't) |
| `POST /v1/report` | the weekly private report (onboarding tool, enrol key): attempts past the device limit and sign-outs per member, last 7 days; op `yearly`: puts on record who has paid for a year (a dry run unless `apply` is true; counts only); ops `due`, `told`, `codes`, `signins`, `end`: [one-time codes](#one-time-codes) |
| `POST /v1/enrol` | the onboarding tool registers a member's code: `{"payload","sig"}`, Ed25519 under the enrol key, at most 5 minutes old, each nonce once; a new one replaces the old, which stays refused; op `next` ([one-time codes](#one-time-codes)) adds one and replaces nothing |
| `POST /v1/apk` | the members page's form (`code`) → `303` to a link of ours signed for 5 minutes (`GET /v1/apk/file`: the APK streamed from the R2 bucket), or back to the page with `?e=code\|wait\|busy\|none\|down` (`wait`: too many wrong tries from this address; `busy`: this code's downloads today). Without the bucket: GitHub's short-lived URL on the latest members' release |

What it keeps (one SQLite Durable Object): per code, SHA-256 of the code, the member's billing customer id, a random
opaque id that goes into tokens, and for its signed-in devices (up to the device limit) the install hash, the device's public key, its model and the
day it was last seen (the install id itself never leaves the phone); per replaced code (the last 8 of a member, for 30
days) its SHA-256 and the member's opaque id; daily counts of attempts past the device limit and sign-outs per member (8 days). Rate-limit
counters keyed by HMAC(daily random salt, IP), deleted within two days. Hourly counts of grants, refusals and limits.
For a member who has paid for a year: their billing customer id, that payment's id and its date, for as long as the app is
theirs. Nothing is logged. The code is never stored; neither is any name, email or address.

A refund or dispute on the latest charge, or on any charge of the current period (the last 10 charges are read), ends the
membership like a cancellation. That includes a goodwill or partial refund: access ends until the next paid period. Every refusal (unknown code, membership
ended, code replaced, device signed out) is the same signed refusal after the same
minimum time, so the answer doesn't tell a guesser which it was. Limits: 10 requests per IP per minute and 100 a day, 30
per code a day, 1 per install a minute, 5 APK downloads per code a day, 10 device sign-outs per code a day; more than 10
unknown codes from one IP in an hour: it waits 15 minutes, and again after each further one. The limits per IP hold for unknown
codes only: a member's present code, a good download link (20 fetches per link) and a good signed request of the onboarding tool
are never held back by the address they come from. The enrol key has its own limit, 200 enrol and rotate requests a day over all
addresses (`enrolDay` in `LIMITS`): reissuing everybody's codes at once needs it raised first.

## Device limit

The device limit (MAX_DEVICES, 2 by default) is a `[vars]` entry in `wrangler.toml`: an integer 1-10, anything else means
2. A new device at or over it gets the list and signs out until there is a free place. Lowering it signs nobody out. The
apps show at most 8 devices of a longer list, and their wording names 2 devices: change that before shipping another limit.

New devices per member: 6 in any 90 days (`MAX_NEW_DEVICES`), counted per customer, so a new code doesn't start it again. The
7th gets a `423` and isn't signed in; the devices signed in go on, and one of the six may sign in again. This is what bounds a
code passed around by signing devices out and in. The app's message names the 6 and the 90 days.

## One-time codes

With `ONE_TIME = "1"` a code is good for one sign-in, not for as long as somebody has the mail:

- **A new code opens one new device within 7 days.** It is used up in the same write that lists the device, so an answer lost on the
  way costs nothing: the same device asks again and is in. Stripe being down, an ended membership or a limit doesn't use it up.
- **A device signed in goes on with the code it holds**, used up or expired: the service knows it by its install and its key. No
  app version needs an update.
- **A used or expired code on a new device is an unknown code:** the same answer after the same minimum time, under the same
  limits. The member is noted as needing a code. The onboarding tool reads that (`due`), makes one, registers it (`next`) and mails
  it to the address on record. No answer to an app ever says so. The service itself knows no address.
- **A code mailed and not used stays good** when another is asked for. One mail a day while the last code is unused (once it is used, the next goes out at once)
  and five in 30 days per member; past that
  `due` lists the member under `capped`, and a person looks.
- **A code from before** opens one more device within 30 days of the first time the switch was on. It never gets the list of
  devices and can't sign one out. The member is mailed a new one after that sign-in.
- **The download** of the members' APK takes any code of the member that wasn't replaced, used or not, while the membership runs.
- `rotate` ends every code and every device of the member, as before.

Ops for the onboarding tool (`/v1/report`, signed like an enrol): `due` (who to mail: a new code, or only the news of a new
device), `told` (they were), `codes` (counts only, works with the switch off too), `signins` (a member's devices) and `end` (signs one out).

Extra things kept for it, per member: when codes were mailed (30 days), that one is wanted (14 days), and the model and day of new
devices until the member has been told. Codes used up or expired: their SHA-256, at most 16 codes per member.

Turning it on: deploy with `"0"`, run op `codes` and compare the counts, set `"1"`, deploy. The way back is `"0"` and a deploy:
nobody is signed out, and codes open devices up to the limit again. The records only gained fields, so the service version before
this one reads them too.

## Yearly members keep the app

One paid yearly membership makes the store app the member's, also after the plan ends. Monthly members buy the
app's one-time unlock in the store like anyone. With `KEEPER = "1"`:

- The service reads the member's paid invoices from Stripe at each check and records the first payment for a year. Nothing
  the app sends counts. No webhook: the answer comes from Stripe's whole history each time, so nothing can be missed,
  replayed or arrive out of order, and past yearly members get theirs at their next sign-in.
- What earns it: the full price of a yearly membership plan (`YEARLY_PRICES`), in money. A coupon or discount anywhere on the
  invoice, account balance, a credit grant or a credit note, a line below its price, a free trial, a $0 invoice, one marked
  paid by hand, a monthly plan, another product, a proration and a one-off item don't. Credit for the unused time of an
  earlier plan (monthly to yearly) counts when one earlier full-price payment, not returned, covers it.
- What takes it away: any refund or credit note on that payment, in part too, and a dispute, from the day it opens; a dispute
  that is won gives it back. Another good paid year keeps it. A cancelled or ended plan takes nothing away.
- An error, a timeout, an empty or bad `YEARLY_PRICES` or a key without the permission is neither yes nor no, on record or not:
  a member's grant says "unchecked" (flag 16: the app keeps what it holds, to its own end) and anyone else gets a `503` (offline
  to the app). Only a "yes" read from Stripe now is ever sent as one.
- The answer: a member's grant carries flag 8; someone whose membership ended gets a kind 3 answer (the app is theirs, no
  member perks). Both hold for 90 days and each check online renews them, so a returned payment ends it at the next check.
- A clear "no" on a member's grant is flag 32. With none of the three flags (`KEEPER` off, or a service from before them) nobody
  looked, and the app says it can't tell yet instead of "not included"; the next answer that knows puts that right.
- The device limit applies as for members.

Turning it on: add read access to Invoices to the restricted Stripe key, put the ids of the yearly membership's prices or products
in the secret `YEARLY_PRICES` (comma separated), set `KEEPER = "1"`, deploy, then run op `yearly` as a dry run, look at the
counts and run it with `apply`. `discounted` counts those who paid for a year, but less than its full price: they earn nothing,
and the owner decides about them. The weekly report shows `yearly_denied` when the key may not
read invoices, and `yearly_unread` when an answer couldn't be read otherwise (a timeout, another Stripe error, an empty or
bad `YEARLY_PRICES`, a history cut short). Either way the member's app says it hasn't been told yet.

## Test

```sh
node --test test/      # plain Node 20+, no packages
```

CTest runs them too (`member_worker`). The app's token tests (`tests/test_member_token.cpp`) read answers made by
`src/token.js` (`node tests/tools/make_member_token_fixtures.mjs > tests/member_token_fixtures.h`).

## Deploy (owner)

The Cloudflare account that holds `sculptforge.app` is the owner's alone (hardware 2FA); no agent holds its credentials.

1. Keys, once, on the owner's machine: `node keygen.mjs signing signing.key` (put it in with `npx wrangler secret put
   SIGNING_KEY < signing.key`, keep two encrypted offline backups, delete the file) and `node keygen.mjs enrol
   enrol.key` (on the onboarding machine, readable by the onboarding tool only). Each prints its public half: the signing one goes into `src/core/MemberToken.h`
   (`kKeyCurrentHex`), the enrol one into `wrangler.toml` (`ENROL_PUBLIC_KEY`).
2. Secrets: `STRIPE_KEY` (a restricted key, read only: customers, subscriptions, charges, disputes, and invoices for `KEEPER`), and `YEARLY_PRICES` for `KEEPER`. The APK bucket:
   `npx wrangler r2 bucket create sculptforge-member-apk`; each release puts the members' arm64 APK at
   `android/SculptForge-android-arm64-v8a.apk`: `scripts/release.sh` does it with `SF_APK_PUBLISH=1` (R2 S3 API, a token
   for that one bucket, Object Read & Write only, in `~/Work/.sf/secrets/r2-member-apk.env`); by hand: `npx wrangler r2 object put
   sculptforge-member-apk/android/SculptForge-android-arm64-v8a.apk --file APK --remote`.
3. Deploy with a short-lived API token from the account that owns the zone, scoped to Workers Scripts: Edit and R2: Edit
   only (no zone rights), deleted right after the deploy; secrets go in over stdin (`npx wrangler secret put NAME < file`),
   never as arguments. `npx wrangler deploy` creates the Durable Object; the `member.sculptforge.app` custom domain is
   attached by hand in the dashboard (Worker > Settings > Domains & Routes), which is why `wrangler.toml` has no `routes`.

Key rotation: make the next pair, ship apps with it as `kKeyNextHex`, and once most installs have it set `SIGNING_KID=2`
with the new `SIGNING_KEY`; the old key's tokens run out within 14 days.
