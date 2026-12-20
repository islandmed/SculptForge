---
whats_new: **Split keeps mirrored pieces together** (Tool > Parts > Split): a checkbox, on at first, keeps a piece and its mirror image (two horns, two eyes from Insert or a Library append with Symmetry) in one Part. **Merge** now warns when Parts nearly coincide (black dots after merging) and offers **Nudge apart** or **Voxel merge**.
tour: none (the Parts panel, no slide)
member_request: true
added: **Split: Keep mirrored pieces together** (Tool > Parts). Split groups, Split parts and Split hidden / masked / unmasked keep a piece and its mirror image across the X, Y or Z plane through the origin in one Part (on at first; `keep_mirrored=false` splits every piece apart). **Merge down / Merge visible** notice Parts that nearly coincide (over 5% of the smaller Part's surface within 0.1% of the pair's size of the other) and say so in the confirm window, with **Nudge apart** (moves the lower Part's coinciding surface off by 0.2% of the size before merging, `overlap=nudge`) and **Voxel merge** (merge, then a Voxel Remesh); otherwise the window is as before. Thanks wacom and rand_gogh on Discord.
testers:
  - Any OS: New sphere, Insert a cube on the surface with X symmetry on (two cubes). Split parts with the checkbox on: the two cubes are one Part; with it off, two Parts.
  - Any OS: mask one of the two inserted cubes, Split masked: both cubes go into the new Part (with the checkbox off, only the masked one).
  - Any OS: Duplicate a Part and Merge down onto the copy: the confirm says the Parts nearly coincide and offers Nudge apart and Voxel merge; a Part standing apart from the other merges with the old window.
---
Overlap: shares the Parts panel with feat/mb-parts-list-range (same branch).
