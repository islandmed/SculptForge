---
whats_new: **Shape pack**: **Tool > Parts > Append** has 18 more primitives in three sections, **Rounded** (rounded box,
  rounded cylinder, dome, bowl, egg), **Hard surface** (tapered box, prism, star, gear, arch, stairs, I-beam, L-beam,
  U-channel) and **Curves** (threaded rod, coil, knot, chain link), each with its own settings (teeth, bevel, turns, steps...)
  that stay editable until you sculpt it.
highlight: 18 new primitives: gears, bevelled boxes, coils, stairs and more
added: **Shape pack** (Tool > Parts > Append > Rounded, Hard surface, Curves): rounded box, rounded cylinder, dome,
  bowl, egg, tapered box, prism, star, gear, arch, stairs, I-beam, L-beam, U-channel, threaded rod, coil, knot and chain
  link, each with an outline icon in the menu. Like the first ten, their settings (bevel, teeth, turns, steps,
  thickness...) show in the Parts panel and rebuild the Part until it is sculpted, Low-poly or Dense, along any axis;
  every shape is closed, quads but for cap fans, one face group per logical part. `part_append` / `part_primitive`
  take `count`, `count2` and `amount` for them.
testers:
  - Any OS: Tool > Parts > Append > Hard surface > Gear; drag Teeth, Tooth depth and Hole in the Parts panel: it rebuilds each time, Ctrl+Z steps back.
  - Append each shape with Low-poly on, then Polygon mode: the quads are clean, Mask by face group picks each part.
  - Save the project with a gear and a coil, open it again: their settings still show.
---
