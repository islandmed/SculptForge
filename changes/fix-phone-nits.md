---
fixed: On a phone, the look tiles in the welcome window shrink a long name to fit instead of cutting it off, and a tooltip or brush ring no longer stays on screen where a finger lifted.
testers:
  - Android phone or iPad: swipe the welcome window starting on a button, then lift; no tooltip stays on screen. The Look tiles show their full names.
---
Follows fix-phone-welcome-layout. tests/ui/touch_phone_welcome.sfui asserts clipped_labels, tooltip_shown and brush_ring_drawn (new queries).
