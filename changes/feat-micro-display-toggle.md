---
whats_new: **Micro** button (right shelf, next to Wire, Mask and Paint): hide the micro detail to see the surface under it, then show it again.
added: **Micro display toggle**: a **Micro** button in the right shelf (shown while the active Part has a micro level) draws
  the surface under the micro level instead of the micro detail, and back. The level is kept; strokes on a micro level wait
  while it is hidden, with a note in the status line. On by default; not saved with the project.
testers:
  - Add a micro level (Tool > Geometry > Add Micro), click Micro in the right shelf: the surface loses the micro detail; click again: it is back.
  - With Micro off, try a stroke: the status line says the detail is hidden and nothing changes. Turn it on and sculpt as before.
---
Frame time: the hidden view draws the base surface like any plain Part; the shown view is the unchanged micro renderer.
