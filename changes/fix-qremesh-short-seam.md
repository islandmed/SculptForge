---
whats_new: **Short seams survive Quad Remesh**: a seam that ends inside an island (a few edges joined to a longer seam) now comes through, with the UVs split along it.
fixed: Quad Remesh lost a short seam that ends inside a UV island (3 edges on the side of a rounded cube, joined to the seam round the top): the surface goes on round its tip, so the island stayed one and the new faces on both sides of it read the same lip. The remeshed Part (and Blender's **Carry seams and UV maps**, per UV map) now reads each new face from its own side of the slit, so a row of new edges is a seam and the UVs are split across it; faces over the slit no longer take UVs from both sides (#246). The Blender add-on is version 1.2.0. Reported by @maxyui77.
testers:
  - Blender with the SculptForge add-on, Carry seams and UV maps on: a rounded cube with two UV maps, a long seam round the top and a 3-edge vertical seam hanging from it; send, Quad Remesh (5000 quads, size variation 0.5, keep hard edges, symmetry on), receive; the short seam is a seam row on the new mesh, and the UV Editor shows both maps split along it with no stretched faces beside it.
  - Edit > Preferences > Get Extensions: SculptForge Bridge says 1.2.0.
---
Add-on code (CODEOWNERS: Bridge): addons/blender/sculptforge_bridge/exchange.py. Core: src/core/UvTransfer.cpp.
