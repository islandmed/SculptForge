---
changed: We've changed the sculpting engine, and we'd like you to test it. On heavy models, the Standard brush now works in a new way. Carving (Alt or the pen's eraser), symmetry, masks, layers and Micro levels don't use the new engine yet; those strokes work as before. Known: parts beside or behind what you paint, such as a loose fold you can't see from the front, can get stretched smooth, so turn the model and look. The New engine button at the bottom left of the view turns it off and on. Please tell us what feels right, what feels wrong and what breaks.
---
- core/ScreenSculpt: the stroke on the held picture's depths; core/ScreenSculptLay: laid on the mesh once, on the solver thread, as one undo step.
- app/ScreenFirst.cpp: which strokes go this way, the button, the picture that stands for the next stroke. Clay stays as it was, behind one constant.
- No picture to be had, or graphics in software: the stroke runs as it always has, on the solver thread. A session that ended without closing after using them starts with them off, and the button says so.
- A pre-release keeps its own settings and autosave folder ("SculptForge Beta") beside the stable app's.
- Performance > New Engine is the same switch.
- Every point within the brush takes the stroke's dabs at its own place and depth (ScreenSculpt::wayAt), seen or not. The distance along the surface isn't in it yet.
