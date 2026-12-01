---
whats_new: **Voxel Remesh repeated keeps its detail**: remeshing again on a surface you haven't changed gives the same wireframe and the same creases, instead of smoothing them a little each time; after a stroke only the area it touched is rebuilt.
fixed: Repeating Voxel Remesh on an unchanged Part (10 to 20 times) slowly smoothed away sharp creases and changed the whole wireframe each time, because the voxel grid was laid out from the Part's own bounds, which differ a little after every remesh. The grid is now fixed in space (the voxel size on a fixed step (within 1% of what you asked), its corner a whole number of voxels), and a new point that lands within a quarter voxel of a point of a surface that is itself a remesh result keeps that point, so the surface settles instead of drifting (after 20 passes on a deeply creased test sphere: mean drift from the first remesh 0.068 to 0.005 voxel, crease depth lost 0.64 to 0.23 voxel, every point kept by the last pass) (#240). Reported by @nino3thd.
testers:
  - Sculpt a deep crease with repeated Crease strokes on a subdivided sphere, Voxel Remesh once, turn on the wireframe and zoom in; remesh 10 more times without touching it: the wireframe and the crease look the same each time.
  - After the 10 remeshes, sculpt one bump elsewhere and remesh: the bump comes through and the wireframe far from it is unchanged.
---
Core: src/core/Voxel.cpp (voxelLattice, keepLatticeVertices), VoxelSparse.cpp; test tests/test_voxel_stable_grid.cpp. Mesh area: reviewer-be + cto.
