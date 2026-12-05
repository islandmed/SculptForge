---
changed: **Boolean**: Make Boolean Mesh and the preview are about twice as fast where shapes touch or lie flush (plates on a face, cutters ending on a face): touching points are classified in one run, and the clean-up of needle-thin triangles works only around them. A scene of a box with 30 flush plates, pipes, holes and slots: Make Boolean Mesh 353 ms, was 629 ms (measured on an Apple M1 Pro).
---
Bench: tests/tools/boolean_bench.cpp (sf_boolean_bench, also on feat/boolean-best), kitbash scene, base 50k triangles, median of 5,
under bench.lock, vs v0.15.5: kitbash 10 Make 84 vs 170 ms, preview 85 vs 174; kitbash 30 Make 353 vs 629, preview 290 vs 628.
Sculpt rows (1M base, 10 cutters) unchanged. Kitbash 30 vs main before this change: 58716 vs 58796 triangles, 348 vs 447 under 1 degree (the snapped run now stands where the plain one tied).
