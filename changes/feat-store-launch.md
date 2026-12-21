---
tour: none (store builds only; their quick tour's last stop has its own text)
added: Yearly members keep the Android app for good: after a paid yearly membership ends, your member code still opens SculptForge on your devices.
changed: The iPad and Google Play versions are being prepared as a free download with a 7-day trial and a one-time purchase. Nothing is in the stores yet.
---
Reviewers (cto: billing/auth paths, CI, deps). SCULPTFORGE_STORE_OWN is on in the store scripts, off everywhere else:
core/StoreMembership.{h,cpp} (ownOnce, membersOnly, trial clock), IosStoreKit.swift, PlayBilling.java, android/app/src/play/,
PanelStoreMembership.cpp, StoreBilling.cpp. Yearly members: services/member-worker/ (ships with KEEPER off; needs a deploy, the
Stripe key's invoice permission and the op "yearly" run), core/MemberToken.{h,cpp}, PanelMemberSignin.cpp, `signin_own`.
CI: apt-retry.sh leaves packages.microsoft.com out on runners; android.yml and play.yml stop when ccache is missing and ask
Google's Maven Central mirror first (android/ci-mirror.init.gradle).
