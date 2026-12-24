---
changed: The first dab after opening a very dense model (tens of millions of triangles) waits less: what it has to work out once per model now uses every CPU core.
---
connectedShells (core/SculptBatch.cpp): Sculptor::shellsOf's union-find on the pool, same ids and count as the one-thread walk.
