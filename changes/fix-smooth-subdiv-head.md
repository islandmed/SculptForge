---
whats_new: **Smooth on open edges**: Smooth now straightens a jagged open edge (the eye and mouth openings of the starting Human Head, a cut border) on dense meshes too; before, it barely moved it.
fixed: **Smooth on a jagged open edge of a dense mesh**: on the starting Human Head (135k triangles and up) Smooth at Intensity 100 left a jagged rim almost as it was (one dab took off about 10% of the zigzag; the level below took 60%). Dense meshes smooth by moving points along their normal, which cannot straighten a zigzag that runs along the edge; an open edge now relaxes along itself, so one dab takes off about the same share at every subdivision level.
tour: none (a fix, no slide changes)
testers:
  - Human Head from the starter meshes, X symmetry off: Smooth (Intensity 100) over the edge of an eye or mouth opening, after roughening it with Move or Clay. The edge straightens within a few dabs, and at the head's level 1, 2 and 3 alike.
  - A clean opening: Smooth along it a few times; it keeps its shape and size.
---
Test: tests/test_smooth_subdiv_head.cpp (rim jaggedness after one and three dabs at head levels 1-3; a clean rim stays).
