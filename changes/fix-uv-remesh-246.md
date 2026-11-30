---
whats_new: **Quad Remesh keeps the UV map**: the UV map and its islands come back on the remeshed Part (and to Blender), no island bleeds into the next, and the seams stay where they were.
fixed: Quad Remesh dropped the Part's UV map, so Blender's active UV map was missing after a round trip (a material that used it turned pink); the UV map is now carried by island (a new face reads only its own island, no distortion at the borders) and the status line says what was kept. The Blender add-on's **Carry seams and UV maps** now transfers seams along the old ones instead of multiplying them (15 became 184 on a rounded cube), keeps every UV map's name and the active and render map, reads each new face's UVs from its own island (welded by distance, so corners beside a seam stay joined instead of falling into small islands), and names any UV map it had to reset or could not carry (#246). Reported by @maxyui77.
testers:
  - Blender with the SculptForge add-on, Carry seams and UV maps on: a rounded cube with two UV maps and a few seams, send, Quad Remesh (5000 quads, symmetry on), receive; both maps are there under their names, the active one still shows the texture, the seams run along the old ones and the UV Editor shows no stretch at the island borders.
  - Same with Carry seams and UV maps off: the status line names the UV map that was reset; the active map still comes back.
---
Add-on code (CODEOWNERS: Bridge). Core: src/core/UvTransfer.cpp, wired into qremesh and the Quad Remesh panel.
