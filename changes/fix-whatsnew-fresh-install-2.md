---
fixed: What's New no longer drops out for a frame when its pop-up window is hidden by the UI library (the window and its dim are now drawn in that frame too), and its body is solid from the first frame instead of see-through while it fades in. A rarer blink of the whole screen's UI on Windows is still being traced; the log now records it.
testers:
  - Windows, first start after an update (the profile has an older last-seen version): watch What's New open and sit on it for 10 seconds, six times (a phone video or a 60 fps capture will do): count the frames where the 3D view shows alone, and send the log lines "UI frame dropped" if the app wrote any.
  - Click another program's window and back while What's New is open: the window does not blink.
---
Checked: ui_whats_new_no_dropped_frame (the window is in the draw data in every frame, also right after pop-ups are closed) and ui_whats_new_no_see_through, at 1366x768 and 1920x1080.
