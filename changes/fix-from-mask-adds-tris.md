---
whats_new: **From mask** keeps quads whole: the group border no longer cuts a quad into two triangles ("teeth" along a sharpened mask).
fixed: **Tool > Face Groups > From mask** (and Ctrl+W) on a quad mesh decided each triangle on its own, so where a sharpened mask's border crossed a quad one half joined the group and the border looked like it had added triangles along it. A quad now goes in or out as a whole (the average mask of its four corners); triangle meshes still decide per triangle. The mesh itself is never changed. Reported by RichardAMcC on Discord.
testers:
  - Any OS: on a quad head, mask the lips, Sharpen the mask (Ctrl+Alt+click), Tool > Face Groups > From mask; the group border follows whole quads, no diagonal teeth, and Undo takes it back in one step.
---
Regression tests: facegroup_from_mask_never_changes_topology, facegroup_from_mask_keeps_quads_whole (tests/test_facegroups.cpp).
