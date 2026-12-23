---
fixed: **Fast Big Brushes** (Preferences > Performance, off by default): on a rough or thin model, a stroke whose dabs get
  smaller (a lighter pen, the model's edge) could leave the surface a little off from the same stroke placed dab by dab,
  its dabs tilted. Each group of dabs now measures the surface as finely as its smallest dab needs.
changed: The performance check no longer suggests **Fast Big Brushes** for models above 5 million triangles. It stays a
  setting to turn on by hand; **Background Preview** is still suggested.
testers:
  - A scan or other rough model of 10 million triangles or more, Preferences > Performance > Fast Big Brushes on, Standard
    or Clay at a large size with a pen: press hard, then lighter along the stroke, and run off the model's edge. The
    stroke looks the same as with the setting off: no tilted steps, no dents near the edge.
---
Cause: a fused group's sample of the surface took its density from the stroke's FIRST dab (and doubled it with symmetry).
Smaller dabs of the group then had a fraction of the sample in their sphere; where the brush reaches the front and the
back of a model, whose normals nearly cancel, their area normals turned by 20 degrees and more.
Fix (src/core/SculptBatch.cpp): the density comes from the dab of the group that reaches the fewest vertices (counted on a
thin scatter, a dab that scatter misses is counted in full), the sample is chosen by vertex number (the same on any
number of threads), at most 2M points a group.
Tests (tests/test_beta_boost.cpp): groups of 8 and 16 (nightly: 32 and 64) on a rough model with the pen's pressure on the
size, and a group with a tiny dab at the outline (it breaks nothing in the group). Measured numbers (before / after, ms a group) are in REPORT.md.
