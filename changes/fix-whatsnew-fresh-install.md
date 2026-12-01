---
fixed: What's New flickered on Windows: for a frame the window and its dim were gone and the 3D view showed alone (ImGui hides a pop-up for the frame after something closes and re-opens it, such as a focus change), and while it faded in its body was see-through for a frame, so the sphere showed through the hero and cards. It is now drawn in every frame, and its body is solid from the first.
testers:
  - Windows, first start after an update (the profile has an older last-seen version): watch What's New open and sit on it for a few seconds (a phone video or a 60 fps capture will do): no frame shows the 3D view alone, and no ghost of the sphere through the window.
  - Click another program's window and back while What's New is open: the window does not blink.
---
Checked: ui_whats_new_no_dropped_frame (the window is in the draw data in every frame, also right after pop-ups are closed) and ui_whats_new_no_see_through, at 1366x768 and 1920x1080.
