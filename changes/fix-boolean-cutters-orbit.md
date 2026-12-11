---
fixed: **Boolean** result framing: with Preview on and one cutter selected, the other cutters now stay out of Frame (F) and the orbit's bounds too (selecting one cutter used to bring every cutter back, so a far one still pulled the view off the result). The selected cutter still counts; select the base and all of them are left out.
tour: none (a view fix, no new control)
testers:
  - Make a sphere (Add), append two cubes (Subtract), one at X 3 and one at X -9, Preview ticked. Select the sphere: F centres on it and orbit turns about it. Select the X 3 cube: F takes in the sphere and that cube, not the X -9 one. Select the X -9 cube: the reverse. Untick Preview: every Part shows.
---
Follow-up to fix/boolean-cutters-view (0.16.6), member report on the bug thread. App::hiddenCutters (BooleanPreview.cpp) returned nothing whenever any cutter was active; it now drops only the active one, so the rest stay out of the scene upload, sceneBounds, Frame and the orbit pivot. Tests: boolean_cutters_bounds_with_one_cutter_picked (unit), ui_boolean_cutters_view (.sfui, two cutters, hidden / shown / selected).
