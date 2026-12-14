---
tour: none (nothing on screen changes)
changed: Store versions: groundwork behind a build switch that is off. The app behaves as before.
---
Reviewers (cto: billing/auth paths). SCULPTFORGE_STORE_OWN, default off: core/StoreMembership.{h,cpp} (membersOnly, trial
clock, keep rule), src/app/IosStoreKit.swift, PlayBilling.java, android/app/src/play/, PanelStoreMembership.cpp, StoreBilling.cpp.
Member codes: core/MemberToken.{h,cpp}, services/member-worker/, PanelMemberSignin.cpp, PanelProject.cpp (`signin_own`).
Checks: tests/store_build/check_store_release.py, check_signin_own_kept.py, tools/ci/store_t0.sh (T0's store job runs the
flows with the switch off and on, then the member-code flows with sign-in on, both settings).
