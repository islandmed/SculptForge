---
changed: **Android (Google Play build):** Help and Preferences > Updates no longer offer "Check for updates", which can't work in a build that has no network access (the store updates the app). Preferences > Updates says so.
testers:
  - Android store build (--store or --play): Help has no "Check for updates"; Preferences > Updates says new versions come from where you installed the app and has no button.
  - Any desktop OS: Help > Check for updates and Preferences > Updates look as before.
tour: none
---
Android store builds stay offline (no INTERNET; decided with cto 12-20). The member-key box (offline, signed) was already hidden there
(kSiteMembershipShown). Guard: Config.cpp and PanelProject.cpp behind `SF_UPDATE_CHECK || !__ANDROID__`; ctest store_offline_controls.
