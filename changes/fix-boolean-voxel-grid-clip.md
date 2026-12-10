---
changed: **Boolean** on Parts the exact method can't run on (the voxel fallback): a Part that is damaged (a point at infinity or not a number) or far too big or too far away for a voxel grid now stops with "the voxel grid would be too big" instead of working with wrong cell counts.
tour: none (an error case, no new control)
testers:
  - Hard to reach by hand; nothing to check beyond a normal Subtract still working with a base the exact method refuses (two overlapping cubes merged into one mesh) and a cube cutter half out of its side: a solid pocket, as in the previous release.
---
Follow-up of fix-boolean-voxel-grid (cto review point 1): MeshBoolean.cpp widenedGrid counts the grown grid's cells in double before any int cast. Point 2 (cut an oversized cutter to the grid and cap it) was tried and dropped: the surface of a big cutter inside the grid box can be one face, and the box faces inside the cutter have no surface to cap, so the clipped Part loses its inside; it stays the clear "too big" error as before. Test boolean_voxel_invariant_damaged_or_huge_cutter.
