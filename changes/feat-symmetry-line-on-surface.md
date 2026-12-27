---
whats_new: **Show symmetry line** (View menu) now draws the line on the model itself: it follows every form as you sculpt,
  and the model hides the part that is behind it.
tour: none (an existing setting draws better, no slide)
changed: **Show symmetry line** draws where each Symmetry plane cuts the active Part as a line on its surface, in the axis's
  colour, instead of the outline of a square plane around it. The mesh shader draws it, so it follows a running stroke, a
  moved Part and Local symmetry, is hidden behind the model, and shows in both panes of Split view.
testers:
  - View > Show symmetry line with Symmetry X on: a red line runs over the model's middle; orbit, it stays on the surface.
  - Sculpt across it: the line follows the clay during the stroke. Turn on Y and Z: a green and a blue line join it.
---
