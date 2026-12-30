---
fixed: On a heavy model, a tool you switch on right after drawing now takes your next drag, even while your last strokes are still being finished. Push along curve, Line Gradient, Capture from view, the Mask brush, the Face group brush, Adjust Stencil and Adjust Reference could paint one more stroke instead.
---
- App::PressTool lists every mode a press goes to instead of the brush; toolNow, useTool and same go with it. A press held for the Eyedropper, Capture from view or Place panels uses that mode up: the next held one is a stroke again.
- The mode matrix fails for a mode that takes the drags and isn't in PressTool.
