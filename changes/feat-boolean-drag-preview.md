---
whats_new: **Boolean preview follows a moved cutter**: with **Tool > Parts > Boolean > Preview** on, dragging a Subtract or Intersect Part with the Transform gizmo now shows the cut moving with it, the cutter drawn see-through over the result (**See-through cutter** turns that off). **Esc** during the drag puts it back; **Make Boolean Mesh** applies it.
highlight: The Boolean cut follows a dragged cutter
tour: none (the Boolean preview has no slide)
queue: 1583628216642572358
added: **Boolean preview while dragging a cutter** (Tool > Parts > Boolean > Preview): moving, turning or scaling a cutter with the Transform gizmo shows the Boolean result following it during the drag (before, a whole Part dragged with the gizmo only updated the result on release). Results up to about 350,000 triangles follow the drag; on heavier scenes the cutter moves smoothly over the last result and the new one lands on release, so the drag never stutters. A cutter sunk inside the base shows faintly through it. The picked Subtract or Intersect Part is drawn see-through over the result (**See-through cutter**, on by default). Thanks tysoares on Discord.
added: **Esc cancels a Gizmo drag**: pressing Esc while dragging any Transform gizmo handle puts what it moved back where it was, with no undo step.
testers:
  - New cube, Append a sphere, move it onto a corner, set the sphere's Boolean to Subtract and the cube's to Add, Preview on. Pick the sphere, press W and drag an arrow slowly: the hole moves with the sphere during the drag, and the sphere is see-through.
  - Mid-drag press Esc with the button still down: the sphere jumps back, Ctrl+Z has nothing new to undo.
  - Subdivide the cube to about 1M triangles and drag again: the drag stays smooth, the see-through cutter moves over the old result and the cut updates when you let go; Make Boolean Mesh makes the Part.
---
For reviewers: the exact Boolean was already fast enough (bench in REPORT.md: 1M base 59 ms a run); the gap was that a
whole-Part Gizmo drag is drawn by a matrix and its vertices move only at the release, so the preview never saw the move.
The preview now takes the gizmo's matrix (App::gizmoMatrixDrags). Ghost = a blended pass after the opaque Parts (as X-Ray draws the others: nearest surface, depth then colour), 45% opacity (the glass pass draws only in PBR view).
