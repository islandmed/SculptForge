---
fixed: Quad Remesh at high Targets with Symmetry no longer refuses with a torn result.
---
`refineLongEdges` limit 4M -> 4M-16M triangles a piece at 500 B of free memory each, refusal says so when memory set the limit (`qr::refineLimit`; a skipped pass starved the lattice).
