---
whats_new: **Fold guides** (**Tool > Cloth**): draw curves on a cloth Part and the Cloth brush and Drape fold the fabric along them.
highlight: Fold guides: steer where cloth folds
added: **Fold guides** (Tool > Cloth > Fold guides, `fold_guide`): draw curves on a cloth Part with the Fold Guides brush
  (a curve that ends where it started is a loop; symmetry mirrors it; Alt+click deletes one) and the Cloth brush and
  Drape buckle the fabric along them, folds running parallel to each curve. **Fold strength** sets how firmly (0 ignores
  the curves) and **Fold width** how far from a curve it reaches; masked areas stay pinned and never fold. The curves are
  saved with the Part and ignored by Quad Remesh. The `cloth_drape` command takes fold_strength and fold_width. Set up on a dense cloth
  stays quick (the curves are looked up through a grid) and Face guides keep the Part's Fold guides.
member_request: true
testers:
  - Any OS: add a Plane, subdivide it a few times, open Tool > Cloth > Fold guides, press Fold Guides and drag a diagonal curve across it. Mask two opposite edges, pick the Cloth brush (Drag, Silk) and push the unmasked cloth toward the middle; the folds should run along your curve rather than straight across.
  - Any OS: Fold strength 0 gives the folds you got before; raise it and they follow the curve harder; Clear removes the curves.
---
Follow-up to the Cloth brush and Drape: the guides share the Quad Remesh guide storage (a flag on each curve), so
projects, Parts, Duplicate and the commands work as they do for those.
