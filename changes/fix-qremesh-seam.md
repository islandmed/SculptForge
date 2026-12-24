---
fixed: Quad Remesh at high Targets with Symmetry no longer refuses with a torn result.
---
`refineLongEdges` limit 4M -> up to 16M triangles a piece by the free memory (`qr::refineLimit`; a skipped pass starved the lattice).
