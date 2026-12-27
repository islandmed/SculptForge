---
changed: We've changed the sculpting engine, and we'd like you to test it. On heavy models, the Standard brush now works in a new way when it raises the surface with Intensity at 50 or below. Stronger strokes, carving (Alt or the pen's eraser), Clay and the other brushes, symmetry, masks, layers and Micro levels don't use the new engine yet; those strokes work as before. Known: parts beside or behind the stroke, that you can't see while you paint, can move, stretch or lose detail. Turn the model and look before you save; undo takes it back. The New engine button at the bottom left of the view turns it off and on. Please tell us what feels right, what feels wrong and what breaks.
---
- core/ScreenSculpt: the stroke on the held picture's depths; core/ScreenSculptLay: laid on the mesh once, on the solver thread, as one undo step.
- app/ScreenFirst.cpp: which strokes go this way, the button, the picture that stands for the next stroke. Clay stays as it was, behind one constant.
- No picture to be had, or graphics in software: the stroke runs as it always has, on the solver thread. A session that ended without closing after using them starts with them off, and the button says so.
- A pre-release keeps its own settings and autosave folder ("SculptForge Beta") beside the stable app's.
- Performance > New Engine is the same switch.
- Every point within the brush, seen or not, takes the stroke's dabs in the mesh's own space with the brush's own formula (ScreenSculpt::onMesh, PlaneKernel::offsetWith). Each dab's plane and the place the pen touches come from a sample of the mesh that goes along with the dabs.
