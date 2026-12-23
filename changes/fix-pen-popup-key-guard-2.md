---
whats_new: **Pen pop-ups stay open**: the size and intensity pop-ups (S, U, I, O), the Quick Menu, the stroke popup and the radial menus are no longer closed by a click a tablet driver sends beside a pen that only hovers; only a touch, a click, Esc or a pick closes them.
tour: none (a pen fix, no slide)
fixed: **Pop-ups closing under a hovering pen**: a click a tablet driver sends while the pen only hovers (a Wacom on macOS) closed the size and intensity pop-ups, the Quick Menu, the stroke popup and the radial menus, or confirmed a slider at once. A hovering pen's stray press no longer counts; the pen's own tap, a mouse click with the pen away, Esc and a pick work as before. For a tablet that still closes one, **popup-log.txt** (a file of that name in the settings folder, or the SF_POPUP_LOG variable) records the pen, key, focus and mouse events around an open pop-up and what closed it.
testers:
  - macOS with a Wacom pen: hold S (or tap it) and move the pen above the tablet, over the slider; it stays open and the size follows; touch the tip to confirm.
  - Same with U, Space (Quick Menu) and G (stroke popup): hovering never closes them.
  - If one still closes: make an empty file named popup-log.txt in the settings folder, repeat, and send the file. It has pen, mouse and shortcut events only, no typed text.
---
Guard: App::penHoveringNow (pen in range, tip up, moving, no touch in the last 0.15 s) drops a mouse device's left/right button while a pop-up is open, and keeps a stale press from arming the slider's close-on-release. Log: PopupLog.cpp. Test: tests/ui/pen_hover_popup_clicks.sfui (fails with the guard off). Regression guard for hover/leave/focus: tests/ui/pen_hover_popups.sfui.
