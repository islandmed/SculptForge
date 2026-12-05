---
whats_new: **Sculpt the base of a heavy Boolean scene and keep the cuts in view**: on scenes too heavy for the Boolean preview to follow every stroke, sculpting the base now moves the result you see, cuts and all, instead of switching back to the bare Parts, and the new result comes in without a pause when you let go.
highlight: Sculpt under your cuts
changed: **Boolean**: sculpting the base of a scene whose preview can't follow every stroke sculpts the shown result directly (the cuts stay in view; the exact result comes when you let go), where it showed the bare Parts until the release. A new result on a 5M-triangle scene comes in with a frame of about 0.1 s, was 0.4 to 0.5 s (Apple M1 Pro): meshes over 2M triangles build the levels drawn while the view moves on another thread.
testers:
  - Any OS: a sphere of about 5M triangles (Subdivide twice from 1M), 10 small cubes half sunk into it set to Subtract, Preview on: select the sphere and sculpt across it; the cuts stay in view and the stroke shows as you go; let go and the result catches up.
  - Any OS: the same scene: drag a cutter with the Gizmo and let go; no long pause when the new result appears; orbit a second later: as smooth as before.
  - Any OS: open or subdivide a large sculpt (over 2M triangles) then orbit: as smooth as before (the first half second after it appears draws it in full).
---
Bench: bench/boolean/drag_script.py (UI test: slowest frame while a cutter is dragged, during a held stroke on the base
and through each release; boolean_preview_raw / _synced say what the view showed).
