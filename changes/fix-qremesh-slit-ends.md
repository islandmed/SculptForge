---
whats_new: **Quad Remesh keeps a whole slit seam**: a seam that ends inside a UV island now comes through from end to end, with no stray edges, in the remeshed Part and in Blender (add-on 1.2.1).
fixed: Quad Remesh kept only the middle of a seam that ends inside a UV island (a 3-edge seam down the side of a rounded cube: about 40% of
  its length, both ends missing, plus a short stray branch, and the second UV map distorted beside it). The new faces near a slit read only
  their own side of it, and a corner beyond the slit is held on its lip, so the seam now covers the whole slit, with no branches, and every
  UV map follows (#246). The Blender add-on is version 1.2.1. Reported by @maxyui77.
testers:
  - Any OS, Blender with the add-on 1.2.1: a rounded cube with a seam of 3 edges down one side (both ends free), Carry seams and UV maps on, Quad Remesh 2 at 5,000 faces; the seam runs the whole way down with no side branch.
---
Follow-up to fix-qremesh-short-seam (0.15.1): its reach rule was in units of the old triangle's size, so on big old triangles a corner near
either end of a slit read the far lip; and a lone corner reading the other lip left a one-edge stub. Now: no path cost, a corner skips a
candidate when the way to it crosses one of the slit's edges from the face's own triangle. Same rule in the add-on.
