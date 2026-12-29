---
fixed: On a heavy model a Cut's line, rectangle, lasso, circle or polyline now shows from the first moment, even while your last strokes are still being finished. The cut follows by itself, exactly where you drew it, and Esc drops it.
---
- ScreenFirst.cpp cutPress: the shape is of the screen and needs no mesh, so the press is not held. runCut asks for the cut at the release, with that view, shape, mode and depth; it waits as any command (drainQueue_).
- Presses held behind a cut or an undo are their own entry now: a stroke drawn between two cuts used to go before the first.
- Esc drops a cut still being drawn (it did nothing before).
- Still waits: Ctrl+Shift on a scale handle of the gizmo, and the other Ctrl and Ctrl+Shift boxes (hide, mask).
