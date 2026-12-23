---
whats_new: **Smooth** in the Deform panel smooths noise off a decimated model, and no longer damages its flat areas and sharp rims.
tour: none (a fix)
fixed: **Deform > Smooth** (and `deform_smooth`) on a model with long thin triangles, as Decimate leaves them on flat areas: each vertex was
  pulled toward far neighbours as hard as toward near ones, so the lightest Smooth moved the rim of an 80 mm print's
  base by up to 1 mm. Vertices inside a flat area now stay where they are. Models with quads smooth as before.
fixed: **Deform > Smooth** took far too little fine noise off a decimated model, also at 100: its uneven triangles are now evened out
  along the surface while it smooths, so the bumps go.
testers:
---
