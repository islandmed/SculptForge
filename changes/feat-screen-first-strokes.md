---
added: New strokes for heavy models. From 2 million points on, a Standard stroke shows on the picture under your pen as you draw and is written onto the model right after you lift. A button at the bottom left of the view turns them off and on, and says when a stroke worked as before and why (symmetry, a mask, layers, another brush).
---
- core/ScreenSculpt: the stroke on the held picture's depths; core/ScreenSculptLay: laid on the mesh once, on the solver thread, as one undo step.
- app/ScreenFirst.cpp: which strokes go this way, the button, the picture that stands for the next stroke. Clay stays as it was, behind one constant.
- No picture to be had, or graphics in software: the stroke runs as it always has, on the solver thread. A session that ended without closing after using them starts with them off, and the button says so.
- A pre-release keeps its own settings and autosave folder ("SculptForge Beta") beside the stable app's.
- Performance > New Strokes is the same switch.
