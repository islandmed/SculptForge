---
tour: none (store builds only, no slide)
added: **App unlock** (iPad and Android store versions): next to the membership, a one-time purchase that opens the app on that
  store account. It is just the app; a membership still supports the project and gets betas, votes and requests, and an active
  membership already includes the app. Both are on the first screen with the store's own prices, **Restore purchases** covers
  either, and a remembered unlock keeps the app working offline.
---
Reviewers (cto: billing/auth paths): core/StoreMembership.{h,cpp} (fold, cache, gate), src/app/IosStoreKit.swift, PlayBilling.java,
PanelStoreMembership.cpp (two options + Restore), stand-in store switches in StoreBilling.cpp. No price is in the repository:
the stand-in's number is a placeholder; real prices come from the stores. Public text announces the unlock's existence: hold the
release notes until the members have been told.
