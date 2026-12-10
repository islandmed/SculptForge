---
member_request: true
fixed: **Voxel Remesh** of a Part made by merging Parts whose shells overlap (a shoulder pushed into a chest, a duplicate nudged a little, then Merge down) no longer leaves pepper-like noise and small holes along the crossings: the union of the overlapping volumes is the solid, so the result is one clean closed surface, with or without Keep Face Groups, at any Resolution.
testers:
  - Two Parts that overlap (a sphere and a box pushed through it, or a Part and a duplicate moved a little), Merge down into one Part, Voxel Remesh at Resolution 300 to 500 with Keep Face Groups on and off. The surface along the crossing lines is smooth and closed: no pits, no loose specks, no holes, and no faces left inside.
  - Resolution above 512 (the brick grid) on the same Part: the same clean surface.
  - A single sphere or head, Voxel Remesh as before: same result and speed.
---
Voxel.cpp / VoxelSparse.cpp sign pass. The nearest triangle's side only says which side of ITS shell a sample is on; a sample just outside one shell and inside another was called outside whenever the other shell's surface was within about 3 cells (the buried-surface probe 2.5 cells out lands outside it, or, at a shallow crossing, the normal runs a long way inside the other shell), so the iso-surface kept a skin of the buried shell: pits, handles and non-manifold edges. ShellOverlap (VoxelSparse.h) marks the closed pieces whose boxes overlap another closed piece's and, for samples whose nearest triangle is on one, casts a ray out along that triangle's normal: a back face of a shell the ray never entered means the sample is inside that shell. Built only when two closed pieces' boxes overlap (a single shell, or separate shells, build and change nothing: 23 ms to check 1.3M triangles). Same code on the dense grid and the bricks.
Tests: tests/test_voxel_overlap.cpp (synthetic spheres, box, plate; nudged duplicate fails on main at Resolution 96 dense and 96/160 bricks).
