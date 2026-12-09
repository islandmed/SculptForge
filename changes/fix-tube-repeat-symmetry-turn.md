---
whats_new: Repeat along curve now follows Symmetry X: the mirror curve gets the same copies, mirrored. Turn and Twist along say exactly which way they turn and what they count.
fixed: **Repeat along curve with Symmetry X**: the copies were laid on one curve only and the mirror curve kept the bare tube; now both sides carry the copies (the mirror side is the exact mirror image), live while you edit the curve, on undo and when you switch Symmetry X off, and a curve on the plane still gets one row.
fixed: **Turn / Twist along** tooltips and guide: Turn is per copy and Twist along is the total over the curve; a positive number turns clockwise looking along the curve, a negative one the other way (the turning itself was right; it is now covered by a test).
tour: none (Tube repeat and Symmetry are not tour stops)
testers:
  - Draw a Tube or Curve with Symmetry X, add a Cube Part, pick it in Tool > Tube and press Repeat along curve: both curves carry cubes, mirrored; drag a point and both follow; undo removes them.
  - Use a flat Part with Turn 30 and then Twist along 120: with Turn 30 each copy turns 30 more than the last; with Twist along 120 the whole row has turned 120 degrees at its end. Positive is clockwise looking along the curve, negative the other way.
---
Reported by a member in #bug-reports. Reviewers: core/Tube.cpp (curveMirror, layCopies' reflect pass, repeatInputs now hashes mirrorX), tests/test_tube.cpp (symmetric repeat, Turn vs Twist numbers and signs), docs/guide/tube.md, PanelTube.cpp tooltips.
