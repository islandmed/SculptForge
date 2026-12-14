---
whats_new: **Android**: panels and menus stay above the system's navigation bar, and a phone or tablet no longer shows the desktop "open in its own window" button or the "drop images on the window" hint.
tour: none (fixes, no slide)
fixed: **Android**: the window's bottom edge now respects the system navigation bar (3-button and gesture), so a menu or panel's last rows are no longer under it.
fixed: **Android and iPad**: palette headers, Controls and the User Guide no longer show the desktop "Open in its own window" button (a touch app has one window); the Reference images section no longer says to drop images on the window.
fixed: **Android and iPad**: the Bench chip beside the title (Sculpt, Paint...) has an outline and a bold arrow on a finger layout, so it reads as the button that switches Benches.
fixed: **Android**: a phone whose screen is set to its highest resolution (a Galaxy Ultra at QHD+, 480 logical px wide) is a phone again, with the folded shelves and the phone tour hints, not the tablet layout.
testers:
  - Android phone, upright, 3-button navigation: View menu (behind the >> button) > Render: the last row can be scrolled fully above the navigation bar; no pop-out icon in the header.
  - Same with gesture navigation, and held sideways.
---
Tests: android_phone_nav_insets (Pixel 10 Pro XL size, 3-button and gesture insets), android_phone_pixel10 (it is a phone: folded shelves, touch layout), ui_scale unit tests for big phones, small tablets and foldables.
