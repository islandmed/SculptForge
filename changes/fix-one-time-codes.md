---
changed: **Member sign-in service (iPad, Android):** the service can now give out member codes that open one new device within 7
  days; the next code goes to the member's mail address on record. Devices signed in stay signed in, and no app update is
  needed. This is behind a switch that is off: codes work as before until it is turned on.
---
Service only (services/member-worker), nothing in the app. ONE_TIME = "0" in wrangler.toml. The guide says nothing yet on purpose:
its text (installing.md, "sign in on Android with the member code") changes together with the switch. Not deployed by this branch.
One thing changes with the switch off too: a device that is signed in and signs another one out has to prove its own registered key.
