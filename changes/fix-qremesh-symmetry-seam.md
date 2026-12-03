---
fixed: **Quad Remesh with symmetry no longer leaves a chain of poles along the mirror seam.** On a quad sphere the seam kept a row of valence-3/5 vertices (140 poles at 5k quads where the sphere needs 8), and a real model's centreline showed pinched quads.
testers:
  - Any OS: New scene (X symmetry on), or Parts > Append > Quad Sphere; Quad Remesh at 5000 with symmetry X, wireframe: the seam down the centre is a clean line, no diamonds or pinches.
---
A symmetry cut is an open boundary, and the cross field put its singularities next to it; there the lattice degenerated and the extraction's repair left valence-3/5 vertices on the seam. The field is now held tangent to the seam for 10 quads inward (core/QRemesh2.cpp), which moves the singularities out of the boundary layer; a sphere keeps its 8 poles at 2k-10k. Test: tests/test_start_sphere.cpp.
