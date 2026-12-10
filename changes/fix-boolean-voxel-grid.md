---
fixed: **Boolean** Subtract and Intersect on Parts the exact method can't run on (the result is made with the voxel fallback): a Part that sticks out of the other's bounding box, for example cubes cut into the side of a shirt, took away only a thin skin around its edges instead of its whole volume; Subtract now removes what overlaps and Intersect keeps it.
tour: none (a fix, no new control)
testers:
  - Two Parts: a big closed block as the base and a few cubes set to Subtract, each half outside the block's edge, with one of them sharing a mesh with another so the exact method refuses it (or a base that runs through itself where they meet): the cubes cut solid pockets, not shells around their edges. Intersect keeps the overlap, a solid piece.
  - The same with the cubes wholly inside the block: nothing changes from before.
---
Synthetic test boolean_voxel_invariant_operand_outside_the_first_grid (tests/test_mesh_boolean.cpp): a cube with four cubes half out of it, a bar through it, and a sphere with a cube through its side; Subtract and Intersect, volume within a few percent of the true overlap (it fails on the old code: only a skin), nothing growing outside the base; and b inside a. MeshBoolean.cpp booleanVoxel: b's solid and field are made on a grid that holds b (same cells, shifted by whole cells: widenedGrid) and cropped (cropField) to a's grid; unchanged (same grid, same cost) when b fits. UI script boolean_voxel_outside at 1440 and 2880.
