---
fixed: **Brushes across two overlapping shells** (thanks to wacom on Discord): a Clay Slab (Alt, subtract) stroke, and Clay,
  Flatten and the other plane brushes, that crossed from one shell of a merged Part into another one overlapping it pinched and
  left wavy ridges at the seam, and the building ones pulled the hidden inside of the other shell up through the skin. The
  brush now works on the surface it can see: what lies inside the other shell, facing you but covered, no longer tilts the
  brush's plane, sets its cut depth, or moves.
testers:
  - Add two Sphere Parts that overlap (or Merge two overlapping spheres into one Part), pick Clay Slab and hold Alt: drag a stroke across where they meet. The cut stays one even depth and the seam shows no pinch or ridge. Try Clay and Flatten the same way.
  - Part with an eye inside its socket or a horn through a head: a stroke over the lid or the skin no longer moves the covered shell behind it.
---
Cause: the dab's plane (area normal and centre) averaged every vertex inside the brush sphere, including the covered
inside of the other shell; at the seam the share of it changed dab by dab. Sculpt.cpp dropCoveredFront drops covered,
front-facing vertices from the dab (a sample of 96 rays first: one-shell meshes pay a few rays a dab, no change in result).
Test: tests/test_multipart_stroke.cpp compares each stroke with the same stroke on the two shells with the hidden halves cut away.
