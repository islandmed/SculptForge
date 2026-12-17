---
whats_new: **Send to Blender** keeps the place of every Part: Linked Duplicates arrive as Blender linked duplicates (one shared mesh, each with its own location, rotation and scale).
tour: none (a fix, no slide)
fixed: **Send to Blender** (and the Maya, 3ds Max and Bridge sends) lost the transform of moved Parts: the Linked Duplicates of a Part all arrived at the origin, on top of the first. Blender now gets each Part where it is: Linked Duplicates are one shared mesh (Blender's linked duplicates, "Cube link 1" and so on keep their names), each with its own location, rotation and scale; a moved Part comes with its matrix. Sending back keeps the Parts' transforms.
testers:
  - With the Blender add-on: a sphere and a cube with 4 Linked Duplicates moved, turned and scaled round it; Send to Blender. The Outliner lists Cube, Cube link 1-4; each has its own location, and Object Data shows one shared mesh. Press Receive in SculptForge's panel (or send back): nothing moves.
  - Maya or 3ds Max: the same scene; the copies arrive in place (as separate meshes).
---
Reported by _wacom on Discord (#help). Reviewers: the add-on reads `instance_of` and `matrix_world` for meshes SculptForge sends;
an older add-on ignores both and shows the old result. Parts without a transform go as before.
