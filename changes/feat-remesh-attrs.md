---
whats_new: **Quad Remesh** keeps edge creases, its bar moves all the way through, and it says so first when a Part needs more memory than the computer has.
fixed: **Quad Remesh** carries edge creases onto the new quads wherever an edge runs along them (they were dropped).
changed: **Quad Remesh** on dense sculpts: the bar keeps moving through the long middle step and the texture and UV
  carry, and Cancel answers in those too. Before the run it checks the free memory: it asks when it is short, and
  refuses with advice when the Part is more than the computer can hold.
testers:
  - Crease some edges of a cube (Edges > Crease), Quad Remesh with Keep Hard Edges, then Add Level: the same edges stay sharp.
  - A sculpt of 2M+ triangles, Quad Remesh at 800k: the bar never sits still for long; Cancel answers within about a second.
---
