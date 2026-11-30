---
whats_new: **Curves, part 3**: **Tool > Geometry > Edges > Curve from Edges** makes a curve along the selected edges of the model (an edge loop stays a closed loop, smooth where it meets itself), ready for Resample and Tube from curve; **Tool > Tube > Fit Smooth** turns a polyline of many points into a smooth curve with as few points as it needs.
highlight: Curves from edge loops, and Fit Smooth
added: **Standalone curves, part 3**: **Curve from Edges** (Tool > Geometry > Edges, `curve_from_edges`) makes a Curve Part along the selected edges of the active Part's base level, one point on each vertex; a closed edge loop stays a closed loop, and a curve whose last point is its first is now smooth through that join. Separate or branching lines of edges make one Curve Part each, all one undo step; a single curve is made active. **Fit Smooth** (Tool > Tube > Edit, `tube_fit tolerance=`) keeps the fewest points whose smooth curve stays within half a radius of the line now and makes the line Smooth. Requested by Hameron and GABO.
member_request: true
testers:
  - Any OS: New Sphere, Tool > Geometry > Edges > Edges mode, double-click an edge round the middle (a loop turns orange), press Curve from Edges. Good = a thin curve round the sphere, smooth all round with no corner where it closes; it is the active Part and Tool > Tube shows its points.
  - Any OS: on that curve press Tube from curve (Circle): a ring round the sphere; Ctrl+Z twice brings back the sphere alone.
  - Any OS: on a curve from edges press Fit Smooth: far fewer dots, the line still follows the loop; Ctrl+Z brings the points back.
---
Part 3 of the curves ask (part 1 0.12.3, part 2 0.14.x). "Bezier fit" is Fit Smooth: our curve is a centripetal
Catmull-Rom spline through its points (cubic spans, the same family), so a fit = choosing the fewest points; no
per-point handles. Closed loops: no `closed` flag; a curve whose last point equals its first wraps its phantom
neighbours, so the spline is smooth there (the tube's two round caps meet inside each other at the join).
