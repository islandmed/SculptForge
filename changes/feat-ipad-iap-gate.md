---
changed: The membership screen and gate of the store builds now also run on the App Store's subscription (StoreKit 2), next to Google Play's: the same rules (free trial, cancel ends access at the end of the paid period, refund ends it at the next check, 14 days offline), who counts as a member decided in one unit-tested function. Restore, Manage Subscription and the subscription terms are on the screen. Off in every build that doesn't opt in; desktop and Android builds are unchanged.
---
Reviewers: src/app/IosStoreKit.swift (iOS target only, CODEOWNERS), core/StoreMembership.cpp appleSnapshot (the whole policy, tests apple_fold_*), CMake SF_STORE_GATE's Play-key check is Android-only now, docs/ipad.md "Membership". Nothing public says iPad beyond the guide's existing section.
