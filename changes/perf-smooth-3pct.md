---
changed: **The first touch of a stroke on a dense mesh** no longer waits for a pass over the whole model: since 0.16.19 every
  brush first worked out the model's separate shells, a hitch that grew with the triangle count. It is now done only when
  something hidden lies under the brush, and several times faster then. Strokes come out exactly the same.
testers:
  - Any OS: open or make a model of 5M triangles or more, pick Smooth and make one short stroke. Good: the surface follows from the
    first touch, with no short stop at the start.
---
Smooth was 3-5% slower than 0.16.17 on the 163k-vertex nightly (Windows and Linux): the shell map (Sculptor::shellsOf) of the multipart stroke plane.
