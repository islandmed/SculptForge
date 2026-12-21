---
changed: Nothing a desktop user sees: groundwork for the iPad and Android builds, and steadier Android build checks.
---
Reviewers (cto: billing/auth paths, CI, deps). SCULPTFORGE_STORE_OWN is on in the store scripts, off everywhere else:
core/StoreMembership.{h,cpp} (ownOnce, membersOnly, trial clock), IosStoreKit.swift, PlayBilling.java, android/app/src/play/,
PanelStoreMembership.cpp, StoreBilling.cpp. Yearly members: services/member-worker/ (ships with KEEPER off; needs a deploy, the
Stripe key's invoice permission and the op "yearly" run), core/MemberToken.{h,cpp}, PanelMemberSignin.cpp, `signin_own`.
CI: apt-retry.sh leaves packages.microsoft.com out on runners; android.yml and play.yml stop when ccache is missing and ask
Google's Maven Central mirror first (.github/ci-mirror.init.gradle).
