---
fixed: **Quad Remesh with symmetry no longer leaves a chain of poles along the mirror seam.** On a quad sphere the seam kept a row of valence-3/5 vertices (140 poles at 5k quads where the sphere needs 8), and a real model's centreline showed pinched quads. Thanks @SonicBlue555.
testers:
  - Any OS: New scene (X symmetry on), or Parts > Append > Quad Sphere; Quad Remesh at 5000 with symmetry X, wireframe: the seam down the centre is a clean line, no diamonds or pinches.
  - Any OS: File > New from Starter Mesh > Human Head, Quad Remesh at 5000 with symmetry X: the poles stay near the run without symmetry, and there are no folds along the centre.
---
A symmetry cut is an open boundary, and the cross field put its singularities next to it; there the lattice degenerated and the extraction's repair left valence-3/5 vertices on the seam. The field is now held tangent to the seam for 5-10 quads inward, growing with the target density (core/QRemesh2.cpp). A sphere goes from 140/88 poles at 5k/10k to 12/16 (and 427 to 48 at 20k), and the starter head keeps its seam at the run without symmetry (68 poles at 5k against 53, 0 folds against 7). Features and guides keep their own direction. Test: tests/test_start_sphere.cpp.
