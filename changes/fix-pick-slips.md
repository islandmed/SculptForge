---
tour: none (a fix, no slide)
fixed: The brush, picking and everything else that looks along a ray could **slip through the surface** between two faces and land on what lies behind: most often at the outline of a dense model seen from far away, where a dab then jumped. Such a ray is now worked out more exactly where it is close, so it always meets the surface that is there. Baking and the surface tools use the same cure.
testers: A dense scan or a sculpt of many millions of triangles, zoomed out: draw strokes right along the outline, with and without Symmetry. No dab jumps to another place behind the edge.
---
