---
whats_new: **Monochrome** has a white brush ring now, and its line shows the mode: solid for Add, dashed for Subtract, dotted for Smooth.
tour: none (a colour scheme option)
added: **Monochrome**'s brush ring in the 3D view is white with a dark edge, and its line shows the mode: solid for Add, dashed for Subtract (Alt), dotted for Smooth (Shift); a grey ring for Mask. The Paint and Face group brushes keep their colour, and the tags beside the cursor and the Lazy Stroke icon's dot are white too. Every other colour scheme keeps its coloured ring.
member_request: true
testers:
  - Any OS: Edit > Preferences > Interface > Look > Colours > Monochrome. Hover the model: a solid white ring; hold Alt for dashed, Shift for dotted. Still readable on a light model, on the model and off it.
---
Reviewers: src/app/App.cpp strokeRing / drawBrushCursor / drawSurfaceCursor (the line style), tests/ui/mono_ring.sfui.
