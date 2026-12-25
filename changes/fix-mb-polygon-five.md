---
whats_new: **Polygon mode**: Ctrl+Z steps back through selections, symmetry stops points at the middle and mirrors Merge and Collapse.
highlight: Ctrl+Z undoes selections in Polygon mode
tour: none (refinements of a mode, no slide)
added: **Ctrl+Z undoes selections** in Polygon mode, in order with the edits. With symmetry on, **Merge** and **Collapse**
  mirror, and moved points stop at the middle. Edge **Extrude** previews while its Distance slider moves. Reported by chet9999 on Discord.
changed: In Polygon mode, turning the gizmo off (Q) stays in the mode; Esc, the button or a brush leaves it.
testers:
  - Polygon mode on a cube: select, select more, Ctrl+Z steps back one selection at a time; Q keeps the mode.
  - Symmetry X: drag a point across the middle (it stops); Merge an edge on one side (both sides merge).
---
