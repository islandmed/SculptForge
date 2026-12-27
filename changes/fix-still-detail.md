---
fixed: **Big models at rest**: a very dense model could stay on its softer preview after the view came to rest, on
  graphics cards fast enough to draw all of it. The app now draws one full frame and decides by its measured time.
testers:
  - Any OS, a model over 20M triangles: open it, turn the view, let go. Within about a second the finest detail is there.
    On a slow graphics card one short hitch, then "Preview detail" in the info line as before.
---
The estimate divided a whole frame's time, fixed costs included, by a coarse level's few triangles (Clusters.h: fullTryWanted).
