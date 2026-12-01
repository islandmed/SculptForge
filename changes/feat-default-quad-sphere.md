---
whats_new: **Quad start sphere**: new scenes (**File > New Sphere**, the first launch, Library > Sphere) start with an even quad sphere instead of a triangle ball, so strokes no longer spike at its poles. Requested by @SonicBlue555.
added: **Quad start sphere** (#212, @SonicBlue555): the ball every new scene starts with (first launch, File > New Sphere, Library > Sphere, `new_sphere` in the CLI and MCP) is a cube-projected quad sphere, 82 cells per side (40,346 vertices, about as many as the 40,962 of the triangle icosphere it replaces), with a vertex line on the X = 0 mirror seam. `new_sphere subdivisions=N` still makes the triangle icosphere. Closes #212.
testers:
  - Any OS: File > New Sphere, Clay or Draw strokes across the top and bottom of the ball; no spikes. Turn on Dynamic, Voxel Remesh, Quad Remesh, Subdivide and X symmetry on it; all work.
---
Default sphere only; Parts "Sphere" (a small icosphere) is a separate primitive and unchanged. Closes #212.
