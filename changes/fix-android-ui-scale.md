---
whats_new: **Android tablets**: the interface now fits a big tablet's screen (a 12-inch 2560 x 1600 tablet in landscape shows both trays and every panel), and the interface size is one tap away: **Interface size** on the welcome, **Interface size...** in the **Edit** section of the **Edit** menu, or **Edit > Preferences > Interface > UI scale**.
highlight: A better fit on big Android tablets
fixed: |
  **Interface too large on Android tablets** (reported by sabrjenpho_xyz on Discord): Automatic multiplied the screen's scale by 1.5 on every Android device, so a 12.1-inch 2560 x 1600 tablet in landscape got a 1067 x 667 window that overflowed, and there was no obvious way to make it smaller. On a big tablet (short side 720 dp or more) Automatic now keeps the short side near 800 logical pixels (never below 1.2 times the screen's scale), so landscape shows both trays; phones and small tablets are unchanged.
  The welcome's line about members now wraps instead of being cut off on a tablet or phone.
  **Interface size** on the welcome (**Smaller**, **Larger**, **Automatic**, live) and **Interface size...** in the **Edit** section of the **Edit** menu open the UI scale slider where it is easy to find; both show on Android only.
testers:
  - Android tablet of 10 inches or more, first start: the interface fits in landscape (both trays, no cut-off panel); turn it upright, one tray at a time. Welcome > Interface size: Smaller / Larger resize at once, Automatic goes back.
  - Android phone: looks as in 0.15.5; the welcome's Interface size row works.
  - Android: Interface size... in the Edit section of the Edit menu opens Preferences > Interface at the UI scale slider.
---
Tests: tests/test_ui_scale.cpp (touchUiScale), tests/ui/android_ui_scale.sfui (2560x1600), android_ui_scale_portrait.sfui
(1600x2560), android_ui_scale_phone.sfui (1080x2400); `touch_display W H PERCENT` fakes an Android screen.
The brush Size slider on the top shelf is a little narrower than its label at 800 logical px (any 800 px desktop window):
the portrait test counts it, nothing else may join it.
