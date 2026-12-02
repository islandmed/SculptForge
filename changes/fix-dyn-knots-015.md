---
fixed: **Dynamic topology** takes a knot of small triangles apart a little more readily: two neighbouring vertices that already have 11 or 12 triangles each may be merged (up to 32 at the merged vertex, was 16), so a brush stroke clears more of such a cluster than 0.15.1 did, with no hub that slows the stroke (part of #244)
---
Scenes in tests/test_dyn_knots.cpp (v0.15.0 vs 0.15.1: the cap leaves 0.7% more triangles in a knot after fine strokes, 5% after coarse ones; with this change 0.7% and 2.7%).
