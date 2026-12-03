---
whats_new: **Mask shapes follow Back faces, View angle and Visible surface only**: a Ctrl-drag rectangle, Lasso Mask or Circle Mask no longer masks through the model when you ticked them.
fixed: A Ctrl-drag mask rectangle (and Lasso Mask, Circle Mask) masked straight through the model, ignoring **Back faces**, **View angle** and **Visible surface only** from the brush. Now it honours them when they are ticked; with all off it masks through as before.
member_request: true
testers:
  - Any OS: Clay, tick Back faces and View angle (Sculpt > Brush > Auto-masking); from the top view Ctrl-drag a rectangle from beside the head across it; the underside stays unmasked.
  - Untick them: the same drag masks through the head, as before.
---
Shared facing weight (core/AutoMask.h FacingWeight) and visibleAlong (core/Sculpt.h); mask_rect / mask_lasso take auto_mask and visible_only. Test: tests/test_mask_rect_visibility.cpp.
