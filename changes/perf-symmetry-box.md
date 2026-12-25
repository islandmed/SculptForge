---
fixed: On a very dense model the view comes back sooner after a stroke, an undo or a mask. The symmetry line and its note also follow a change of the mirror axes at once.
---
App::symmetryBounds (PanelParts.cpp), one box for drawSymmetryLine and drawSymmetryOriginHint. Laptop, 14.0M points: 57.3 ms -> 2.3 to 3.1 ms. Tests: ui_symmetry_line, ui_symmetry_origin_hint.
