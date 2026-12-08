---
fixed: **macOS: Ctrl+click works again.** Ctrl+click on the mask tile now opens the Mask Pen / Lasso / Rectangle / Circle picker, and Ctrl+drag draws the mask rectangle instead of zooming the view. The app was turning a Ctrl+left click into a right click on a Mac. Cmd+click did and still does the same as Ctrl; a real right click and the trackpad's two-finger click are unchanged. Reported by Fenix.
testers:
  - Mac: hold Ctrl and click the mask tile on the right shelf: the shape picker opens. Hold Ctrl and drag on empty background (or beside the model): a mask rectangle with the Classic sculpting keys. Repeat with Cmd. Then right-click (or two-finger click) the canvas: the Quick Menu still opens.
---
Reviewers: src/app/MacCtrlClick.h (Dear ImGui's ConfigMacOSXBehaviors aliases Ctrl+Left to Right inside AddMouseButtonEvent; the guard drops it for button events only and keeps the Cmd/Ctrl swap), tests/test_mac_ctrl_click.cpp. SDL's own hint stays off, so SDL already sent a left click.
