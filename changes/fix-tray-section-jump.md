---
fixed: Opening a tray section below an open one (Parts, then Garments or Geometry) no longer scrolls the tray past the section you clicked. Its header stays where you clicked it, or at the top of the tray when the closed section above was longer than the scroll. Shift+click is unchanged.
member_request: true
testers:
  - Any OS, Classic setup: Tool tray, Parts open, scroll down a little, click Geometry. The Geometry header stays in view instead of jumping off the top.
  - Shift+click a section header: nothing moves.
---
Reported by rand_gogh. Test: tests/ui/tray_section_jump.sfui.
