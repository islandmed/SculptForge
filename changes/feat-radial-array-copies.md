---
whats_new: **Arrays**: **Tool > Parts > Array** shows the active Part as live copies in a ring, a row, a grid or a
  spiral. Sculpt the Part and every copy changes; **Apply** makes them linked Parts, **Merge** one mesh.
highlight: Arrays: live rings, rows, grids and spirals of a Part
added: **Arrays** (Tool > Parts > Array): copies of the active Part placed by a rule, Radial (count, axis, span,
  radius, centre), Linear (count, offset), Grid (X, Y, Z counts and spacing) or Spiral (count, axis, turns, rise,
  radius), up to 1024 items. The copies are drawn from the Part's own mesh, so sculpting it changes them all and they
  cost almost no memory. Apply turns them into linked Parts, Merge into one mesh, Remove takes them away; each change
  is one undo step. Saved in projects (older versions open the Part alone); exports write the copies (glTF, GLB and
  USD as instances). A glass Part's copies draw as glass too (up to 64, fewer for a dense Part; the rest show solid and the panel says so).
  Commands `part_array`, `part_array_apply`, `part_array_remove`.
testers:
  - Any OS: Tool > Parts > Array > Radial on a sphere moved off the origin: a ring of 6 round the origin. Drag Count
    and Span: the copies follow while you drag; Ctrl+Z steps back one setting at a time.
  - Sculpt the Part with an array: every copy shows the stroke at once, orbit stays smooth.
  - Apply: the copies become linked Parts exactly where they were; one Ctrl+Z takes them all away again.
  - Merge, then export OBJ and GLB: every copy is in the file, where it was shown.
  - Save, reopen: the array is back with the same settings.
---
Instanced draw of the source's GPU mesh (one SceneMesh per copy, same key); Part::array saved as the optional
"array" key (no format version bump).
