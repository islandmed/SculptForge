---
whats_new: **Quad Remesh with symmetry no longer tears**: when a symmetric remesh comes out torn (stretched quads across the mirror seam, vertices pulled off the surface), Quad Remesh now falls back to its other method instead of keeping the bad result.
fixed: **Quad Remesh with X symmetry on the quad sphere** (#212, reported on 0.15.1): a result with quads 30 times the usual edge across the mirror seam and seam vertices up to 21% off the sculpt is now detected in symmetric runs (quads over 20 times the usual edge, or vertices more than 1% of the model's size off the sculpt), and the piece is remeshed with the legacy method instead. Runs without symmetry are untouched.
testers:
  - Any OS: Parts > Append > Quad Sphere (or a quad-meshed ball), X symmetry on, Quad Remesh at Target 5000 and 10000: an even all-quad ball, no slit along the middle.
---
Tests: start_sphere_invariant_x_symmetry_quad_remesh_does_not_tear, start_sphere_invariant_plain_quad_remesh_keeps_quad_remesh_2.
