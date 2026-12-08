---
whats_new: **The welcome window on a phone** is a real phone layout: full width, text at the normal touch size instead of a third of it, rows that wrap, finger-sized buttons, a body that scrolls with a finger and Support SculptForge and Close always in view.
fixed: On a phone-sized touch window (390 x 844, 360 x 780, or held sideways) the welcome window shrank its text to about a third of the touch size (about 7 px) to fit a desktop layout; its rows now wrap, its buttons are at least 44 px and the text keeps the touch UI scale. The footer's Close lines up with its neighbours on tablets, and "Not now" on the small membership cards has an outline on a phone.
testers:
  - Android phone, fresh install, upright and sideways: the welcome window is readable without zooming, scrolls with a finger, and Close and Support SculptForge stay at the bottom.
---
Follows fix-phone-cards-layout. tests/ui/touch_phone_welcome.sfui at 390x844, 360x780 and 844x390; hidpi/welcome_touch_scroll.sfui swipes to Maya now (taller rows).
