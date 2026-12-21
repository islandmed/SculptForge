---
whats_new: **Roll stroke** (Sculpt > Stroke, or **More** on the bar) lays a brush's alpha along the stroke like a tape, one whole alpha after another, end to end, so seams, stitches, chains, zips and treads come out as one strip instead of separate dabs. It works best with a patterned alpha (stitch, chain, belt) on gentle curves: each tile stays rigid, so tight turns show steps at the joins. With Dynamic on, Roll can finish a few seconds after you lift the pen on very dense meshes (every tile is laid, none skipped). A new **Roll Stitch** brush (Cloth & Folds) and a seamless **Stitch Strip** alpha start you off.
tour: none (an option in Sculpt > Stroke and More on the bar)
member_request: true
added: **Roll stroke** (Sculpt > Stroke, **More** on the bar and the stroke picker; `brush_alpha_options roll=true`): the brush's alpha is laid along the
  stroke as one continuous strip. Tiles one alpha length long (the brush's diameter) are laid end to end along the path, each turning with it
  (best on gentle curves: tight turns show steps at the joins), each starting where the last ended, across fast or slow input, Lazy Stroke and curved paths. Pressure sets the depth;
  **Roll stroke width follows pressure** narrows the strip while each tile keeps its length. Works with symmetry, Local symmetry, Dynamic topology
  and micro levels; each brush keeps its own Roll. In **Tube > Brush along curve** a **Roll stroke** tick puts one whole alpha on each stamp
  along the curve (`curve_stroke roll=true`; **Whole stamps** shares the curve out equally). New **Stitch Strip** alpha (a seam of
  slanted stitches that repeats from top to bottom) and the **Roll Stitch** brush in Cloth & Folds.
testers:
  - Any OS: pick the Roll Stitch brush (Cloth & Folds), drag a long, gently curving line across a sphere; the stitch seam runs on unbroken from the press to the release, turning with your hand, with no gap or doubled stitch where one tile meets the next.
  - Any OS: Sculpt > Stroke > Roll stroke with a plain Clay brush and no alpha: a straight stroke lays a flat band (on a curve the rigid tiles show steps at the joins); turn on Roll stroke width follows pressure with a pen: a lighter press lays a narrower strip.
  - Any OS: draw a curve on a sphere (Tool > Tube > Draw Tube > Result: Curve), pick the Stitch Strip alpha, tick Roll stroke under Brush along curve, Width 1, Apply: one seam along the curve; tick Whole stamps too and it starts and ends with a full stitch pattern.
---
Roll is stored in AlphaOptions (core/AlphaOptions.h); the tile maths is core/RollStroke.h (tests/test_roll_stroke.cpp).
