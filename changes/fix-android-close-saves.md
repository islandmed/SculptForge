---
whats_new: **Android**: closing SculptForge with Back, a window's X or a swipe keeps unsaved work and brings it back at the next start.
tour: none (a fix, no slide)
fixed: Android: when the system closed the app's window with unsaved work, "Save changes?" waited where nobody could see it and the app
  lived on without a window, which the next start could run into. Now the work is saved, the app ends, and the next start restores it.
testers:
  - Android: sculpt, don't save, leave with Back (or a window's X), open SculptForge again: it starts and the sculpt is there, no question asked.
---
