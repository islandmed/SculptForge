---
whats_new: **OBJ material zones.** Opening an OBJ now turns each `usemtl` material zone into a face group, so a model from another app keeps its skin, cloth and metal regions to mask, hide or split.
tour: none (import behaviour, no screen)
added: **OBJ import reads `usemtl` material zones** as face groups, in order of first use. A face with its own `g` group keeps that group; a file with one material adds no groups. Exporting writes the groups as `g` groups, which read back the same.
testers:
  - Open an OBJ with several materials (Blender, with a `usemtl` per region): Tool > Face Groups > Show face groups colours one group per material.
  - Open an OBJ with one material: no face groups are added.
---
Rides beta.3. Face groups have no names in our model, so the material becomes the group id, not a label.
