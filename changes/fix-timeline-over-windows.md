---
fixed: The Sculpt Timeline strip (and its tab) no longer draws over a floating window: it covered the User Guide's title,
  back and forward buttons, search box and "Open in browser" so they looked cut and dimmed. Floating windows now always
  open and stay above the strip, whichever was shown first.
testers:
  - Any OS: open Help > User Guide (Shift+F1) with the Timeline strip showing at the top; the guide's title row, buttons and search are fully clear.
  - Edit > Sculpt Timeline twice (hide, show) with the guide open: the strip stays behind the guide; click the strip where it is not covered, it still scrubs.
---
The strip windows are put just above the shell and under every floating window each frame (ui::KeepUnderFloatingWindows).
