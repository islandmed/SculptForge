---
whats_new: **Orbiting a big model** no longer flickers: on a fast graphics card it stays in full detail while you turn the view, and where it does show its lighter view, the insides and undersides shade the same as at rest.
fixed: Dark patches/specks while orbiting after a Quad Remesh: the view's triangle budget was the smaller of the brush tier's (2M on the
  Laptop profile, 1M while the view moved) and the one measured for the graphics card, so a 2.8M-triangle Part on a fast card drew its
  coarse view on every orbit and full detail at rest. The view now uses the measured budget (Preferences > Performance, View budget),
  still lowered when frames get slow. And in the coarse view, back faces (a sheet's underside, inside a sleeve or visor) were lit
  while the view moved and dark at rest; they now shade as at full detail (reported by rand_gogh on Discord).
testers:
  - A fast graphics card (Preferences > Performance shows a View budget well above the Part's triangles): a 2-3M triangle Part, orbit slowly; it keeps its full detail while it moves, no switch to a faceted look when you stop.
  - Any machine, an open model (a sheet, or a figure with sleeves or a visor) over the View budget: orbit to see its underside or inside; the shading while moving matches the shading when you stop.
---
Reviewers: the budget rule is render/Clusters.cpp viewTriangleBudget (test view_budget_is_the_measured_one_not_the_brush_tier, sized to
the member's Preferences screenshot: RTX 2070 8 GB, 2,062M triangles/s, Laptop profile -> was 2M/1M, now 17.2M/8.6M); safe mode
(software renderer) keeps the smaller one. The shading is the mesh shader's back-face rule (uTwoSided 0 turns a back face's normal only
where it points away from the viewer; flat shading no longer turns it away). UI test view_budget_fast_gpu: the member's profile, a 2.9M
open sheet, full detail while orbiting; the underside's coarse and full luma within 12 (old shader: 178 vs 84).
The 0.16.14 change (coarsePickLevel) stays.
