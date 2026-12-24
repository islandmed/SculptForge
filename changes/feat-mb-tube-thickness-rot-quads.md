---
whats_new: **Tube**: **Set radius** gives selected points one exact thickness; **Repeat along curve** can rotate copies on X, Y and Z (also ramping along the curve); **Bake low-poly quads** makes a coarse all-quad mesh with a Face group per band.
highlight: Tube: exact thickness, XYZ rotation of repeated copies, low-poly quad bake
tour: none (extra controls in Tool > Tube)
added: **Tube thickness, copy rotation and low-poly bake** (Tool > Tube): **Set radius** gives the selected points (or all of them) one exact radius
  beside the Thickness factor (`tube_set_point indices= radius=`); **Repeat along curve** has **Rotate X / Y / Z** for every copy and
  **Vary along curve** to ramp them from the start to the end of the curve (`rot_x`, `rot_y`, `rot_z`, `vary`, `rot_end_*`);
  **Bake low-poly quads** bakes the tube as Rings x Segments pure quads with one Face group per band (`tube_bake low_poly=true rings= segments=`).
  Thanks _wacom on Discord for all three.
member_request: true
testers:
  - Draw a tube, shift+click two points, Tool > Tube > Set radius: type 0.05; both points have exactly that radius, the others stay; undo restores.
  - Repeat a flat Part along a curve, set Rotate Z to 90: the copies lie across the curve; tick Vary along curve and set the end values: they fan out.
  - Bake low-poly quads with Rings 6, Segments 8: 48 quads, six Face groups, move one band with the gizmo, undo brings the tube back.
---
Core: Tube.cpp (tubeBakeQuads, Builder::lowPoly, tube_set_point radius with indices, layCopies rotation), RepeatLink.h (rot, rotEnd, vary).
UI: PanelTube.cpp. Tests: tests/test_tube.cpp (three new). Not translated yet (English fallback).
