---
whats_new: **View Figure** can be the head, a built-in skull, or your own model: **Draw > Camera > View Figure** picks it, **Use active Part** or **Choose OBJ...** sets your own.
highlight: Pick the View Figure: head, skull or your own model
added: **View Figure choices** (Draw > Camera > View Figure): the small figure in the corner is the head (as before, the default), a skull
  built into SculptForge, or a model of yours, the active Part or an .obj file (**Use active Part**, **Choose OBJ...**), decimated to
  at most 4000 triangles and fitted to the corner (the Part itself is not touched). The choice is saved in the preferences; a model is kept
  as a small .obj in the user folder.
testers:
  - Any OS: Draw > Camera > View Figure on, then Skull; turn the view; the skull turns with it and a click on it snaps to the nearest side.
  - Any OS: sculpt or open a dense model, Use active Part; the corner shows a small copy, the Part is unchanged. Restart; it is still there.
  - Any OS: Choose OBJ... and pick a model; Head goes back to the default.
---
Reviewer notes: core/ViewFigure.{h,cpp} (skull formula, clustering pre-pass over 200k triangles, then decimate to 4000, fit to radius),
App::viewFigureMesh and friends in App.cpp, the five view.figure_* actions in Input.cpp, the tray rows in Palettes.cpp.
