---
fixed: Sculpting beside a mask on a heavy model no longer shows teeth and dark steps along the mask's edge while you draw.
---
- render/PictureSurface: where strokes have pulled a cell of the held picture apart at a mask's edge, its colours are mixed along the cell and lit once, by the slope the cell has now (a program of its own, `PULLED`, used only where something is masked).
- A point beside a hard mask edge no longer takes its slope from a neighbour beyond the edge.
- That program is made at rest once a model has a mask, after the ones every stroke needs: no first press waits for it, and until it is there a masked stroke is drawn as before.
