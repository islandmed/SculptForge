---
whats_new: **Fuse Overlapping Pieces** (**Tool > Remesh > Quad Remesh**): pieces that cross or sit inside one another
  become one closed surface before the quads are made, so a kitbash gets clean quads in one click, with no faces left inside.
highlight: Quad Remesh fuses a kitbash in one click
added: **Fuse Overlapping Pieces** (Tool > Remesh > Quad Remesh, `qremesh fuse_overlapping=true`): pieces that cross or
  sit inside one another first become one closed surface (their exact boolean union, so the seams stay crisp edges
  with a loop along them; voxels for a piece that isn't closed), then Quad Remesh lays its quads over it, so a kitbash comes out as one clean quad shell with no faces inside. Pieces that
  touch nothing stay separate and are remeshed as before. Off by default.
testers:
  - Any OS: two spheres pushed halfway into each other plus a cube through them, merged into one Part (Part > Merge Down);
    Quad Remesh with Fuse Overlapping Pieces on. Good: one closed quad shell, Wire shows no faces inside (cut it open or
    use X-ray), the status line says "fused 3 overlapping pieces".
  - Any OS: a head with separate eyeballs in the sockets: the eyes stay their own pieces.
---
Reuses the Part boolean union (voxel fallback) on just the overlapping pieces, then the normal Quad Remesh; folds and slivers left in corners narrower than a quad are relaxed open (vertices on the fused surface's hard edges held).
