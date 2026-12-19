---
tour: none (a bug fix, no slide changes)
whats_new: **Hide after Dynamic topology**: hiding part of a Part you sculpted with Dynamic on no longer draws a mess of spiky shards.
fixed: **Spiky shards after Hide with Dynamic topology**: Dynamic merges triangles as it goes, so the surface holds fewer
  triangles than the layout the view was built for; Hide (or Show all, Isolate) then sent that layout's last triangles
  into a buffer sized for the smaller mesh, the graphics driver refused it, and the rest drew as long spiky triangles
  over the model (the mesh itself was fine; Undo, reopening, or any full redraw cleared it). The buffer now matches the
  layout. A UI test (dyntopo_hide) now fails on any graphics-driver error after Dynamic strokes and a hide. Part of #244,
  thanks @cheteron.
testers:
  - Quad Remesh a sphere (about 5000 quads, symmetry on), turn Dynamic on and make a dozen Crease and Smooth strokes, then hide
    a rectangle (Ctrl+Shift drag) and orbit: the surface stays whole, no shards, with wireframe on and off.
  - Keep sculpting with Dynamic after the hide, then Show all: still whole.
---
Reproduced on the PC with SF_GL_DEBUG: "GL_INVALID_VALUE in glBufferSubData(offset 0 + size 61476 > buffer size 59676)" in
Renderer::uploadIndices after Dynamic collapses (layout 10,246 triangles, mesh 9,946). Mesa leaves a new buffer zeroed
(nothing drawn), other drivers leave junk, so the pixels only differ on some GPUs; the test counts GL errors.
