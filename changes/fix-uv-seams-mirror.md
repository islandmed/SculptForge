---
fixed: **UV seams** marked in the UV Editor are kept by **Make Symmetric** and **Mirror** (they vanished, or landed on the wrong edges). Seams on the kept side stay, the other side gets their mirror image, and a seam on the centre line stays. Edge creases and pinned corners ride along too. Reported by tpqz.draw.
testers:
  - Any OS: UV Editor (Alt+U) > Seam Tool, mark a few seams on a low-poly sphere (also across the centre line), then Tool > Geometry > Symmetry > Make Symmetric X: the red seams stay on the model, mirrored onto the other side; Mirror keeps them as well.
---
Seams, pins and creases are per-corner flags: the Make Symmetric rebuild dropped them and Mirror left them on the old edges.
