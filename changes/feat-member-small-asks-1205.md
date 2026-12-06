---
whats_new: **Reset to default**: right-click any slider or drag number and choose **Reset to default** to put it back to its standard value (Size, Intensity, Falloff, the preferences and most panel settings).
whats_new: **Mask the inserted piece**: **Append > Insert on the model > Mask the inserted piece** masks what you insert (and its mirrored copy), so you can sculpt around it without touching it.
whats_new: **Visible surface only for mask shapes**: **Tool > Masking** has **Visible surface only** for Lasso, Rectangle and Circle Mask. Kept between sessions; the cursor's tag says whether it is on.
whats_new: **Export button**: the Tool panel has **Export** beside Open, Save and Import, with the export formats in a list.
whats_new: **Undo for leaving a tray**: taking a palette out of its tray shows a note with **Undo** that puts it back where it was.
highlight: Right-click any slider: Reset to default
added: **Reset to default** (right-click any slider or drag number, Classic and SculptForge layouts): the menu puts the control back to its standard value, the one the setting has when the app starts. Controls with no single standard value (a Part's own setting) have no menu. (Requested by _wacom)
added: **Mask the inserted piece** (Append > Insert on the model): the inserted piece, and its mirrored copy with symmetry on, arrives masked. A saved preference, off at first; the `insert_primitive` and `insert_mesh` commands take `mask=true`. (Requested by kammcorder)
added: **Visible surface only for Lasso, Rectangle and Circle Mask** (Tool > Masking): the shape skips the surface the model covers along the view, as the Mask Pen does. Off at first, so a shape still goes through the whole model; kept between sessions, and the cross under the cursor while Ctrl is held says "Visible surface only" when it is on ("Through the model" for a moment when it is off). The brush's own Visible surface only (Sculpt > Brush) no longer decides it; a saved preference that had it on keeps the shapes on. (Requested by _wacom)
added: **Export button** in the Tool panel, beside Open, Save and Import: a list of the export formats (OBJ, STL, GLB, LOD chain, USD, FBX, FBX for Unreal), each asking where to save. (Requested by Fenix)
added: **Undo note for taking a palette out of its tray**: the click on the tray icon shows "Material left the tray" with an Undo button at the bottom of the 3D view; Undo puts the palette back in the same place. (Requested by Fenix)
member_request: true
testers:
  - Any OS: right-click the Size slider after changing it: Reset to default puts it back to 60; the same on Intensity (50), Falloff (0) and a few settings in the panels; in both layouts.
  - Any OS: Append > Insert on the model > Mask the inserted piece, then drag a cylinder onto a sphere: the piece shows masked; brushes leave it alone; Tool > Masking > Clear removes the mask. Restart: the choice is kept.
  - Any OS: Tool > Masking > Lasso Mask > Visible surface only on; Ctrl-drag a lasso around the whole model: only the side facing you is masked. Hold Ctrl over the model: the tag says Visible surface only.
  - Any OS: Tool panel > Export: pick GLB, a file dialog opens; Esc closes the list.
  - Any OS: put the Brush palette in the right tray, then click its tray icon again: the note appears at the bottom of the view; Undo puts it back.
---
Five small member asks on one branch. Reset to default works through a hook in the patched ImGui slider and drag box (cmake/Dependencies.cmake): a
control's default is the value its App member had at the start of init (the in-class initialisers), or a default given just before it
(ui::DefaultNextOf), so a table of defaults can't go stale. Controls without either have no menu.
