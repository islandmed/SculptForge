---
whats_new: **A rigged Part keeps its skeleton through Subdivide and the subdivision levels**: Subdivide, Add Level, Lower Level and Higher Level carry the skin weights to the new points, so you can pose at any level.
fixed: A Part with a skeleton lost it on **Subdivide** and could not be posed at another subdivision level (the skeleton waited until you were back on the original mesh). The skin weights now follow Subdivide, Add Level, Lower Level and Higher Level (each new point blends the weights of the points it comes from), and Undo and Redo bring back the skin that fits.
testers:
  - Any OS: open a rigged `.usda`, pose a joint, Mesh > Subdivide: the Skeleton section stays, Pose joints still turns the joint and the posed shape follows.
  - Add Level twice, Lower Level and Higher Level: the skeleton works at every level; Ctrl+Z through the steps keeps it.
---
Skin carried through Loop Subdivide (core/Primitives.cpp) and the levels' topology (core/Multires.cpp subdivFitSkin, the undo record
swaps the skin). Regression tests: skeleton_follows_the_subdivision_levels, skeleton_open_rig_follows_the_levels.
