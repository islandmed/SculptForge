---
whats_new: **Watch a USD file**: **File > Watch USD file...** opens a USD file as Parts and reloads them each time the file is saved again, so a scene from another program stays in step while you sculpt. A Part you changed here asks first.
highlight: Watch a USD file
added: **Watch USD file** (File > Watch USD file..., Classic: with Show newer menu rows): opens a `.usda`, `.usd` or `.usdz` file as Parts and
  reloads them when the file is saved again (its time and size are looked at once a second; the change is read once it has
  stopped changing for a moment; local files only). Each Part reloads as one undo step; a Part changed here is not replaced
  until you choose Reload from file or Keep mine. New objects become new Parts. File > Stop watching USD file ends it.
member_request: true
testers:
  - Any OS: File > Watch USD file... on a .usda written by another program (or File > Export USD from a copy of SculptForge); save it again with a change; the Part updates within a second or two and Edit > Undo brings the old one back.
  - Sculpt a stroke on a watched Part, then save the file again; a window asks Reload from file or Keep mine.
---
Local file watching only: no network, no IPC. Core: io/UsdWatch.{h,cpp}; menu and dialog: app/PanelUsdWatch.cpp.
