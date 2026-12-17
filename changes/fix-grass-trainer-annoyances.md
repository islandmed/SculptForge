---
whats_new: **Parts list** stays put when you click a Part; **View > Show symmetry line** draws where Symmetry mirrors; **Quad Remesh** no longer leaves a gap along an unwelded seam and never hands back holes in a closed model.
queue: 1583005119950098513
tour: none (small fixes and one view switch, no slide)
added: **Show symmetry line** (View menu, and under the symmetry buttons in Sculpt > Symmetry & Gizmo; `symmetry_line on=true|false` in the command language):
  a thin line in the axis's colour where each Symmetry plane (X, Y, Z; with Local, the Part's own) cuts the active Part, so you see where
  strokes mirror (a plane seen from the side is a line, from a corner a square). Off by default, saved in the preferences. Requested by
  the_grass_trainer on Discord.
fixed: **Parts list** (Tool > Parts): a click on a Part you can see no longer scrolls the list (it used to centre the clicked row). A Part
  chosen from outside the list (a click on the model, Alt+click, a key) scrolls the list only as far as it takes to show its row.
  (reported by the_grass_trainer on Discord)
fixed: **Quad Remesh** on a Part that looks closed but whose halves share no points (a split seam, an unwelded import): the two halves
  were remeshed as two open pieces and the result had a gap along the seam, with or without Fill Holes First. The doubled points of the
  seam are now joined first (nothing else moves; the status line says so). And a closed model that still comes out with open edges
  is no longer handed back open: the holes are capped, else the Legacy method's closed result is used, else the Part stays as it was and
  the status line says why. (reported by the_grass_trainer on Discord)
testers:
  - Tool > Parts with a dozen Parts, the list scrolled: click a visible row; the list does not move. Click a Part on the model that is out of the list's view; the list scrolls just enough to show it (not to centre it).
  - View > Show symmetry line, then X on: a red line down the middle of the model in the front view; turning on Y and Z draws theirs too. Off again: gone. Restart: the setting is kept.
  - Quad Remesh a Part made by Split along a seam and merged back without welding (or any model Mesh Check calls "open" that looks closed): the quads close across the seam without Fill Holes First.
---
Reviewers: the symmetry line is drawn as a square on each mirror plane (ImGui overlay, one cached bounds query per edit), edge-on it is a
line. Default is OFF: nothing was drawn before, so "as today" is no line. Flip `showSymmetryLine` in Config.h to change it.
Quad Remesh 2 gave a closed result for every closed manifold input tried (sculpted sphere, deep creases, pinched neck, 1% pancake,
organic 0.5% shell, T-junction-free); the holes came from unwelded seams (see tests/test_qremesh2_closed_input.cpp). Fill Holes First does
nothing on a model with no open edge.
