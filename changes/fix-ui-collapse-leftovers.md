---
added: **Fold tabs you can't miss**: the tab on a shelf's inner edge is now a solid accent handle (a larger arrow between grip dots, "Hide panel" on hover), and a folded shelf leaves a labeled **Show panel** button with an arrow on the canvas edge instead of a thin pill; a click brings the shelf back, and so does dragging the button toward the middle of the model (the rail's says **Show tools**); a folded Tool panel leaves a **Show Tool panel** button of its own under it; the handle on an open shelf folds it when it is clicked or pulled toward the shelf's own edge.
tour: none (the same tabs, bigger and labeled)
testers:
  - Desktop: the right bar has a solid orange handle on its inner edge with an arrow; hover says "Hide panel". Click it: the bar folds and a "Show panel" button with an arrow stays on the right edge of the model. Click it, or drag it toward the middle: the bar comes back. Same for the left shelf, the top shelf and the brush row.
  - Edit > Preferences > Interface > Menu size > Compact: the handles and the Show panel button are still whole and clear.
  - Phone or tablet: the handles are the same colour and a little bigger; a tap on the pill still brings the shelf back.
---
Owner 12-10 ("things need to be visible", could not get the folded right bar back). Shell.cpp drawShelfHandles (the handle, the Show panel chip on a mouse layout, the pull-inward open), ShellGeometry kShelfTabThick 28 / kShelfTabLong 80 (was 22 / 64). Five strings translated in all ten tables (Show panel, Show tools, Show Tool panel, Hide panel and their hover texts). Test: shelf_handle_visible.sfui.
