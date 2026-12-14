# SculptForge member sign-in service (Cloudflare Worker)

Android builds are for members. A member types the member code from their welcome mail into the app once; the app asks
this service, which checks the membership and answers with a token signed with Ed25519 that says until when this install
counts as a member (at most 14 days, so a phone offline for two weeks keeps working) and whether the app is theirs to
keep ([below](#keep-the-app)). The app checks the signature with
the public key compiled into it. Design and threat model: [docs/design/member-signin.md](../../docs/design/member-signin.md).

| Request | |
|---|---|
| `POST /v1/token` | `{"code","install_hash","app_version","device_key","device_name","ts","sig"}` (JSON, 1 KB max; `sig` = ECDSA P-256 by the device's Keystore key over the route, install and time) → `200` the token (base64url text): a grant, "the app is yours" or a signed refusal; `409` `{"devices":[…]}` the membership has its 3 devices; `400` malformed; `403` not signed by this device's key; `429` rate limited; `503` membership (or, for an ended one, what was paid) can't be checked right now (the app treats 400/403/429/503 as offline) |
| `POST /v1/devices/remove` | the same fields plus `remove` (a device id from the 409), signed by the new device → signs that device out |
| `POST /v1/report` | the weekly private report (onboarding tool, enrol key): 4th-device attempts per member, last 7 days; `keeper_denied` when the key was refused the invoice list |
| `POST /v1/enrol` | the onboarding tool registers a member's code: `{"payload","sig"}`, Ed25519 under the enrol key, at most 5 minutes old, each nonce once; one code per member, a new one replaces the old |
| `POST /v1/apk` | the members page's form (`code`) → `303` to a link of ours signed for 5 minutes (`GET /v1/apk/file`: the APK streamed from the R2 bucket), or back to the page with `?e=code\|busy\|none\|down`. Without the bucket: GitHub's short-lived URL on the latest members' release |

What it keeps (one SQLite Durable Object): per code, SHA-256 of the code, the member's billing customer id, a random
opaque id that goes into tokens, and for up to 3 devices the install hash, the device's public key, its model and the
day it was last seen (the install id itself never leaves the phone); daily counts of 4th-device attempts per member
(8 days). Rate-limit
counters keyed by HMAC(daily random salt, IP), deleted within two days. Hourly counts of grants, refusals and limits.
Nothing is logged. The code is never stored; neither is any name, email or address.

A refund or dispute on the latest charge ends the membership like a cancellation. Every refusal (unknown code, membership
ended, code replaced, device signed out) is the same signed refusal after the same
minimum time, so the answer doesn't tell a guesser which it was. Limits: 10 requests per IP per minute and 100 a day, 30
per code a day, 1 per install a minute, 5 APK downloads per code a day; 5 unknown codes from one IP in an hour block it
for a day; 10 device sign-outs per code a day.

## Keep the app

Membership (perks, the members' APK) and owning the app are separate. The app is theirs after **one paid yearly period or
four paid monthly ones**; months and years are not added together. It is counted from the customer's paid invoices on every
token request and nothing about it is stored.

A period counts only when its own subscription line was paid in full with money: no trial, `$0`, coupon, discount, account
credit, credit note or invoice marked paid by hand, and any refund (also partial) or dispute takes it out. Prorations,
one-off charges and two subscriptions over the same time add nothing. A plan switch that takes unused time off the price
counts only when that time was itself paid. Amounts are compared only inside their own invoice, so any currency and any
older price works. Every subscription price on the account counts as membership: **a new recurring product needs a product
filter here first.**

| `KEEPER = "1"`, the member is | count says yes | count says no | count unreadable |
|---|---|---|---|
| active | grant + flag 8 (theirs until issue + 90 days) | plain grant (ends ownership) | grant + flag 16 (keeps what the app holds) |
| ended | kind 3: "yours, not a member", at most 90 days | signed refusal | `503` |

Unreadable is any failure: 401/403 (also counted as `keeper_denied`), 429, 5xx, a timeout (4 s), more than 5 pages of 100
invoices or more lines on one invoice than Stripe lists with it, unless the answer was already yes. With `KEEPER` anything
but `"1"` no invoice is read, no kind 3 or flag 8/16 is ever sent, and every answer is the membership's alone.

The count's requests send `Stripe-Version: 2025-02-24.acacia` (the last version with `invoice.charge` and the line's
`price`); the other requests are as before. **The key needs one more read-only permission: Invoices: Read** (the expanded
charge is covered by Charges: Read, which it has). If Stripe still refuses, the key's request log in the dashboard names
the missing permission.

Turning it on: deploy with `KEEPER = "0"`, add **Invoices: Read** to the restricted key, check it in the dashboard, then set
`KEEPER = "1"` and deploy; the next weekly report must show no `keeper_denied`. Don't turn it off again once on: "off"
answers plain grants and refusals, and both tell the app that nothing is owned.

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
2. Secrets: `STRIPE_KEY` (a restricted key, read only: customers, subscriptions, charges, disputes, and invoices before
   `KEEPER = "1"`, [above](#keep-the-app)). The APK bucket:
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
