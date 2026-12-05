---
whats_new: **Booleans follow you on heavy scenes**: the Boolean preview keeps up with a moved cutter or a stroke on much heavier scenes, many cutters cost little more than one, and on scenes too heavy to follow every move the last result stays while the cutter you drag is drawn over it, so the view never stalls.
highlight: Booleans that keep up with many cutters
changed: **Boolean**: cutters that don't reach each other are cut in one go, and each cut works only where the Parts meet. The preview on a 1M-triangle sculpt with 30 cutters updates in 0.14 s, was 3.2 s; with 10 cutters 0.08 s, was 1.06 s (Apple M1 Pro). Where runs are too slow to follow an edit, the last result stays and the cutter being moved or sculpted is drawn as it is over it (a 5M-triangle scene: the slowest frame while dragging a cutter is 13 ms, was 0.4 s); sculpting the base of such a scene shows the Parts as they are until you let go, as before.
testers:
  - Any OS: a sphere of about 1M triangles (Subdivide), 10 small cubes and spheres half sunk into it set to Subtract: drag one with the Gizmo; the cut follows the drag.
  - Any OS: the same on a 5M-triangle base with 30 cutters: dragging a cutter stays smooth, the result updates when you let go.
  - Any OS: Make Boolean Mesh on the 30 cutters: the result matches the preview, Mesh Check finds no problems.
---
Bench: tests/tools/boolean_bench.cpp (preview per change, Make, peak RSS) and bench/boolean/drag_script.py (UI test: slowest
frame during a cutter drag and a stroke). Numbers in the worktree REPORT.md (session file) and the READY message.
