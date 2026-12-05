---
whats_new: **Booleans on touching shapes**: a Boolean no longer leaves zero-area triangles where a cutter ends exactly on a ring of vertices, or a peak touches the surface at its vertices.
fixed: **Boolean**: Union, Subtract and Intersect left zero-area triangles when the Parts lined up exactly (a cutter ending on a vertex ring, a peak or raised lettering touching the surface at existing vertices); the touching points are now one point, so the result is clean without a tiny offset. Reported by fnord23.
testers:
  - Any OS: make a Boolean that Subtracts a box whose end face lies exactly in the plane of a ring of the surface's vertices; the cut has no needle-thin triangles.
  - Any OS: Union a cone whose tip rests on a vertex of a cube; the result is one clean surface.
---
Zero-area triangles don't show in wireframe; the invariant test (boolean_invariant_coincident_no_degenerate_triangles) is the check.
