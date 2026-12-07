---
whats_new: **Surface distance** (Sculpt > Brush) keeps to the lip you grab: the wall behind a lip, the inside of a fold and
  the other lip where two touch stay put with Move and Elastic Grab, and Move's grabbed point follows the pen in full.
member_request: true
member_credit: _wacom
fixed: **Surface distance** (Move, Elastic Grab): a grab on the outer lip no longer pulls the recessed wall behind it. The
  surface's turn away from the grabbed point now counts as distance, so the falloff stops at a lip's rim or a tight fold
  (spheres and curves no tighter than the brush measure as before). The press starts from the triangle under the cursor,
  not the nearest point, so where two lips touch the grab takes the lip you pressed on from any angle. Move's grabbed
  point follows the drag in full with a big brush near the silhouette (Front faces only) and with X symmetry (the mirror's
  brush reaching over the point no longer adds its mirrored move). Elastic Grab's Front faces only is taken once at the
  press. Nothing changes with Surface distance off. Requested by _wacom.
testers:
  - Any OS, a sphere with a narrow slit (or a mouth): Sculpt > Brush > Surface distance and Connected only on, Move with a
    brush wider than the lip; pull the outer lip up: the lip comes, the wall inside the slit and the other lip stay.
  - Same with Elastic Grab, and from a side view at the mouth's corner: the lip you press on moves, the same way each time.
  - X symmetry on, a brush as wide as the head, press beside the middle and drag: the point under the cursor stays under it.
---
Tests: tests/test_move_flatten_radius.cpp (lip wall, touching lips, grabbed point, spheres and planes unchanged), tests/test_move_front_faces.cpp (ears with Surface distance).
