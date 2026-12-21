---
fixed: **Predictive Strokes** on a slow computer: the stroke's head and the brush cursor are drawn where the pen is about to be, and when the pen stopped or its samples arrived late the guess could run ahead of the pen and then pull back (a jelly cursor). The guess is now held to the pen's last step and drops to the pen's own position as soon as it stops. Thanks chet9999 on Discord.
fixed: **Dynamic topology with Smooth over a thin neck**: when Smooth thinned a bridge between two shapes to nothing, a ring of sliver triangles and knots stayed where it had been. Smooth now cuts the ring out and closes both ends, so the model ends in two clean closed pieces (Parts > Split parts then makes them separate Parts). Thanks tpqz.draw on Discord.
testers:
  - Any OS: Preferences > Performance, Predictive Strokes on. On a heavy mesh with a slow machine (or the floor tier), make quick strokes that stop dead: the preview head never sits ahead of the pen and does not spring back.
  - Any OS: Dynamic on, make a dumbbell (two spheres joined by a thin bridge), Smooth across the bridge several times: it ends as two closed shapes, no spiky knot at the cut; Ctrl+Z restores it.
---
