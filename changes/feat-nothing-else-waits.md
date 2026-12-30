---
fixed: On a heavy model a hide or mask box (rectangle, lasso or circle) now shows from the first moment, even while your last strokes are still being finished. The hiding or masking follows by itself, exactly where you drew the box, and Esc drops it.
---
- ScreenFirst.cpp cutPress takes these boxes as it takes a Cut's: the shape is of the screen. The command is asked for at the release and waits in its order (drainQueue_).
- A box let go without a drag is a click, which asks the model: it waits as a whole press (boxPress_). A hide box around nothing still inverts what is visible, decided when it runs.
- Still waits: Polyline Mask, Ctrl boxes with Blender keys, Ctrl+Shift on a scale handle of the gizmo.
- A held press also remembers a Hold to orbit / pan / zoom key, Space and Maya's Alt before Ctrl: let go before its turn, the drag still moves the view (applyHeld).
