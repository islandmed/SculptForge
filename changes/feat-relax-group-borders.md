---
whats_new: **Smooth group borders**: one click in **Tool > Face Groups** (and **Tool > Reshape**) relaxes every face group border into a clean curve. Set **Strength** and **Iterations**; the border points slide along the surface, so the shape and size stay. The mask, hidden faces and mirror axes are respected, and it is one undo step.
tour: none (a button with two sliders in two existing panels, no slide)
added: **Smooth group borders** (Tool > Face Groups and Tool > Reshape; command `smooth_group_borders`, also in the command palette): relaxes all face group borders at once, the brush's Smooth face group borders only step applied to every border. Strength (1-100) and Iterations (1-100); border points slide along the surface and are snapped back onto it, so the mesh doesn't shrink. Points where three groups meet, inner points and open edges stay; the mask holds partly, hidden faces stay, points on an X, Y or Z mirror plane stay on it. One undo step. Requested by tysoares on Discord.
queue: 1583628520662376720
testers:
  - Any OS: Tool > Face Groups > By normals (angle 20) on a sphere or any model, or paint a mask and press From mask; then Smooth group borders: the jagged borders become smooth curves, the model keeps its shape.
  - Try Strength 20 with Iterations 40 (gentle) against Strength 100 with Iterations 3; Ctrl+Z puts it back in one step.
  - Mask part of the model: the masked borders stay. Turn on X symmetry: the two sides stay mirror images.
  - A model with no face groups: a hint under the sliders says "Needs face groups"; click the button anyway and nothing changes, the status line says the Part has no face groups.
---
For reviewers: core/Deform.cpp smoothGroupBordersPositions. Movers are the vertices with exactly two border neighbours
(groupBorderNeighbours, the brush's rule, found once: the border topology doesn't change while points slide). Each pass is
Jacobi: half-way (at 100%) to the midpoint of the two neighbours, minus the normal part, then closest point on the surface as it
was (TriangleBVH) so curved borders don't cut across. Cost is the border vertices plus one BVH build, not the mesh.
