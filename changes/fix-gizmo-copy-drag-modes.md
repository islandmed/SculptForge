---
whats_new: **Ctrl+drag a gizmo handle copies in every stroke mode**: it only worked with the Dots stroke; with Lasso, Rect, Circle or Polyline picked it drew a mask shape instead. It also works on a Tube Part now (the copy is a whole new Part, curve points included).
tour: none (the existing Ctrl+drag copy, no new control)
fixed: **Gizmo Ctrl+drag copy**: Ctrl+drag on a gizmo handle now copies whatever the stroke mode is (before: only Dots; Lasso, Rect, Circle and Polyline masks took the press), and on a Tube Part it copies the Part with its curve points and drags the copy (a click that moves nothing makes no copy). Off the handles Ctrl still masks. Thanks tysoares on Discord.
testers:
  - Any OS: pick Lasso Mask (Ctrl+B), press W, Ctrl+drag a gizmo arrow on a sphere: a copy appears and moves; Ctrl+Z twice takes the move and the copy away. Repeat with Rect, Circle and Polyline.
  - Draw a curve (Tool > Tube), turn Draw Tube off, press W, Ctrl+drag an arrow: a second curve Part with the same points is dragged out; Ctrl+click on a handle makes no copy.
  - Ctrl+drag on the background still draws the mask shape.
---
PanelMasking.cpp maskSelectMouseDown and PanelCut.cpp cutPolylineMouseDown (Polyline Mask) let a handle under the pointer through to
gizmoMouseDown; Gizmo.cpp copies a Tube Part with part_duplicate and takes the copy back on a click. Test: tests/ui/gizmo_copy_drag_modes.sfui.
