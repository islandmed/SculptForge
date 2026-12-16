---
whats_new: **Smooth** takes down a narrow fold or crease on a dense model, also where the surface there is made of much finer triangles than the rest.
fixed: **Smooth** left a deep, narrow fold (a skin crease, a slot) as it was on a very dense model when the fold lay in a band of much finer triangles, while the same fold on a smaller piece of the model smoothed. The fold now comes down over a few strokes. On a very deep fold a hairline or a few specks can remain along the old line; another stroke softens the hairline.
tour: none (a fix, no slide changes)
testers:
  - Any OS: on a very dense model with a deep narrow fold in a band of finer triangles (Dynamic topology on a few strokes of it makes one), Smooth along the fold at high Intensity: the fold comes down in a few strokes (a faint hairline may remain on a very deep one).
  - Any OS: Smooth over an ordinary dense model, a head or a scan, with Dynamic topology off; it should feel and look as it did before.
---
Cause in core/Sculpt.cpp smoothWorld (the grid step for dense meshes): the walls of a fold narrower than the grid's cell share cells and their normals cancel, so no cell faced those vertices and they did not move at all. They now take the mesh's own step, repeated until it reaches the grid's scale (at most 48 times, over those few vertices only), on solid Parts; thin Parts as before.
