---
whats_new: **Smaller brush tiles**: the brush, stroke, alpha and material pickers use smaller tiles (48 px on a phone or an upright tablet, 56 on a computer, 64 before), so more fit on screen and a phone's six columns fit its width.
highlight: Smaller brush tiles, more room for the model
tour: none (sizes only, no new control)
changed: **Brush tiles**: the brush, stroke, alpha, material and mask-brush pickers' tiles are 48 px (narrow windows: phones, upright tablets) or 56 px, down from 64, so a picker's six columns fit a 360 px phone. The bottom shelf's tile size (Preferences > Interface > Shelf tiles) is unchanged.
testers:
  - Phone or small Android screen: press the brush tile (B); six columns of brushes fit across the screen, names still readable, each tile easy to hit.
  - Desktop: B, and the stroke, alpha and material pickers show a little more per screen.
---
Owner 12-09 (first mobile feedback: "the brush icons are too big"), quick win only: constants, no new UI. shell::pickerTile (ShellGeometry.h) replaces the 64 px literals in Pickers.cpp and PanelMasking.cpp. Test shell_picker_tiles_are_compact_on_every_screen; UI script brush_tiles_phone shoots the picker at 1080x2400 and reads the new value picker_tile. A smaller default for the bottom shelf was tried and dropped: it shifts the geometry three UI scripts (tablet, e2e shelf, first load phone) rely on, for about one point of canvas.
