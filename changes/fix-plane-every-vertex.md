---
fixed: Very big brushes on dense meshes take their direction from the whole surface under them, also at the edge of a model.
tour: none (a fix, no slide)
testers:
  - Any OS: a scan or a mesh of 5 million triangles or more, Standard with a very big brush: strokes over the edge of the model, to and fro. The result should be smooth, with no lean to one side, and the brush no slower than before.
---
