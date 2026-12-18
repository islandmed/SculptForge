---
whats_new: **The gizmo moves with the object**: dragging a Move handle (or the centre) now carries the gizmo and its pivot along while you drag, and it stays at the new place afterwards. It used to wait at the old place until you let go.
tour: none (the gizmo behaves as it should, no new control)
fixed: **Gizmo Move drag**: the gizmo and its pivot now travel with the Part (or the selection, or a Tube's points) during the drag instead of staying behind and jumping on release. Turning and scaling still happen about the pivot, which stays put; a pivot you placed yourself (Alt+drag, Alt+click) is still yours, and undo and redo put the gizmo back and forward as before. Thanks tysoares on Discord.
testers:
  - Any OS: press W, drag an arrow or the centre of the gizmo on a Part: the gizmo stays on the Part the whole drag; Ctrl+Z puts both back.
  - Press R and turn a ring, then E and scale: the pivot stays where it was (they turn and scale about it).
  - Alt+drag the gizmo off the Part, then Move-drag it: it keeps its own pivot and moves along with the drag. Reset takes it back to the centre.
  - Select two Parts' worth of work with All Parts on, or a Tube's points, and drag: the gizmo follows them too.
---
Gizmo.cpp: gizmoDragTo sets gizmo_.pivot = startPivot + translate every frame (the release already did); gizmoWorldSize keeps the
press's size while a drag is on (no feedback through the depth arrows); a click that moves nothing and a cancelled Tube drag put the
pivot back. Test: tests/ui/gizmo_pivot_follows.sfui.
