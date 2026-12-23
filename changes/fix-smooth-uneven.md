---
whats_new: A light **Smooth** in the Deform panel no longer damages flat areas and sharp rims of a decimated model.
tour: none (a fix)
fixed: **Deform > Smooth** (and `deform_smooth`) on a model with long thin triangles, as Decimate leaves them on flat areas: each vertex was
  pulled toward far neighbours as hard as toward near ones, so the lightest Smooth moved the rim of an 80 mm print's
  base by up to 1 mm. Vertices inside a flat area now stay where they are. A full Smooth (100) still softens and roughens
  a sharp rim, less than before. Models with quads smooth as before.
testers:
---
