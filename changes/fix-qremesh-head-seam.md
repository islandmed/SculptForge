---
fixed: **Quad Remesh with X symmetry on an open model** (the starter head, a bust): the outline of the cut half was traced in pieces and the leftover piece was closed with a made-up triangle 20 times the usual edge, which tore the layout along the mirror seam. The model now stays on Quad Remesh 2 with about as many poles as without symmetry (50 against 53 on the head at Target 5000, it was 408 after the fallback) and no stretched quads.
testers:
  - Any OS: File > New from starter mesh > Human Head, X symmetry on, Quad Remesh at Target 5000 and 10000: an even all-quad head, no stretched quads under the chin or at the back of the neck, about as many poles as with symmetry off.
---
Tests: start_sphere_invariant_x_symmetry_quad_remesh_keeps_the_head_on_quad_remesh_2.
