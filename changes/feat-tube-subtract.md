---
whats_new: **Tube > Result > Subtract**: draw a tube that carves into the active Part, a groove as deep as the tube is wide, with a live preview.
highlight: Carve grooves with the Tube tool
added: **Tube Subtract** (Tool > Tube > Result): each stroke is subtracted from the active Part with the exact Boolean, so a tube lying
  on the surface cuts a groove as deep as its radius and one running through cuts a channel. The view previews the cut while
  you draw, one undo step takes it back, and the faces the cut leaves get a face group of their own. `tube_new subtract=true` does the same
  from the Console and scripts.
testers:
  - Any OS: Tool > Tube > Draw Tube, Result > Subtract, drag over a sphere; the cut shows while you draw and the groove is as deep as the cursor circle is wide. Undo restores it in one step.
  - Any OS: a Part with subdivision levels says why it can't be carved instead of changing anything.
---
Branch feat/tube-subtract. Core: tubeCarveMesh / tubeSubtract in core/Tube.cpp; preview: App::updateTubeCarvePreview (PanelTube.cpp).
