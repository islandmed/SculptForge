---
whats_new: **Surface distance** (Sculpt > Brush) no longer pinches the lip you pull: the pull eases down over the wall behind the rim, not within the few edges of the rim itself.
member_request: true
member_credit: _wacom
fixed: **Surface distance** (Move, Elastic Grab): pulling a lip no longer stretches a pinched seam along its rim. The turn onto the wall behind a lip is now charged along the wall, not where the turn rises, so the weights come down over the wall's length instead of in the few edges of the rim; at the worst an edge grows under 5 times at any brush size (6 to 21 times at a half-radius drag before, growing with the brush). The wall below a fifth of the brush radius, the other lip and the grabbed point behave as before; spheres and curves no tighter than the brush measure as before. Requested by _wacom.
tour: none (a fix to a brush option the tour does not mention)
testers:
  - Any OS, a sphere with a groove or a mouth: Sculpt > Brush > Surface distance and Connected only on, Move with a brush as wide as the lip; pull the outer lip up a long way: the rim stays smooth (no sharp seam), the wall deep inside the groove stays, the lip comes along.
  - Same with Elastic Grab, and with a brush as wide as the head: the seam is no tighter than with a small brush.
---
Tests: tests/test_move_flatten_radius.cpp (grab_surface_distance_invariant_spreads_the_lip_step_over_the_wall: edge growth at three radii, Move and Elastic Grab; the wall test now measures below a fifth of the radius).
