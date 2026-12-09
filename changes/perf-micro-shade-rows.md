---
changed: Sculpting on a Micro level shades the changed patches faster (the lighting grid each stroke frame recomputes); the picture is unchanged.
testers:
  - Any OS: Divide to a Micro level, sculpt with a big Clay brush and orbit; lighting on the stroked patches looks as it did, with no seams or flicker at patch borders.
---
Micro shading (core/Micro.cpp GridWork): the per-patch grid positions, face normals, normal sums, neighbour sums and the packed shade values run over rows of points in loops the compiler vectorizes (free functions with restrict parameters; the same float operations in the same order, so the bytes are the old ones; -fno-math-errno -fno-trapping-math for that file only). Tests: micro_shading_rows_match_scalar_reference (a scalar copy of the old algorithm, bit for bit, masked, full and stroke paths); sf_micro_shade_bench prints ns per point and a hash of the output.
