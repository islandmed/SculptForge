---
whats_new: **Brush along curve** has a **Spacing** slider: 2 lays the stamps edge to edge, so an alpha repeats along a curve as a pattern.
tour: none (one slider in an existing panel)
added: **Spacing** in Tool > Tube > Brush along curve: how far apart the stamps are, in brush radii (the same value as
  `curve_stroke`'s `spacing`). Left at the start, the brush's own spacing is used, as before; 2 puts one stamp after another
  edge to edge, so a stitch, rivet or scale alpha repeats along the curve instead of blurring into one band. The guide's
  Tube chapter says how Width and Spacing make a pattern and that the stamps turn with the curve. Reported by Clarois3D on Discord.
testers:
  - Any OS: draw a curve on a sphere (Tool > Tube > Draw Tube > Result: Curve), pick an alpha such as Rivets, Brush along curve Width 3, Spacing 2, Apply: separate stamps along the curve, each turned with it; with Spacing at the start they blur into a band.
---
Follow-ups logged as ideas (not built): honor the Alpha palette's Angle and Jitter along the curve; a spacing that fits a whole number of stamps to the curve's length.
