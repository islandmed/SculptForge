---
whats_new: **Roll stroke** (Stroke settings and the Stroke Dock) lays a brush's alpha along the stroke like a wheel or tape, tile after tile with no gaps, so seams, stitches, chains, zips and treads come out as one continuous strip. A new **Roll Stitch** brush (Cloth & Folds) and a seamless **Stitch Strip** alpha start you off.
highlight: Roll: seams and treads in one strip
tour: none (an option in the Stroke settings and the Stroke Dock)
member_request: true
added: **Roll stroke** (Sculpt > Stroke, the Stroke Dock and the stroke picker; `brush_alpha_options roll=true`): the brush's alpha is laid along the
  stroke as one continuous strip. One tile is one alpha length (the brush's diameter), its top follows the path and bends with it, and
  each tile starts where the last ended, across fast or slow input, Lazy Stroke and curved paths. Pressure sets the depth;
  **Roll stroke width follows pressure** narrows the strip while each tile keeps its length. Works with symmetry, Local symmetry, Dynamic topology
  and micro levels; each brush keeps its own Roll. In **Tube > Brush along curve** a **Roll stroke** tick puts one whole alpha on each stamp
  along the curve (`curve_stroke roll=true`; **Whole stamps** shares the curve out equally). New **Stitch Strip** alpha (a seam of
  slanted stitches that repeats from top to bottom) and the **Roll Stitch** brush in Cloth & Folds.
testers:
  - Any OS: pick the Roll Stitch brush (Cloth & Folds), drag a long curved line across a sphere; the stitch seam runs on unbroken from the press to the release, turning with your hand, with no gap or doubled stitch where one tile meets the next.
  - Any OS: Sculpt > Stroke > Roll stroke with a plain Clay brush and no alpha: a flat band is laid along the stroke; turn on Roll stroke width follows pressure with a pen: a lighter press lays a narrower strip.
  - Any OS: draw a curve on a sphere (Tool > Tube > Draw Tube > Result: Curve), pick the Stitch Strip alpha, tick Roll stroke under Brush along curve, Width 1, Apply: one seam along the curve; tick Whole stamps too and it starts and ends with a full stitch pattern.
---
Reviewers: see REPORT.md. Roll is stored in AlphaOptions (core/AlphaOptions.h); the tile maths is core/RollStroke.h (tests/test_roll_stroke.cpp).
