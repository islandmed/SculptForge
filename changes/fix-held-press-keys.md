---
fixed: A stroke begun while the previous one on a heavy mesh was still being worked out now comes out as drawn: a quick pen
  stroke is no longer lost, it keeps its own pressure and the keys held at its press (Alt, Shift, Ctrl), and what was
  drawn while it waited is never thinned.
testers:
  - A heavy mesh (several million triangles), a pen: draw a long stroke, then at once a second short one and lift. The
    second stroke appears, as light or firm as you drew it.
  - The same with Alt held only for the second stroke, then let go at once: it cuts.
---
Held presses: src/app/AsyncStroke.cpp (replayHeldPointer).
