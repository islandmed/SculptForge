---
fixed: Fill Holes found no holes ("the Part has no holes") on a torn shell with triangles wound the other way here and there, such as a face made from an image: those triangles broke every border loop. It now follows the open edges whichever way their triangles run and closes every loop. Open edges it can't loop (edges of more than two triangles) are counted in the status line instead of "no holes" (Reported by Fenix).
---
A test builds a shredded shell with a sixth of its triangles flipped; it found 1 of 31 holes before.
