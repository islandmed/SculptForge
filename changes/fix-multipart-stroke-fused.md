---
fixed: **Brushes across two overlapping shells, again** (thanks to wacom on Discord, who found it still happening in 0.16.17): Clay Block, Standard, Inflate, Clay and Clay Slab (Add and Alt) dragged across where two overlapping shells of one Part meet no longer take the hidden inside of the other shell into their plane or move it. The same now holds for big brushes on dense models (the fused strokes of millions of vertices) and on Micro levels, which had no test for it, and for covered vertices whose covering skin lies outside the brush's circle.
testers:
  - Add two overlapping Sphere Parts of different sizes (a ball over a bowl), Merge them, pick Clay Block and drag top to bottom across the crease, once normal and once with Alt. Repeat with Standard, Inflate, Clay and Clay Slab. Each stroke is one even cut or build on both shells, no pinched band and no ridge where they cross.
  - Divide the merged Part to a Micro level and drag a small Clay brush across the crease: the surface stays even there.
  - On a dense Part (a million vertices or more) drag a brush a third of the model wide across the crease: same, and no lag at the start of the stroke.
---
Cause: 0.16.17 dropped covered vertices only when the brush's region held both shells (pieces of the region); a covering skin just
outside the circle read as "unknown" and kept the vertex, regions past 60 000 vertices were skipped, the fused batches (SculptBatch.cpp)
and Micro levels (MicroSculpt.cpp) never had the test at all.
Fix: Sculptor::shellsOf labels the mesh's connected shells once (cached per mesh: one shell, a head or a scan, never tests anything);
with several, a vertex facing the camera under a triangle of another shell leaves the dab, at any region size (dropCoveredFront); the
batch applies it per batch to vertices more than a tenth of a radius under the other skin (which shell is on top at the crease changes
dab by dab inside a batch); Micro dabs drop base triangles with two covered corners (dropCoveredTriangles).
Test: tests/test_multipart_stroke.cpp stack_*: a ball over a bowl, a stroke down the crease, 5 brushes x Add/Sub x orthographic/perspective,
a fused stroke on 1.3M vertices and a Micro level, each against the same stroke on the shells with the hidden halves cut away.
