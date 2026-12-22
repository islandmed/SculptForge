---
fixed: **Quad Remesh** with Symmetry at a high Target (a 2.8M-triangle sculpt to 1.4M quads) no longer leaves holes or slits
  across the middle: where the layout missed the symmetry plane, the half's edge bit into the surface and the mirror
  image left a gap. Those bites are now closed with quads at any size, in Quad Remesh 2 and the Legacy method; Legacy
  also no longer caps a whole half across the middle (an open neck at a fine Target). A model with openings of its own
  keeps those, and any other hole a remesh leaves is capped. Reported by rand_gogh on Discord.
testers:
  - A sculpt of 2M+ triangles with an opening (a head open at the neck) and Symmetry on: Tool > Remesh > Quad Remesh at
    the 100% Target. No hole or slit down the middle; the neck stays open; Tool > Geometry > Find Problems shows only
    the neck's hole.
  - Same at the 50% Target and without Symmetry: the same holes as the model before, no new ones.
---
Repro: tests/tools/remesh_bench (starter:human-head at ~2.2M triangles, --symmetry x, --target 850000): Quad Remesh 2's
result is not manifold, so the piece goes to Legacy, which left 7 slits (848 open edges) across the crown. After: 0 new
open edges, the neck's 672 kept. Tests in tests/test_qremesh2_closed_input.cpp (open inputs keep only their openings;
bites of 3 and 400 points closed; a hole torn into an open result is capped).
