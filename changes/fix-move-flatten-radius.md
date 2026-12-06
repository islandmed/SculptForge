---
whats_new: **Elastic Grab** now ends at the brush circle, and **Surface distance** (Sculpt > Brush) measures Move and Elastic Grab on one mesh along the surface, so the other lip stays when you grab one.
highlight: Grab one lip without the other (Surface distance)
added: **Surface distance** (Sculpt > Brush, off at first): Move and Elastic Grab measure the falloff along the surface from the point you grab instead of through space. A grab on the lower lip no longer carries the upper lip that lies inside the brush circle (or the other side of a fold), on one connected mesh where Connected only cannot tell them apart. The reach is fixed when you press, so a long drag keeps to the patch it took hold of. Saved with the preferences, the project and brush files. Requested by _wacom.
fixed: **Elastic Grab** reached well past the brush circle (a pull still moved the surface 1.5 radii out and left 8% of the drag at the circle's edge): it now ends at the circle, like Move, with the same inner shape and the Squash bulge kept inside it. Reported by _wacom.
testers:
  - Any OS: Elastic Grab on a head, a big brush on the nose with a few quick drags: nothing outside the circle moves, and the cheeks and lips stay where they were.
  - Any OS: Sculpt > Brush > Surface distance on (Classic: Preferences > Interface > Show newer menu rows). Move or Elastic Grab on the lower lip with a circle that also covers the upper lip: only the lower lip follows; with it off both do.
---
Measured on the starter head (one connected mesh), a 0.18-head-height brush on the nose: Move reached 0.92 R, Elastic Grab 1.5-1.6 R (2% of the drag), 8% of the drag at the rim (0.9-1.0 R). Now 0.00 beyond R and 0.8% at the rim for both. Flattening of the grabbed tip was not found by measurement: the tip's relief against its surroundings stays 0.428 R -> 0.428 R (Move) / 0.432 R (Elastic Grab), the patch's total curvature 1.04-1.10 of before; what read as flatness was the neighbouring surface carried along (reach beyond the circle, other lip).
tests/test_move_flatten_radius.cpp (reach on a head, relief + curvature kept, hairpin with Surface distance) and tests/ui/surface_distance.sfui.
