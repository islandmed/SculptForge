---
fixed: **Quad Remesh on long thin horns**: a model with long, thin, pointed horns (pulled out with Move) no longer
  sits at about 65-70% for minutes: Quad Remesh 2 does such a part with the legacy method, in seconds, keeping the
  tips (a 20k-triangle sphere with five horns: 2 min -> 6 s; reported by Fenix). The progress bar no longer jumps back when a part is
  tried again: it moves on, and the status line says "(retry N)".
testers:
  - Any OS: a sphere, Move-pull four or five long thin horns, Tool > Geometry > Quad Remesh at the defaults: done in
    seconds, the horn tips kept, the % only goes up.
---
Proxy growth cap in QRemesh2.cpp (kGrowth 3; the measurements are in the code comment). Cancel latency on the uncapped horns
was already under 1 s (worst gap 0.99 s), unchanged.
