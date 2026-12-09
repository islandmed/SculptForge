---
whats_new: **Displacement maps**: **Tool > Reshape > Apply Displacement Map...** moves a Part along its normals by a height map read through its UVs (PNG, EXR or TIFF, up to 16K or 32K a side, UDIM sets too), and brush alphas can now be big images.
highlight: Displacement maps up to 16K and 32K
tour: texturing
added: **Apply Displacement Map** (Tool > Reshape, `displace_map`): the active Part moves along its normals by (texel - midlevel) x strength from a height map sampled through its UVs, as one undo step. 8- and 16-bit PNG, half and float EXR, and TIFF (uncompressed, LZW, Deflate or PackBits; strips or tiles; 8, 16 and 32 bit; BigTIFF); UDIM sets with one map per tile (`<UDIM>` or a tile number in the name); the mask holds and hidden faces stay; a vertex on a UV seam takes the mean of its corners. A mesh with too few triangles for the map is warned about with the number it needs, and a Subdivide first button.
added: **16K and 32K images**: maps are read at their own bit depth in tiles with no full float copy (16K, 16-bit: 512 MB), and one that doesn't fit the free memory is refused with the size it needs. Sculpt > Alpha > Load image now takes images up to 32768 px a side (they were scaled to 2048): the brush samples the full image while the picker and the GPU use a smaller copy. TIFF alphas load too.
testers:
  - Unwrap a subdivided sphere, Tool > Reshape > Apply Displacement Map..., pick a 16-bit grey PNG; strength 0.3: the sphere takes the relief, one undo step takes it back. Try midlevel 0 with a 0 to 1 map.
  - A 16K (16384 x 16384) 16-bit PNG or TIFF on a 1M-triangle mesh: it loads in seconds and the app stays under 4 GB; the message says how many triangles show all of it.
  - Sculpt > Alpha > Load image... with a 4K or 8K PNG: the stamp keeps its fine detail (single-pixel lines show) at a small brush size.
---
Asked in #general (12-07); thanks uglykidsmuc on Discord. Reviewers: core/DisplaceMap.{h,cpp}, core/BigImageExr.cpp, core/BigImageTiff.cpp (readers behind core/BigImage.h's openBigImage, which texture-16k owns), core/BigHeight.cpp, BrushAlpha::fromBigFile; tests/test_displace_map.cpp (SF_BIG_MAPS=1 adds the 16K map under the 4 GB bar, =32 the 32K one).
