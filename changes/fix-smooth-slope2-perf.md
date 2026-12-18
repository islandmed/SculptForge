---
fixed: **Smooth** on a very dense model, Dynamic topology off, no longer leaves a knot or a zigzag in a shallow groove either: the earlier fix held for a deep Crease groove, and a Crease at 70 to 90 percent Intensity could still fold the groove's walls over each other (reported by cheteron on GitHub).
tour: none (a fix, no slide changes)
testers:
  - Any OS: a dense cube (Voxel Remesh at 300 or more), Dynamic off. Crease a slot at Intensity 70, 80, 90 and 100, then Smooth at Intensity 100 with a big brush, several strokes: no jagged knot or zigzag along any of them; Symmetry on and off.
  - Any OS: Smooth strokes over a rough, scanned-looking dense surface feel as fast as before.
---
This brings fix/smooth-dense-cube-slope2 back (it was taken out of 0.16.16 because the macOS nightly fold-speed test, rough case, read +15.4% against a +10% limit) with the cost cut: smoothWorld looks at a vertex's edges with squared lengths and stops at the first short one, the dab's typical point count is one plain pass over the runs (no pool round trip), and the mean normal's length is worked out once per vertex. Same results as before; no threshold changed.
