---
whats_new: **Remesh keeps what you hid**: a remesh (Voxel, Quad, Remesh after each stroke) no longer shows hidden faces again.
tour: none (a fix, no slide)
fixed: **Remesh unhid the Part**: Remesh after each stroke (and Quick Remesh, the Voxel Remesh button and Quad Remesh) rebuilt the surface with every
  face shown again, so a Hide Outside came undone after the first stroke. Hidden faces now carry across every remesh (each new
  face is hidden when the old surface nearest it was), and Remesh after each stroke keeps face groups too. Voxel Remesh and
  Quad Remesh no longer ask to unhide first (@cheteron, part of #244).
testers:
  - Hide Outside on part of a dense cube, Tool > Remesh > Remesh after each stroke on, one Move stroke on the shown part; the hidden part stays hidden, and Undo restores the old Part.
  - Same with the Voxel Remesh and Quad Remesh buttons on a partly hidden Part: no unhide prompt, the hide stays; mask and face groups stay too.
---
Reproduced headless: voxelRemesh dropped hidden flags by design (core/Voxel.cpp comment); Quad Remesh dropped them as well.
