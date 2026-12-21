# SculptForge member sign-in service (Cloudflare Worker)

Android builds are for members. A member types the member code from their welcome mail into the app once; the app asks
this service, which checks the membership and answers with a token signed with Ed25519 that says until when this install
counts as a member (at most 14 days, so a phone offline for two weeks keeps working) and whether the app is theirs to
keep ([below](#yearly-members-keep-the-app)). The app checks the signature with
the public key compiled into it. Design and threat model: [docs/design/member-signin.md](../../docs/design/member-signin.md).

| Request | |
|---|---|
| `POST /v1/token` | `{"code","install_hash","app_version","device_key","device_name","ts","sig"}` (JSON, 1 KB max; `sig` = ECDSA P-256 by the device's Keystore key over the route, install and time) → `200` the token (base64url text), a grant, "the app is yours" or a signed refusal; `409` `{"devices":[…]}` the membership is at the device limit (MAX_DEVICES, 3 by default); `400` malformed; `403` not signed by this device's key; `429` rate limited; `503` membership can't be checked right now (the app treats 400/403/429/503 as offline) |
| `POST /v1/devices/remove` | the same fields plus `remove` (a device id from the 409), signed by the new device → signs that device out (a signed-out device can't) |
| `POST /v1/report` | the weekly private report (onboarding tool, enrol key): attempts past the device limit and sign-outs per member, last 7 days; op `yearly`: puts on record who has paid for a year (a dry run unless `apply` is true; counts only) |
| `POST /v1/enrol` | the onboarding tool registers a member's code: `{"payload","sig"}`, Ed25519 under the enrol key, at most 5 minutes old, each nonce once; one code per member, a new one replaces the old, which stays refused |
| `POST /v1/apk` | the members page's form (`code`) → `303` to a link of ours signed for 5 minutes (`GET /v1/apk/file`: the APK streamed from the R2 bucket), or back to the page with `?e=code\|busy\|none\|down`. Without the bucket: GitHub's short-lived URL on the latest members' release |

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
per code a day, 1 per install a minute, 5 APK downloads per code a day; 5 unknown codes from one IP in an hour block it
for a day; 10 device sign-outs per code a day.

## Device limit

The device limit (MAX_DEVICES, 3 by default) is a `[vars]` entry in `wrangler.toml`: an integer 1-10, anything else means
3. A new device at or over it gets the list and signs out until there is a free place. Lowering it signs nobody out. The
apps show at most 8 devices of a longer list, and their wording names 2 devices: change that before shipping another limit.

## Yearly members keep the app

One paid yearly membership makes the store app the member's for good, also after the plan ends. Monthly members buy the
app's one-time unlock in the store like anyone. With `KEEPER = "1"`:

- The service reads the member's paid invoices from Stripe at each check and records the first payment for a year. Nothing
  the app sends counts. No webhook: the answer comes from Stripe's whole history each time, so nothing can be missed,
  replayed or arrive out of order, and past yearly members get theirs at their next sign-in.
- What earns it: money paid for a yearly plan. A free trial, a $0 invoice, an invoice covered by account credit or marked
  paid by hand, a monthly plan, a proration and a one-off item don't.
- What takes it away: that payment refunded in full, or lost to a chargeback, unless another paid year remains. A
  cancelled or ended plan doesn't, nor a partial refund (it ends the membership's current period, as above). While a
  dispute is open nothing changes: it takes nothing away and earns nothing new.
- An error, a timeout or a key without the permission never reads as "no": what is on record counts, a member's grant says
  "unchecked" (flag 16: the app keeps what it holds) and anyone else gets a `503` (offline to the app).
- The answer: a member's grant carries flag 8; someone whose membership ended gets a kind 3 answer (the app is theirs, no
  member perks). It has no end of its own: the app keeps the last confirmed answer until a newer one says otherwise.
- The device limit applies as for members.

Turning it on: add read access to Invoices to the restricted Stripe key, set `KEEPER = "1"`, deploy, then run op `yearly`
as a dry run, look at the counts and run it with `apply`. The weekly report shows `yearly_denied` when the key may not
read invoices.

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
2. Secrets: `STRIPE_KEY` (a restricted key, read only: customers, subscriptions, charges, disputes, and invoices for `KEEPER`). The APK bucket:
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
