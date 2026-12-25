---
changed: **Big brushes on dense meshes are faster still**: after each dab, the search tree under the brush is brought up to date from each
  corner once instead of three times a triangle. The list the brush search prepares while the app is idle holds what this needs; the two
  together take about 175 MB at 28 million triangles (not 100), and where memory is short the app does without. The result of a stroke is
  the same to the last bit.
---
For reviewers (not copied anywhere). Stacked on perf/owner-list-lone: that one lands first. core/BVH.h: each leaf's distinct corners (owned ones in the
owner list, borrowed ones beside it), read by refitLeaves. Dropped with the owner list; more borrowed corners than the room set aside: the boxes read the
triangles as before. tests/test_leaf_corners.cpp. Both together against today, whole stroke with lift, Standard / Clay, same bytes in every row:
  28M ball: 10 threads -30 / -30 %, 4 threads -19 / -19 %, a PC's 12 threads -20 / -20 %. 28M scan: 10 threads -29 / -28 %, 4 threads -19 / -17 %.
  5M ball: 10 threads -18 / -19 %, 4 threads -20 / -19 %, a PC's 12 threads -11 / -11 %. 60 px: not slower. Memory in use +174 to 177 MB at 28M, +37 at 5M.
Not measured: Windows' own build, macOS. No public number.
