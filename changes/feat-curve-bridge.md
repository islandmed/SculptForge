---
whats_new: **Bridge curves**: join two curves with a strip of quads (**Tool > Tube > Bridge to another curve**), as an open sheet or a closed solid with a thickness. The strip is a new Part that follows both curves while you move, add or resize their points; **Follow surface** lays it over a model for curves drawn on it.
highlight: Bridge two curves into a live strip
added: **Bridge curves** (Tool > Tube): a strip of quads between two Curve or Tube Parts, with Rows across, an optional Thickness (a closed, watertight solid) and Follow surface for curves on a model. It rebuilds while either curve is edited (dragging a point, the Gizmo, undo, redo) until it is sculpted or baked (Bake strip); Flip strip turns the front over. Saved in projects. AI tools and scripts get `curve_bridge`, `curve_bridge_set` and `curve_bridge_bake`.
testers:
  - Any OS: Tool > Tube, Result > Curve, draw two curves a hand apart (or Curve from edges on two loops); select one, pick the other under Bridge to another curve, Bridge curves. Drag a point of either curve: the strip follows live.
  - Any OS: raise Thickness to 0.2 on the strip's own sliders: it closes into a solid (Mesh Check finds no holes); Flip strip turns the front over; Bake strip, then drag a curve point: the strip stays.
  - Any OS: draw two curves on a sphere with Snap to surfaces, tick Follow surface and bridge them: the rows lie on the sphere. Save, reopen the project and drag a curve point: it still follows.
---
Bench: rebuild per change, 6 rows (about 100 segments) 0.2 ms, 32 rows x 400 segments (25,600 triangles) 1.7 ms (tests/test_curve_bridge.cpp, bridge_rebuild_speed; floor-tier number to come from bench.sh).
