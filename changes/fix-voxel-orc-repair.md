---
fixed: **Voxel Remesh of a torn or scanned model**: a Part with many cracks and loose flaps that
  Fill Holes can't close (an imported scan, a generated model) came out as a lumpy core of itself (only the middle repaired)
  or was refused at the default Resolution. The remesh now widens the closing of the gaps until the cracks are sealed, on
  every Resolution, so one Voxel Remesh gives the whole surface. A closed Part is remeshed as before. Reported by Fenix.
testers:
  - Any OS: import a scanned or generated model that Tool > Geometry > Find Problems shows hundreds of holes and non-manifold
    edges on (ragged beard or hair, torn flaps), Voxel Remesh at 128, 200 and 400: the whole model comes out, not only the middle.
  - Any OS: Voxel Remesh a clean closed sculpt: the same result as before.
---
Dense path (Voxel.cpp) and brick grid (VoxelSparse.cpp): for an open source Part the closing radius goes 1..6 cells until the
solid grows less than 4% per step (a closed leak gives x9 then +1%). Non-manifold edges the surface nets leave on very ragged
input stay (Fix all removes them).
