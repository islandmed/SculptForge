---
whats_new: **Remesh after each stroke works with sculpt layers**: a stroke that stretches the surface remeshes the Part and every layer stays, with its name, weight and offsets (**Tool > Remesh > Keep Sculpt Layers**). Voxel Remesh and Quick Remesh keep them too.
highlight: Remesh keeps your sculpt layers
tour: none (a checkbox next to the ones on the remesh slide)
queue: 1573783244548210730
open: geometry.keep_layers
member_request: true
added: **Keep Sculpt Layers** (Tool > Remesh, on by default, shown on a Part with sculpt layers): Voxel Remesh, Quick
  Remesh and Remesh after each stroke carry the layers onto the new surface with their names, weights and offsets,
  instead of baking them in or skipping the Part. Strokes into a layer remesh as well as strokes into the base.
  Command `remesh keep_layers=false` bakes them. Thanks Rand_Gogh, Fenix and nino3thd on Discord.
changed: The question a remesh asks on a Part with subdivision levels names its choices: **Flatten Levels and Proceed**
  (was Proceed) or **Freeze Levels and Proceed**. After a Cancel, unticking and ticking Remesh after each stroke asks again.
testers:
  - Tool > Layers > + Add, tick Tool > Remesh > Remesh after each stroke, pull a long Move or Tendril stroke; the wireframe turns even, the layer is still there and its weight slider takes the pull away and back.
  - A Part with subdivision levels; same pull, choose Flatten Levels and Proceed; the next pulls remesh without asking.
---
