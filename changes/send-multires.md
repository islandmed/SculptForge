---
whats_new: **Divide levels in Blender**: send a Part with Divide levels to Blender and it arrives with a **Multires** modifier of the same number of levels; a Multires modifier's levels come back as Divide levels.
highlight: Divide levels become a Multires modifier in Blender and back
added: **Divide levels through the Blender bridge**: a Part with smooth Catmull-Clark Divide levels is sent as its base mesh plus the top level,
  and the add-on rebuilds a **Multires** modifier with the same number of levels and the top level's shape; a Multires
  modifier in Blender comes back as Divide levels the same way. The two programs number a subdivided mesh differently, so
  they pair the vertices by position and use the result only when both subdivisions have the same faces (otherwise the
  base or the current level goes as before, and the status line says why). Lower levels follow from the top one in each
  program (Blender samples its top level). Add-on and SculptForge (docs/blender.md, Blender guide).
testers:
  - Blender 4.2+ with the add-on: in SculptForge, Divide a cube twice and sculpt; File > Blender > Send to Blender. The object has a Multires modifier with 2 levels; at level 2 it shows the sculpt.
  - In Blender add a Multires modifier, Subdivide twice, sculpt at level 2; Send to SculptForge. The Part has 3 levels (Tool > Geometry), the top level holds the sculpt.
---
Bridge/add-on change (CODEOWNERS cto).
