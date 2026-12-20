---
whats_new: **Boolean preview keeps up on heavy scenes**: dragging a cutter with the Transform gizmo now shows the cut moving with it on dense models too, not only when you let go.
tour: none (the Boolean preview has no slide)
queue: 1583628216642572358
changed: **Boolean preview while dragging a cutter on heavy scenes** (Tool > Parts > Boolean > Preview): on results too big to send to the graphics card every step, the cut now follows a cutter moved with the Transform gizmo during the drag as well (before, the cutter moved over the last result and the cut came only on release). Only the part of the result around the cutter is sent each step, so the drag stays smooth; the whole result lands on release, and **Esc** puts the result back at once. A cutter with a Boolean blend, or one dragged so far that the area around it gets too big, still updates on release. Thanks tysoares on Discord.
testers:
  - New sphere at subdivision 8 (Tool > Parts > Primitive, or the command search: new sphere), Append a sphere, move it into the front of the big one, set it to Subtract and the big one to Add, Preview on. Pick the small sphere, press W and drag an arrow slowly: the hole slides with it during the drag, no seam or flicker around it, and the frame rate stays smooth.
  - Mid-drag press Esc with the button still down: the hole is back where it started at once; Ctrl+Z has nothing new.
  - Drag and let go: the result settles where you let go; Make Boolean Mesh makes the Part.
  - Set the cutter's Blend above 0 and drag: the cutter moves over the last result and the cut comes on release (as before).
---
For reviewers: a heavy result (over kDragTriangles, 350k) used to stop following during a Gizmo drag because each landing
was a whole upload (55 ms at 1.3M). Now the result already on the GPU stays drawn (its triangles in a region around the
cutter hidden: one index upload when the region moves) and each run sends only its own triangles in that region (the near
mesh, with a hidden ring so curvature/normals at its edge match). Exact by construction (a cut changes only triangles that
meet the moved cutter; a piece of a cut triangle keeps a corner on it); the UI test checks far + near = the run's result
as a multiset of triangles (boolean_preview_split_exact). The drag's operands are copied once and each run copies them on
the worker, not the main thread. Bench numbers in REPORT.md.
