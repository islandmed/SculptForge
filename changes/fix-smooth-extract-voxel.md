---
whats_new: **Smooth** works on a Part made with Extract and Voxel Remesh.
fixed: **Smooth** did little, or left a rough, knotted patch, on a thin dense mesh such as an Extract shell after Voxel Remesh (Resolution about 200) with Dynamic topology off. It now smooths these.
tour: none (a fix, no slide changes)
testers:
  - Any OS: mask a cap on a sphere, set Thickness 0.008, Extract, Voxel Remesh at Resolution 200, add a few small bumps, then Smooth over them with Dynamic topology off; the surface ends up smooth, with no rough or knotted patch.
  - Any OS: Smooth a dense scan or a dense finished sculpt with Dynamic topology off; it should feel and look as it did before.
---
Cause in core/Sculpt.cpp smoothWorld (the grid step for dense meshes). Extract and Voxel Remesh output, adjacency and vertex flags were checked and are clean. The mesh's own step is added only where the grid has too few points or, on a thin Part, cancelled normals; very dense meshes are unchanged.
