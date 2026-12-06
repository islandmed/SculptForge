---
whats_new: **Repeat along curve** now follows the curve: drag a point and the chain, stitches or rivets move with it. Copies can taper, follow the curve's thickness, twist along it and stand on the surface under it.
highlight: Chains and stitches that follow the curve
added: **Repeat along curve** (Tool > Tube) keeps its copies following the curve while its points are edited (moved, resized, inserted, deleted, undone), and its sliders retune them live; **Stop following** keeps them as they are. New controls: **Twist along**, **Size**, **Size at the end** (a taper), **Follow thickness** (copies sized by the curve's point radii) and **Stand on surface** (the copies' thinnest side leans to the surface normal, so stitches lie flat on a curved model and rivets stand up). Commands `tube_repeat` (new arguments `end_scale`, `follow_radius`, `twist`, `surface`, `live`), `tube_repeat_set`, `tube_repeat_stop`.
testers:
  - Any OS: draw a curve over a model, Repeat a small Part along it (Tool > Tube), then drag one of the curve's dots: the copies move with it.
  - Any OS: set Stand on surface to 1 with the curve on a curved model: flat copies lie on the surface; set Size at the end to 0.3: they taper.
---
