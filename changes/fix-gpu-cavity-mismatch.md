---
fixed: A faint cavity-shading seam along cluster borders after a stroke: a vertex that sits in two clusters now carries the same cavity shading in both (the stroke's upload re-sent neighbours of the touched vertices with a stale value).
testers:
  - Any OS: sculpt a few strokes on a dense sphere (Subdivide to level 6); look along the stroke edge with a close view: no thin lines of lighter or darker shading where the mesh splits into clusters.
---
Test: tests/ui/cavity_copies.sfui (counter gpu_cavity_copy_mismatches, 286 before, 0 after).
