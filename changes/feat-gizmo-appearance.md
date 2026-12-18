---
whats_new: **Transform gizmo**: a thin outer ring in All mode scales the model evenly (drag out to grow, in to shrink), and **Sculpt > Draw & Tablet > Camera > Transform gizmo** (also **Look** in the Gizmo panel) sets Handle size, Line weight, Opacity and **Fade while dragging**, so the model shows through the gizmo while you drag.
tour: none (a setting and a handle, no slide)
added: **Gizmo outer ring** (All mode): the four even-scale tabs are now one thin ring all the way round the view ring. Drag it away from the pivot to grow, toward it to shrink (100% where you grab it); Shift snaps to 10%, one undo step, and it labels itself **Scale all** while it is lit.
added: **Gizmo look** (Draw > Camera > Transform gizmo, and Look in the Gizmo panel): Handle size (70-160%), Line weight (50-200%), Opacity (30-100%), Fade while dragging (on, half) with its own level, and Reset gizmo look. They show live and are saved with the preferences.
testers:
  - Press Shift+W (All), drag the thin outer ring out and in: the model grows and shrinks about the pivot; Ctrl+Z undoes it in one step.
  - Draw > Camera > Transform gizmo: move Handle size, Line weight, Opacity; the gizmo follows live. Drag any handle: the gizmo fades so the model shows through.
  - Reset gizmo look brings everything back; restart: the values are kept.
---
For reviewers. What there was before, against the owner's list (12-17):
- Outer uniform-scale handle: four short tabs on the screen diagonals (All mode only). Now one full ring (pick anywhere on it); the drag is
  radial (distance from the pivot over the grab distance) instead of the diagonal x - y sum, so it feels like pulling a rubber band.
  Scale mode keeps its centre ball (diagonal drag as before); Rotate has no scale handle (the modes stay separate).
- Size: only the corner axes had **Gizmo size** (Small/Medium/Large). The Transform gizmo's radius was a constant (105 px x UI scale);
  now x Handle size. Line weight, Opacity: new. The gizmo dimmed the other handles to 45% while a drag ran, fixed and not
  switchable; now the whole gizmo (the dragged handle too, still yellow) fades to a level you choose, on by default at 50%.
- Roll threshold (tangent roll vs plane drag): not needed. Our Rotate has no ambiguity: an edge-on ring is either faint and no
  handle (All) or a tangent drag from the start (Rotate); there is no angle at which a drag switches kind.
- Numeric input: already there (Gizmo panel: Move, Rotate, Scale fields + Apply, one undo step).
- Corner brackets round the selection bounds (in their video): not asked for in the list; not built.
- Outside the rings the picks are unchanged; `tests/test_gizmo_all.cpp` covers the full ring (all angles, nothing just beside it).
- New command `gizmo_look` (app only, like `gizmo_mode`) and UI-test values gizmo_size / _line_weight / _opacity / _fade / _fade_to / _alpha_now.
- docs/guide/images/gizmo-all.jpg still shows the old four tabs: retake it with the next gizmo shots (a public image: owner picks).
