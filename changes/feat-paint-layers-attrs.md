---
whats_new: **Paint layers in GLB, USD and PLY**: each layer goes out as its own colour attribute, beside the flattened colour, and comes back on import.
highlight: Paint layers as colour attributes
tour: none (an export/import format detail, no slide covers files)
added: **Paint layers as colour attributes** (File > Export GLB / USD, `export_ply`): Base and every paint layer are written as their own
  colour attribute (GLB `_PAINT_BASE`, `_PAINT_1_<NAME>`...; USD `sculptforge_paint*` vertex primvars; PLY `paint<k>_*` float columns)
  with the layer's coverage, name, opacity, blend mode, visibility and lock, next to the flattened colour (`COLOR_0`, `displayColor`,
  `red/green/blue`). Importing such a file brings the paint layers back.
testers:
  - Any OS: add two paint layers (one Multiply, one hidden), paint on each, File > Export GLB; import it again: the layers have the same names, blend modes and colours.
  - Blender: import the GLB; the layers show as `_PAINT_*` colour attributes on the mesh.
---
Guide: vertex-paint.md ("Paint layers in exported files"), exporting.md.
