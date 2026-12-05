---
whats_new: **Brush along curve** follows the curve as you edit it: drag a dot of the curve and let go, and its stroke is made again along the new line (one undo step with the move). **Hide curve after apply** keeps the curve from covering its stroke up close.
added: **Stroke follows curve** (Tool > Tube > Brush along curve, on to begin with): letting go of a dragged dot of a curve (or of the Transform gizmo on its points) makes the last stroke from that curve again along the new line a moment later, with the same brush and settings, on the Part it was made on; the move and the new stroke are one undo step, and it keeps following after an undo. `curve_reapply` does the same from scripts and AI assistants.
added: **Hide curve after apply** (Tool > Tube > Brush along curve, on to begin with): a curve whose stroke is still on the surface isn't drawn up close, where it would cover the stroke; zoomed far out it shows where the stroke runs, and selected its dots and line still show.
testers:
  - Any OS: Tool > Tube, Result > Curve, draw a curve across a sphere; select the sphere, Crease, Apply Crease along curve: up close the curve disappears and the crease shows; zoom far out and the curve shows again.
  - Any OS: select the curve, drag one of its dots and let go: a moment later the crease follows the new line; one Ctrl+Z brings back both the dot and the old crease.
  - Windows: the same on a 1M-triangle model; dragging the dot stays smooth, and the crease follows within about a second of letting go.
---
Tests: tests/test_curve_brush.cpp (curve_reapply with the curve active == a fresh stroke of the moved curve on the 1.3M sphere, one undo step with the move, undo/redo both, still follows after an undo; refusals: none, sculpted since, Part gone), tests/ui/curve_follow.sfui (hidden up close / shown far out / toggle, dot drag + release follows, one Ctrl+Z, slowest frames printed).
