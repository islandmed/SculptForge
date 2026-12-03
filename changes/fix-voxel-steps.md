---
fixed: **Voxel Remesh of a scan with flipped faces**: where a scanned or generated model has patches of faces turned inside out
  (common on torn scans), the remesh came out in square stair steps over those patches instead of following the surface, worse at
  higher Resolutions. The remesh now reads those faces the right way round, so the whole surface comes out smooth. Reported by Fenix.
testers:
  - Any OS: import a scanned or generated model with flipped faces (Tool > Geometry > Find Problems lists them), Voxel Remesh at 200,
    467 and 700: smooth surfaces everywhere, no stair steps.
  - Any OS: Voxel Remesh a clean sculpt: the same result as before.
---
Voxel.cpp orientBySolid (dense path and VoxelSparse.cpp brick grid): a triangle with the solid two samples in front of it and the
outside two samples behind is flipped (unless the source lies behind it within 3 samples: a thin hollow's cavity wall), and the
sign test reads it turned around. Before, such a triangle on the outer wall counted
as a surface buried in the solid, so every sample next to it was inside and the surface fell onto the voxels' edge. Torn scans
showed it after 0.15.4, which remeshes them whole (they were refused before); a closed Part with flipped patches had the same steps.
