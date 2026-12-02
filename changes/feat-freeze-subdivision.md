---
whats_new: **Freeze Levels**: change the base of a Part with subdivision levels (remesh it, edit its polygons) and
  **Unfreeze Levels** puts the sculpted detail back on new levels (**Tool > Geometry**, Levels).
highlight: Freeze Levels: remesh the base cage and keep the sculpted detail
added: **Freeze Levels** and **Unfreeze Levels** (Tool > Geometry, Levels; `subdiv_freeze_detail`, `subdiv_unfreeze`): Freeze keeps
  the top level's detail aside and leaves the level shown (Level 1 for the base cage) as a plain mesh, so Voxel Remesh, Quad Remesh
  and polygon edits can change its topology; Unfreeze adds levels until the top is about as fine as before and projects the detail back (vertex paint
  too), the lower levels following it. New forms far from the old surface stay smooth. Each is one undo step; projects keep a frozen Part.
changed: The question before Voxel Remesh, Quad Remesh, Decimate and the other one-mesh tools on a Part with levels says what each
  button does: both work on the level shown; **Freeze Levels and Proceed** now keeps the detail (Unfreeze Levels puts it back
  afterwards), and the new **Proceed** drops the levels, as the old button did.
testers:
  - Any OS: sculpt detail on the top level of a Part with 4 levels, step to Level 1, Freeze Levels, Voxel Remesh, Unfreeze Levels: the detail
    is back on the new levels; close-ups of edges and creases look like before.
  - Any OS: Freeze Levels, save, reopen: the palette says the levels are frozen and Unfreeze Levels still works.
  - Any OS: Voxel Remesh on a Part with levels: the question offers Freeze Levels and Proceed, Proceed and Cancel; each does what its line says.
---
Queue row "Freeze subdivision" (owner 11-30 queue push); areas/mesh.md 11-30 levels-confirm note.
