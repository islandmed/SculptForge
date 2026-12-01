---
changed: What's New is drawn in the frame the UI library hides its pop-up, and its body is solid from the first frame; a brief blink of the whole UI on some Windows first starts is still being traced.
testers:
  - Windows, first start after an update (the profile has an older last-seen version): watch What's New open and sit on it for 10 seconds, six times (a phone video or a 60 fps capture will do): count the frames where the 3D view shows alone, and send the log lines "UI frame dropped" if the app wrote any.
  - Click another program's window and back while What's New is open: the window does not blink.
---
Checked: ui_whats_new_no_dropped_frame (the window is in the draw data in every frame, also right after pop-ups are closed) and ui_whats_new_no_see_through, at 1366x768 and 1920x1080.
