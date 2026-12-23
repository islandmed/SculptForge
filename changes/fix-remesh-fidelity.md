---
whats_new: **Voxel Remesh keeps your sculpt smooth**: Clay strokes come out less grainy after a remesh.
tour: none (same Voxel Remesh controls, a smoother result; no slide changes)
fixed: **Voxel Remesh** (Tool > Remesh, #193): areas laid in with Clay could come out grainy. The tiny facets a stroke leaves in the mesh
  (invisible under smooth shading) were sampled by the grid and showed up as blotches; the distance field is now low-passed
  where the surface is smooth, keeping tips, creases and thin parts sharp, and the volume is held (0.02% or less). A mesh that already came
  out of Voxel Remesh is remeshed as before. A remesh with
  Keep Masked on leaves the low-pass out, so the masked part still joins the new surface as before.
testers:
  - Any OS: sculpt a few overlapping Clay strokes (Dynamic on), zoom in, Tool > Remesh at the default; the stroked area has less grain after the remesh than in 0.16.23, and nothing looks worse (try a glossy material).
---
Keep Masked: the stitch (KeepMasked.cpp) is tuned to the unsmoothed surface; with the low-pass the lion's stripe at 300 was refused
(0.13.1 candidate, pulled). The stitch itself is brittle on the lion whatever the surface (2 to 9 of 21 resolutions between 200 and 400
are refused, with or without the low-pass): a follow-up.
Resolutions above 512 use the brick grid, which has no low-pass: its cells are already finer than the facets.
