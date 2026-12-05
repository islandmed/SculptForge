---
whats_new: **Brush along curve** (Tool > Tube): sculpt with any brush along a curve drawn on the model, a crease down a seam or an inflate along a vein; move the curve's points and press again, and the stroke follows the new line.
highlight: Any brush along an editable curve
added: **Brush along curve** (Tool > Tube, with the model selected and a Curve or Tube Part in the scene): the current brush is applied along the curve onto the surface under it, as wide as the curve is thick there times **Width** (Ctrl+drag a dot to widen or narrow the stroke there); **Follow thickness** lets a tapered curve fade the stroke. Moving the curve's points and pressing **Apply again** puts back the last stroke from that curve and strokes the new line, as one undo step, while the surface is still as that stroke left it. `curve_stroke` does the same from scripts and AI assistants.
testers:
  - Any OS: Tool > Tube, Result > Curve, draw a curve across a sphere; select the sphere, pick Crease, Apply Crease along curve: a crease follows the line, seen from any side.
  - Any OS: Shift+drag a dot of the curve, select the sphere again, Apply Crease again: the old crease is gone and the new one follows the moved line; one Ctrl+Z brings the old one back.
  - Any OS: Ctrl+drag a dot to make the curve thicker there, apply Inflate: the stroke is wider there.
  - Windows: the same on a 1M-triangle model; Apply again stays under a second.
---
Tests: tests/test_curve_brush.cpp (carve-only + clean edge on the 1.3M sphere, mirror copy symmetric, re-apply == fresh stroke for Inflate/Smooth/Crease with undo, link dropped after a stroke over it, refusals + dab cap).
