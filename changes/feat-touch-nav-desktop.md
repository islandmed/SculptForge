---
whats_new: "**Fingers navigate, pen sculpts**: on a touch screen with a pen, one finger turns the view, two fingers pan, pinch and twist it, a two-finger tap undoes, and the pen sculpts. It starts on once a pen has been used on the computer; **Edit > Preferences > Input > Fingers navigate, pen sculpts** turns it on or off."
highlight: Touch screen with a pen: fingers navigate, the pen sculpts
added: "**Fingers navigate, pen sculpts** (Preferences > Input): on a desktop touch screen, one finger on the 3D view orbits it (it no longer sculpts), two fingers pan, pinch and twist as before, a two-finger tap undoes, and fingers that land beside the pen's hand are ignored; the pen sculpts as ever. On by default once a pen has been used on the computer, off until then and on Android, where a finger sculpts; the setting overrides either way."
testers:
  - "Windows or Linux touch screen with a pen: bring the pen near the screen once, then drag one finger over the model: the view turns, nothing is sculpted. Draw with the pen: it sculpts."
  - "Two fingers pan, pinch and twist; a quick two-finger tap undoes the last pen stroke. Rest your palm while drawing: the view must not move."
  - "Edit > Preferences > Input > Fingers navigate, pen sculpts: switch it off; a finger sculpts again."
---
UI test touch_finger_nav drives synthetic finger and pen events (touch_stroke, touch_pinch, touch_multi, pen_stroke, pen_enter).
The finger's press runs App::onMouseDown with touchOrbitPress_ set (Touch.cpp), so the corner orientation widget still takes
a finger on it. Reuses the two-finger gestures and MultiTap from the Android touch gestures; palm rejection follows the setting.
