---
changed: "**Tool > Geometry** now puts Symmetry (Make Symmetric and Mirror) right under Levels, so a flip no longer needs a scroll to the bottom of the long tray. Every control is still there, in the same groups."
testers:
  - "Tool > Geometry on a 1080p screen at 100% and 150% UI scale: Make Symmetric and Mirror show under the Levels buttons with no scrolling; Edges, Micro Detail, Resolution and Cleanup follow, and the mouse wheel scrolls to the end of the tray."
---
The harness's wheel_item now aims at the panel when its item is scrolled out of view (as click does), so a UI test can scroll a long tray towards an item; ui_geometry_tray_reach covers the order and the wheel, ui_extract_mirror has its Mirror and axis steps back. Measured at 1440x900 (100%): Mirror sat 1270 px below the Geometry header, two tray heights; it now sits 257 px below it.
