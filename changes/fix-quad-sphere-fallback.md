---
whats_new: **New Sphere is the triangle sphere again**: 0.15.1's quad start sphere made Quad Remesh with X symmetry (the default) leave a chain of poles and stretched quads along the mirror seam, so new scenes start with the triangle sphere as before. The quad sphere stays under **Parts > Append > Quad Sphere**.
changed: **Start sphere** (#212): `new_sphere` makes the triangle icosphere again (as before 0.15.1); `new_sphere quad=true` makes the quad sphere, which **Parts > Append > Quad Sphere** also adds. Quad Remesh with X symmetry on the quad sphere left a chain of poles and stretched quads along the X = 0 seam (reported on 0.15.1).
testers:
  - Any OS: File > New Sphere, then Quad Remesh with X symmetry on: an even all-quad result, no slit along the middle.
---
A fallback while the quad sphere's Quad Remesh seam is fixed. Mentions #212 without closing it again.
