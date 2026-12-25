---
tour: none (a bug fix; no slide)
fixed: A stroke no longer gets lost when you switch on Polygon mode, Move, Edges or Quad Remesh Guides while a heavy model is still working on the stroke before it.
testers:
  - Any OS, a heavy model (several million points): draw two strokes quickly, press the Polygon mode button at once. Both strokes are there.
---
A press that waits behind a stroke now keeps the mode it was drawn in, as it already keeps its brush and view.
