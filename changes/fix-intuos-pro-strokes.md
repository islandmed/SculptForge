---
fixed: **Wacom Intuos Pro strokes on Linux**: on Wayland, about half of pen strokes were silently
  dropped — the touch-down Wayland frame also carries a hover distance, and SDL reported pressure=0
  for the whole frame; the stroke-start pressure guard never cleared and the stroke never began.
  Pens that show this (Intuos Pro and other tablets with a hover-distance axis) now start strokes
  reliably. Older tablets such as the Bamboo that do not send hover distance were unaffected.
testers:
  - Wacom Intuos Pro on Linux (Wayland or X11): draw 20 short strokes by lifting and re-pressing
    the pen between each; all 20 should register. Before the fix roughly half were lost.
  - Wacom Bamboo (or any tablet without a hover-distance axis) on Linux: same test, should still
    work as before.
  - Preferences > Tablet > Troubleshooting details > Last stroke's pressure: should show a real
    range (e.g. 0.05 to 0.80) instead of 0.000 to 0.000 for a missed stroke.
---
Root cause: PenPressureTracker::sample() holdLostZero guard required sinceDown_ && raw_ > kContact
to hold a pressure=0 sample. The first PEN_AXIS after PEN_DOWN always arrives with sinceDown_=false
(just reset by touchDown()), so the guard did not fire, raw_ was set to 0, and readyForFirstDab()
never returned true. Fixed by extending the guard to also cover the first sample of a new stroke
when the pen has previously shown real pressure (pressed_=true), and by keeping savedRaw_ (the last
confirmed non-zero pressure) so the check still works when raw_ was reset to 0 by hover events or a
sub-kContact stroke tail.
