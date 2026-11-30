---
fixed: Voxel Remesh of a very narrow crease (a groove one to three voxels wide) could leave a pinched edge shared by four faces, or a thin loose sheet along the groove's mouth, depending on where the groove happened to fall against the voxel grid. A groove at some positions now remeshes as cleanly as at any other: one closed surface, no pinched edge, no loose sheet (#240).
testers:
  - Sculpt a very narrow, deep crease (Crease brush, small radius, several strokes), Voxel Remesh at a Resolution where the crease is 1 to 3 voxels wide, then nudge the Part a little along the crease and remesh again; the result is one closed surface each time (no loose sheet along the crease, no black edge in Wireframe).
---
Core: src/core/SurfaceNetsCell.h (badCorners, repairBadCells), Voxel.cpp, VoxelSparse.cpp (the sign pass's despeckle keeps only samples ON the source); tests in tests/test_voxel_remesh_sign.cpp. Mesh area: reviewer-be + cto.
