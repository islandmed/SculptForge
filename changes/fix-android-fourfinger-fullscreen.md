---
whats_new: **Four-finger tap on Android**: it now hides the panels for a clean canvas (tap again to bring them back), and four fingers may land a little less together.
fixed: **Android four-finger tap** did nothing (the app already fills an Android screen, so Fullscreen had nothing to change): it now toggles Clean view, the 3D view alone, and a second tap brings the panels back. Four fingers may land up to a quarter of a second apart (was 0.15 s) and still count as a tap.
member_request: true
testers:
  - Android, Preferences > Input > Touch gestures on: tap the model with four fingers at once; the panels hide and a note says how to leave. Tap again: they return.
  - A slow four-finger landing (about a fifth of a second) still counts; a pan or pinch with four fingers does not.
---
Brief: BRIEF.md of fix/android-fourfinger-fullscreen. Desktop touch screens keep real fullscreen.
