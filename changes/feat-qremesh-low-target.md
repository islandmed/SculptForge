---
whats_new: **Quad Remesh**: **Target Quads** now goes down to 16 (it stopped at 100), for very simple blockout meshes. A box takes 16 quads, a ball about 18; a head or creature blockout needs 60 to 130 for a clean layout, so a lower number is raised until it holds and the status line says so. The **50%** button and scripts (`qremesh`) take the same floor.
tour: none (a lower limit on one slider)
testers:
  - Tool > Remesh: drag Target Quads to the far left (16, finer steps than before) on a sphere, a box and a head blockout; click Quad Remesh. Sphere and box: about 16-60 quads, closed, no holes or pinched faces. Head: the status line says "Target Quads 40 raised to ..." and the result is closed with clean quads.
  - Click 50% a few times from 400: 200, 100, 50, 25, 16, then "Target Quads is at its lowest, 16".
  - With Symmetry on, the low-count result is mirrored exactly (X).
---
Requested by _wacom on Discord. The solver itself is unchanged; a low target is checked (closed, manifold, no zero-area faces, the source's
surface area, within 9% of the sculpt, at most three times the quads asked for) and raised in small steps (up to 140) until it passes.
Targets of 100 and more are as before. Test: `quad_remesh_invariant_low_target_*`.
