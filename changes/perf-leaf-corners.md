---
changed: **Big brushes on dense meshes are faster still**: after each dab, the search tree under the brush is brought up to date from each
  corner once instead of three times a triangle. It uses the same list the brush search prepares while the app is idle, from about
  1 million triangles up; where memory is short it does without. The result of a stroke is the same to the last bit.
---
For reviewers (not copied anywhere). core/BVH.h: each leaf's distinct corners (owned ones in the owner list, borrowed ones beside it), read by refitLeaves.
Dropped with the owner list; more borrowed corners than the room set aside: the boxes read the triangles as before. tests/test_leaf_corners.cpp.
