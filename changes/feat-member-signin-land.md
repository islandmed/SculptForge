---
security: **Member sign-in (Android)**: a signed refusal ends a pass only when it carries that member's own opaque id (the service adds it once the device has proved its key); a refusal for an unknown code applies only while no pass is held, so an answer replayed on the network can no longer lock a member out. The sign-in and enrol public keys are set.
---
Rides with feat/member-signin-apk's dark rollout (no public link, `added:` line held there). The members' APK also goes to the member service's download bucket when `SF_APK_PUBLISH=1` (release tooling only).
