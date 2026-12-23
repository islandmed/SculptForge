---
whats_new: **Keep Thin Parts** (Tool > Remesh): tick it and Voxel Remesh no longer loses needles, horn and finger tips or blade edges thinner than a voxel; they come out about a voxel across and in one piece.
tour: none (one new checkbox under Voxel Remesh; no slide is about it)
added: **Keep Thin Parts** (Tool > Remesh, under Voxel Remesh; off by default; command `remesh keep_thin=true`). A part
  thinner than about a voxel (a needle, a horn or finger tip, a blade edge) used to break into specks that the clean-up
  dropped, or end short of its tip. The remesh now turns the samples beside such a part inside, so it comes out about
  a voxel across in one piece, up to half a voxel fatter than the original. Remeshing a remesh result again leaves its
  thin parts as they are (they are already a voxel across), so repeated remeshes do not thicken them; a part pulled out
  since that remesh, which stretched the mesh, is kept like any other. (A spike smoothed thinner, or grown with Dynamic on, is not.) Thicker parts and smooth surfaces come
  out exactly as before. On a sphere with a tapering needle and a thin rod, at Resolutions where both are under two
  voxels across, the result is one piece and both reach to within a voxel and a half of where they end.
testers:
  - Any OS: Tool > Remesh. Pull a long thin spike out of a sphere (Move, small radius), Voxel Remesh at Resolution 64-128 with Keep Thin Parts off, undo, then tick it. On, the spike stays one piece to its tip.
  - Any OS: remesh a smooth sphere with it on and off; the two surfaces look the same.
---
Dense and brick (above 512) grids share the rule; tests/test_voxel_thin.cpp.
