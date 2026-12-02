---
whats_new: **Quad Remesh with symmetry no longer tears**: when a symmetric remesh comes out with quads stretched across the mirror seam, Quad Remesh now falls back to its other method instead of keeping the bad result.
fixed: **Quad Remesh with X symmetry on a quad sphere** (#212, reported on 0.15.1): a result with quads about 35 times the usual edge across the mirror seam (Target 5000 on the 82-cell quad sphere) is now detected in symmetric runs (quads over 30 times the usual edge) and the piece is remeshed with the legacy method instead. Runs without symmetry, and the starter heads, are untouched.
testers:
  - Any OS: Parts > Append > Quad Sphere, X symmetry on, Quad Remesh at Target 5000: an even all-quad ball, no slit along the middle.
  - Any OS: File > New from Starter Mesh > Human Head, X symmetry on, Quad Remesh at Target 5000: the same layout as before (eyes, nostrils and lips clean).
---
Tests: start_sphere_invariant_x_symmetry_quad_remesh_does_not_tear, start_sphere_invariant_plain_quad_remesh_keeps_quad_remesh_2, start_sphere_invariant_starter_heads_keep_quad_remesh_2_with_x_symmetry.
