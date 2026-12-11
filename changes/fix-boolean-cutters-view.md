---
fixed: **Boolean** cutters stay out of your way while you work on the base: with Preview on, the cutter Parts (Subtract, Intersect) are no longer drawn on top of the base when it is sculpted (the view used to switch to the raw Parts while a heavy base was being edited, so big grey slabs covered the result), and Frame and orbiting turn about the base's own bounds, not the cutters' (a cutter sticking out beyond the base pulled the view off it). Select a cutter, or turn Preview off, and they show again.
tour: none (a view fix, no new control)
testers:
  - Make a sphere, append a big cube, move it well outside the sphere (X 3), set the sphere to Add and the cube to Subtract, Preview ticked. Select the sphere and sculpt it (try a dense one): only the result (or the sphere) shows, no cube. Press F: the view centres on the sphere. Orbit: it turns about the sphere.
  - Select the cube: it shows again. Untick Boolean > Preview: the cube shows with the sphere as it is.
---
Report from a member (#bug-reports 12-10, queue rows 425 + 426). View only: no scene format or Boolean math change. App::hiddenCutters (BooleanPreview.cpp) is the one rule, used by the scene upload (App.cpp), sceneBounds, Frame (frameShown, forEachShownPoint) and the orbit pivot (a cutter under the pointer counts as background). Core: booleanCutterParts (PartBoolean.cpp), Document::visibleBounds / shownSphere take a skip list. Tests: boolean_cutters_left_out_of_view_bounds (unit), ui_boolean_cutters_view (.sfui).
