---
fixed: |
  **Auto UV keeps quads whole**: an island border could run along the diagonal of a quad, so after Auto UV some quads (about 1 in 200 on a sphere) were written as two triangles by OBJ, FBX and the Blender link, and showed as faint diagonal streaks in the wireframe. Both halves of every quad now stay in one island, so every quad keeps one UV per corner and exports as a quad; the island count and the packing are the same as before (Refs #256, reported by @infinder).
testers:
  - Windows: add a quad sphere (Parts > Add quad sphere), Auto UV, Save OBJ and open it in Blender: every face is a quad (Statistics shows no triangles).
---
Tests: tests/test_auto_uv_quads.cpp (quad sphere with 40,344 quads: 218 were cut, all kept now, 29 islands as before, UV coverage 0.542 -> 0.556; lumpy sphere, cube, torus; Auto Seams on a selection; meshes without quads unchanged).
