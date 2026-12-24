---
fixed: Big brush strokes over an edge, or a second time over the same spot, keep their shape on dense models.
tour: none (a fix, no slide)
testers:
  - Any OS: a scan or a mesh of 5 million triangles or more, Standard with a very big brush: strokes over the edge of the model, to and fro and a second time over the same spot. The result should be smooth, with no lean to one side and no noticeably slower brush.
---
