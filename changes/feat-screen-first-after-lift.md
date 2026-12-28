---
fixed: On heavy models the window hesitates less right after you lift the pen: the timeline and the size readout no longer read the model again in that moment.
---
- core/Timeline: prepare() (the thread that laid the stroke) and takePrepared() (with the step's push, whole or not at all; else sync() as before).
- The size readout's box is Mesh::bounds() as before, worked out by the same thread. SF_STROKE_LOG says why a stroke's copy was not taken.
- core/FrameSpans.h: SF_FRAME_SPANS=ms names the parts of a slow frame (SF_FRAME_LOG).
- A painted stroke goes to the graphics card in shares over several frames while its picture stands, and one frame swaps them in; if the card has no room, all at once as before.
- The coarse levels of a painted stroke (what a turning view draws of a heavy model) are made beside the frames and swapped in with its points; none are made while the pen is down.
- Whatever draws the whole model meanwhile waits for that (the Parts panel's little pictures, the silhouette, a Still Render under way) or finishes it at once and says so in the log (save, screenshot, turntable, undo, the next stroke). The autosave waits at most 10 s, then saves in the next moment the pen is up.
- The vertex buffer of a model is GL_STATIC_DRAW: after a swap the first frame no longer waits for the driver to move it.
