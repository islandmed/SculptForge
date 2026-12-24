---
fixed: **Fast Big Brushes** (Preferences > Performance, off by default): on a rough or thin model, a stroke whose dabs get
  smaller (a lighter pen, the model's edge) could leave the surface a little off from the same stroke placed dab by dab,
  its dabs tilted. Each group of dabs now measures the surface as finely as its smallest dab needs.
changed: The performance check no longer suggests **Fast Big Brushes** for models above 5 million triangles. It stays a
  setting to turn on by hand; **Background Preview** is still suggested.
testers:
  - A scan or other rough model of 10 million triangles or more, Preferences > Performance > Fast Big Brushes on, Standard
    or Clay at a large size with a pen: press hard, then lighter along the stroke, and run off the model's edge. The
    stroke looks the same as with the setting off: no tilted steps, no dents near the edge.
---
