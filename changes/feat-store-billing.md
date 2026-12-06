---
added: **Membership in the Google Play build**: the Play build (`scripts/android-build.sh --play`) sells the Member subscription inside the app through Google Play Billing (Help > Membership, the top bar's heart, Preferences > Membership): monthly or yearly at Play's prices, Restore purchases, and Play's own page to manage or cancel it. Each purchase is checked on the device before it counts, and a membership is remembered for a week when Play can't be reached. The Play build still has no internet permission, and it never shows or names the website's membership. F-Droid, the sideloaded APK and the desktop builds have no billing code; nothing changes there. A date from which sculpting would need a membership exists as a build option, off, and can't be switched on yet.
testers:
  - Android (Play internal test track, licence tester account): Help > Membership shows both plans with Play's prices; buy monthly with a test card; the heart turns into the member badge; Restore purchases after a reinstall brings it back; cancel in Play's page, the badge stays until the period ends.
  - Android (Play build, airplane mode after becoming a member): restart the app; still a member; the window says Play isn't answering.
  - Android (sideloaded APK and F-Droid build): Help menu has Support SculptForge (sideload) or nothing (F-Droid); no Membership item.
---
Play build only. Design and the owner's Play Console steps: docs/design/android-stores.md, "Membership in the Play build".
