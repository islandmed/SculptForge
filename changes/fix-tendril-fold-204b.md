---
whats_new: **Tendril** no longer folds a long pull into itself: with Dynamic off, a pull that stretches the surface now evens out the triangles along its trail as you drag, so the pull stays smooth and a second pull across it doesn't crease.
tour: none (a brush fix, no slide)
fixed: **Tendril** with Dynamic off: a long pull (a few brush widths on a dense Part) folded thousands of triangles over their
  neighbours where it pinched, and a pull across an earlier one folded more (#204). The pull now refines the stretched trail as it
  goes, only where it stretched past the Part's own detail; a short pull changes no triangles, and the whole pull is one undo step.
  Not done yet: a pull that stops abruptly on a dense Part can still leave a handful of tiny folded triangles at its tip; the
  per-step cost of the refinement is also still being brought down.
changed: Dynamic topology and the topology refresh (<kbd>N</kbd>) spend less time per step on symmetric Parts (the same result).
testers:
  - Any OS, mouse and pen: a dense sphere (Subdivide to about 1.3M triangles), Symmetry X, Tendril at Size 100, then 190: pull about three brush widths, then a second pull across the first. Wireframe on: the trail is evenly meshed, no dark crumpled band; shaded, no creases or dark specks where the pull pinches or stops.
  - A short Tendril tug (less than a brush width): the triangle count in the status bar does not change.
  - Ctrl+Z once after a pull takes the whole pull back.
---
Speed-ups are in their own commit (identical meshes, checked by hash); the fix rides on them.
