---
fixed: **Fast Big Brushes** (Preferences > Performance, off by default): on a rough or thin model, a stroke whose dabs get
  smaller (a lighter pen, the model's edge) could leave the surface a little off from the same stroke placed dab by dab,
  its dabs tilted. Each group of dabs now measures the surface as finely as its smallest dab needs.
  The shape can still differ from the same stroke with it off, mostly along edges and where strokes pile up: turn it off
  for finishing work.
changed: The performance check no longer suggests **Fast Big Brushes** for models above 5 million triangles. It stays a
  setting to turn on by hand; **Background Preview** is still suggested.
---
