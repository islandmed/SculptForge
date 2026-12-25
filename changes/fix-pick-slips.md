---
tour: none (a fix, no slide)
fixed: The brush, picking and everything else that looks along a ray could **slip through the surface** between two faces and land on what lies behind: most often near the edges of a dense model seen from far away, where a dab could land on the far side. Such a ray is now worked out more exactly where it is close, so it no longer slips through between two faces. Baking and the surface tools use the same cure.
testers: A dense scan or a sculpt of many millions of triangles, zoomed out: draw strokes over the surface near its outline, with the cursor on the model, with and without Symmetry. No dab slips between two faces to the far side; right at the outline of a dense scan one can very rarely still land a little behind, that is known.
---
