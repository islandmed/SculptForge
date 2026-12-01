---
whats_new: **New scenes start with the classic sphere again; the Quad Sphere is under Parts > Append.** Quad Remesh with X symmetry on 0.15.1's quad start sphere left poles and stretched quads along the mirror seam. Reported by Fenix.
changed: **Start sphere** (#212): `new_sphere` makes the classic icosphere again (as before 0.15.1); `new_sphere quad=true` makes the quad sphere, which **Parts > Append > Quad Sphere** also adds. Quad Remesh with X symmetry on the quad sphere left a chain of poles and stretched quads along the X = 0 seam (reported on 0.15.1).
testers:
  - Any OS: File > New Sphere, then Quad Remesh with X symmetry on: an even all-quad result, no slit along the middle.
---
A fallback while the quad sphere's Quad Remesh seam is fixed. Mentions #212 without closing it again.
