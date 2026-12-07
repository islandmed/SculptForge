---
fixed: **Append > Cone** no longer shows a dark, flipped-looking patch at the tip: half of the triangles around the tip were facing inward, so the tip's shading pointed sideways. They now face out like the rest of the side, with Quad caps on or off and at any segment or ring count (#259). Reported by @B15CU14.
testers:
  - Any OS: Append > Cone with the default settings, then Low-poly: the shading around the tip is smooth, no dark patch, from every side.
  - Any OS: Cone with Top radius 0 and then 0.2, Rings 1 and 24, Quad caps on and off: no dark or inside-out areas.
---
