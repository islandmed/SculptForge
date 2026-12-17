---
whats_new: **A line that says how to sculpt, turn, zoom, move and undo** along the bottom of the view on a new install, in the words of your input (mouse, Blender or Maya keys, fingers); it goes away once you have turned and zoomed.
highlight: A hint line for your first minutes
tour: none (a hint, no slide)
added: **First-moves hint**: a new install shows one line along the bottom of the 3D view, "Sculpt: drag on the model. Turn: right-drag. Zoom: wheel. Move: Alt+drag. Undo: Ctrl+Z.", in the words of the input in use (Blender and Maya keys, fingers). It waits for the welcome and the first-run notes, hides while a stroke is in hand, and goes away for good once you have turned and zoomed the view by hand. Edit > Preferences > Hints lists it ("How to turn, zoom and undo") and brings it back. In all 10 languages. The welcome now offers **Start from a head** and **More starter meshes** right under the lesson and the quick tour, above the look and the keys, so it no longer sits below the fold on an iPad.
testers:
  - Fresh settings folder: close the welcome and the machine note; the line is at the bottom of the view. Right-drag, then wheel: it is gone and stays gone after a restart.
  - Edit > Preferences > Hints > How to turn, zoom and undo: ticking it shows the line again.
  - iPad: the line names fingers (pinch, two fingers) and the Undo button.
---
The flow test first_five.sfui (+ first_five_ipad.sfui) walks a stranger from the first screen to a first stroke, undo, turn, zoom, save and export;
tools/ci/first_five_budget.py (ctest first_five_budget) fails when its steps before the first stroke, in all, or its script seconds grow.
