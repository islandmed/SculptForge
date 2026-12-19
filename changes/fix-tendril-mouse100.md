---
whats_new: none (finishes the Tendril fold fix of the last release)
tour: none (a brush fix, no slide)
fixed: **Tendril** with Dynamic off: a pull that stopped abruptly on a dense Part (mostly with a mouse) could leave a few tiny
  triangles folded over each other at its tip (#204). The pull now steps along the path in even steps whatever the pointer
  sends, finishes with one last tidy where it stopped, and that tidy turns folded triangles back instead of only avoiding new
  ones. A fast pen pull with few samples no longer stalls a frame: the pull's steps are spread over the next frames (the result is
  the same on any computer). A second pull across a long first one also folds far less than before (still some at large brush
  sizes; being worked on).
testers:
  - Any OS, MOUSE and pen: a dense sphere (Subdivide until it is very dense), Symmetry X, Tendril at Size 100, then 190: pull
    about three brush widths and stop dead (keep the button down a moment, then let go). Shaded and wireframe, zoomed in on the
    tip: no dark specks or crumpled triangles where it stopped. Then a second pull across the first.
  - Pen, Size 190, Dynamic off and on: a very fast pull, then stop: the view keeps moving smoothly, no hitch while pulling.
  - A short Tendril tug (less than a brush width) still changes nothing but the shape; Ctrl+Z once takes a whole pull back.
---
Folds (artist-qa's app replays, p1 pull / p2 cross): mouse100 2 -> 0, pen100 0, mouse190 0, pen190 0; stroke-synth 8-seed sweep
(mouse abrupt / smooth, pen): 0 except one seed 1/1 (was up to 5 per seed). Cost per refine pass on a 1.3M sphere (laptop):
Size 190 14.7 ms, Size 100 7.5 ms (11.8 / 7.0 without the new unfold): base-remesh speed is its own follow-up.
Harsh stop on the floor tier (artist-qa's scripts, folded pairs after the pull, 0.16.17 -> this): mouse100 173 -> 4, pen100 116 -> 1,
mouse190 628 -> 16, pen190 1126 -> 88 (thin slivers under the surface); Dynamic on 0. Fast sparse pen at 190, Dynamic off: worst
frame during the pull 129 ms -> 15 ms (0.16.17 53); Dynamic on 279 -> 61 ms.
