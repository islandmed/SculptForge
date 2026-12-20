---
whats_new: **Smooth on open edges**: a jagged open edge (such as the neck edge of the starting Human Head, or a cut border) now straightens with Smooth on dense meshes too; before, it barely moved.
fixed: **Smooth on a jagged open edge of a dense mesh**: on the starting Human Head, Smooth at Intensity 100 left a jagged open edge almost as it was. Dense meshes smooth by moving points along their normal, which cannot straighten a zigzag that runs along the edge; an open edge now also relaxes along itself, so a jagged edge straightens on the dense head too.
tour: none (a fix, no slide changes)
testers:
  - Human Head from the starter meshes, X symmetry off: roughen the neck edge with Move or Clay, then Smooth (Intensity 100) along it, a few strokes. The jagged edge straightens.
  - A clean neck edge: Smooth along it a few times; it keeps its shape.
---
Test: tests/test_smooth_subdiv_head.cpp (rim jaggedness after one and three dabs at head levels 1-3; a clean rim stays).
