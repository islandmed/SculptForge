---
whats_new: **Brush along curve** now follows the alpha's **Angle**, **Angle jitter** and **Follow stroke direction**, and a new **Whole stamps** option fits a whole number of stamps to the curve.
tour: none (options in an existing panel)
added: **Brush along curve** honours the Alpha palette's options: **Follow stroke direction** turns each stamp's top along the curve
  (off: the stamps keep one direction, up, laid on the surface), **Angle** turns them by a fixed amount either way and **Angle jitter**
  by a random amount per stamp. The jitter is seeded, so pressing Apply again, or a stroke that follows its moved curve, gives the same
  stamps. `curve_stroke` takes `alpha_follow` (default true, as before), `alpha_angle`, `alpha_jitter` and `alpha_seed`.
  **Whole stamps** (Tool > Tube > Brush along curve; `fit=true`) rounds the spacing to the nearest that puts a whole number of stamps
  over the curve end to end, each in its own equal share, so a stitch or rivet pattern starts and ends clean. The first stamp is now
  turned along the curve like the rest. Reported by Clarois3D on Discord.
changed: **Brush along curve** stamps now keep one direction (up) unless the Alpha palette's **Follow stroke direction** is on; before, they always
  turned along the curve. Tick **Alpha > Follow stroke direction** to get the old look. Scripts (`curve_stroke`) still follow the curve unless `alpha_follow=false`.
testers:
  - Any OS: draw a curve on a sphere (Tool > Tube > Draw Tube > Result: Curve), pick the Stitches alpha, Brush along curve Width 3, Spacing 2, Apply: with Alpha > Follow stroke direction off the stitches all point one way; turn it on and they turn with the curve; Angle 45 turns each stitch; Angle jitter 180 scatters them (Apply again gives the same scatter).
  - Tick Whole stamps and Apply: the pattern begins and ends with a full stamp at each end of the curve.
---
Follow-ups logged as ideas (not built): use the view's up (not the world's) as the fixed direction when Follow is off; Scale and Position jitter along the curve.
