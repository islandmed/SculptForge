---
whats_new: **Smoother Crease**: the Crease brush's falloff is smoother from the core to the edge (suggested in the 2026-12 members session). It carves a groove with gentler walls and no hard rim.
member_request: true
tour: none (a feel change in one brush, no slide)
changed: **Crease's falloff is smoother from the core to the edge** (suggested in the 2026-12 members session): its groove depth now eases
  out as a mix of the falloff and its square, so its walls are gentler and the groove still ends with a zero slope at the
  brush edge (no visible rim). The Falloff slider's range, every other brush's falloff and every saved brush setting stay as they were.
testers:
  - Crease on a curved form at Falloff 0, a short stroke: the groove reads as soft-walled, not a hard cut; no ring at the brush edge.
  - Standard and Clay strokes look the same as in the last version.
---
Crease only: the depth term f*f became creaseDepth(f) = 0.85 (f + f*f) / 2 (core/SculptKernel.h) in the kernel, its carried derivative, the
micro grid, the brush ghost and the ghost GLSL. Standard, Clay, Sharp Crease keep their profiles.
