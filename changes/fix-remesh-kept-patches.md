---
whats_new: **Voxel Remesh again**: remeshing a surface you have sculpted on since the last remesh no longer leaves patches that show on glossy materials.
tour: none (same Voxel Remesh controls; no slide changes)
fixed: **Voxel Remesh** (Tool > Remesh): sculpting on a remeshed surface and remeshing it again could leave a stepped, patchy surface,
  plain on glossy materials, that later remeshes kept. Old points are now reused only where their surroundings match too, and the
  change fades in at the edge of a reused area. An untouched surface still stays as it is when you remesh it again. Reported on Discord.
testers:
  - Any OS: Tool > Remesh, then Inflate and Smooth on the result, a glossy dark material, Tool > Remesh again; no stepped patches in the highlights.
  - Any OS: Tool > Remesh twice without touching the model; the wireframe stays the same.
---
The rule (core/Voxel.cpp keepLatticeVertices): an old point is reused when the new point's edge neighbours all match the old point's edge
neighbours, with a two-ring fade at the border; a match within 0.125 voxel is reused without that (untouched areas have a few points with no
match). Merges next to fix/remesh-checked-result and fix/remesh-fidelity, which change other parts of the same file.
