---
whats_new: **Carry seams and UV maps** (Blender add-on): keep an object's seams and other UV maps when SculptForge remeshes it.
added: **Carry seams and UV maps** in the Blender add-on (SculptForge tab and add-on preferences, off by default; add-on 1.1.0): when a topology change rebuilds the Blender mesh (Add Level, remesh, Quad Remesh, Subdivide), the seams and the UV maps other than the active one are copied onto the new faces from the closest point of the old surface instead of being reset. Transferred UVs can stretch or split across new edges, and seams follow the new edges only roughly; off, the mesh is rebuilt exactly as before.
testers:
  - Blender 4.2 or newer: put seams and a second UV map on a cube, send it, remesh it in SculptForge, receive. Off (default): they are reset as before. On (SculptForge tab > Carry seams and UV maps): the second map and the seams are there on the new faces; look at them in the UV Editor.
---
Add-on only (no app change); the in-Blender test covers a cube and a 32k-face sphere.
