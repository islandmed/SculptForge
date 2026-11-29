---
fixed: A panel in a window of its own: dragging its scroll bar (or a slider) with a pen held the item but did not move it, because the pen's position was put back on the system cursor every frame. The window now keeps the pointer on the pen. Reported by Tpqz_ on Discord.
---
src/app/PanelWindows.cpp, src/app/UiLayout.{h,cpp} (PanelPen), tests/test_shell_layout.cpp.
