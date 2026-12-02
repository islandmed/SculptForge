---
whats_new: **Forge Spheres**: a **Child size** slider (Tool > Forge Spheres) sets how big a new sphere is, and **Drag places child** shows faint in-between spheres along the link as you place it.
added: **Forge Spheres** **Child size** (Tool > Forge Spheres, 0.10 to 1.50 of the parent's radius, 0.50 as before) sets the
  size of a sphere added by a Draw click or by Drag places child; while Drag places child (or Ctrl+drag) places a
  sphere, faint circles along its link show the in-between spheres, their sizes blending from the parent's to the new
  one's.
testers:
  - Tool > Forge Spheres > New Forge Sphere, Draw: set Child size 0.25, click the sphere; the new sphere is a quarter of its size.
  - With Symmetry X on, Child size 1.0, click the sphere's rim: a mirrored pair, not one sphere on the centre line.
  - Turn on Drag places child and drag out from a sphere: three faint circles sit along the link, growing or shrinking evenly toward the new sphere.
---
Follow-up to Forge Spheres in one mode (0.12.1, #167): that already moves, resizes and adds in Draw without
switching modes; this adds the child size and the link preview.
