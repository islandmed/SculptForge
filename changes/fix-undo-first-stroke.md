---
fixed: Undo pressed while a model's first stroke was still being worked out was ignored (Ctrl+Z, the Undo button, a
  two-finger tap). It now waits for the stroke and takes it back.
testers:
  - A heavy mesh (several million triangles), just opened: draw one long stroke and press Ctrl+Z at once. The stroke
    goes away as soon as it has been drawn.
---
