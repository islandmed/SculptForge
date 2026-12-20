---
whats_new: **Polygon mode**: one Undo after **Span** puts the selection back too, and **Extrude** on a whole open plane now closes the back (**Close bottom**, on by default) so the result is solid.
tour: none (a fix and an option in an existing panel)
added: **Extrude** (Polygon mode) has a **Close bottom** option, on by default: when the selection is a whole open patch (a plane, a sheet, a
  lid: every border edge is an open edge of the Part) the original faces stay behind the walls, turned to face outward, so the result is a
  closed solid instead of a hollow shell. A selection with a border on the surface, and **Individual**, are unchanged; untick it for the old
  open shell. `poly_op extrude closeBottom=false` does the same from scripts. Asked for by tpqz.draw on Discord.
fixed: Polygon mode: after **Span**, one **Undo** now puts back the selection too (the edges you spanned between come back selected); before,
  they stayed as they were until a second Undo. **Redo** selects the new band again, for every Polygon mode operation. Thanks Rand_Gogh on Discord.
testers:
  - Any OS: Tool > Polygon, Edges, select two opposite open loops of a tube, Span, Undo once: the mesh is as before and the two loops are selected again; Redo selects the band.
  - Any OS: New plane, Polygon > Faces, select all, Extrude: the result has a bottom (turn the view under it; Mesh check says closed). Untick Close bottom: open box again.
  - Any OS: Extrude one side of a cube, or a few cells of the middle of a plane: nothing extra appears.
---
Both asks from the members-plan batch (mb-poly-fixes). Individual extrude does not close bottoms (neighbouring boxes would share their back edges).
