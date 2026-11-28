---
fixed: On a touch screen or with a pen, dragging the light ball (Render > Materials > Light) or a colour field slowly could freeze after half a second and open the Add to My Panel / shelf menu over the drag, as the sliders did. A press on the light ball and on the colour square and hue strip is now always a drag.
testers:
  - Android tablet and Linux with a pen tablet: drag the light ball in Render > Materials, fast and very slowly, and rest the pen on it for a second; the light always follows and no menu opens. Same on the colour square and hue strip of the Brush colour picker.
  - A long press on a button still opens Add to...; right-click on any control still works.
---
Branch fix/drag-widgets-no-hold, from release/0.14 (836344af, the slider fix, is in it). The long press (ui::TouchPin) skipped sliders and drag boxes through ImGui's Inputable flag (ItemIsValueBox);
a hand-made drag widget (an InvisibleButton read through IsItemActive) set no such flag, so a slow drag on it was taken for a hold. ui::MarkDragWidget() (app/ItemInfo.h) sets it: used on the light pad (PanelView.cpp lightPad) the colour square and hue strip (Pickers.cpp) and Vertex Paint's colour wheel (PanelVertexPaint.cpp, ImGui ColorPicker3).
Tests: tests/ui/touch_lightpad_drag.sfui, tests/test_hooks_off.cpp.
