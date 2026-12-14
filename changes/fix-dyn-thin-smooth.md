---
whats_new: **Thin walls with Dynamic**: stroking a thin, low-detail surface at a high Detail no longer knots it.
tour: none (a bug fix, no slide)
fixed: **Dynamic topology on thin walls** (#244, thanks @cheteron): raising the detail on a thin, low-detail surface (for
  example Smooth at a high Detail) no longer folds the new triangles through each other along the rim. Sharp edges stay
  where they are and flat faces stay flat. A knot already in a model is not removed by this.
testers:
  - A thin, low-detail slab (Extract or Voxel Remesh at low Resolution): turn on Dynamic at high Detail and Smooth across its edges; no knots or spikes, the faces stay flat.
  - A rounded low-detail shape with Dynamic at high Detail: it still rounds out as you stroke.
---
`src/core/Dyntopo.cpp`: no curved midpoint at or beside a sharp edge, only the curve both ends agree on elsewhere, and the
relax step only moves vertices where the surface is all but flat.
