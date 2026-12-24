---
fixed: Clay with a big brush no longer leaves fine ripples along a stroke, most visible where two strokes cross on a
  curved form.
testers:
  - A head, Clay at a large size: draw two long strokes that cross. The surface is smooth where they overlap, and builds
    up as high as before.
---
Sculptor::dab places a moving Clay dab as two halves (core/Sculpt.cpp).
