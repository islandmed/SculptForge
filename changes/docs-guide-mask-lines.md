---
whats_new: **Masking guide**: how to get a harder mask edge (lower Falloff, lasso or Sharpen), and that X symmetry mirrors mask strokes.
---
Two lines in docs/guide/masking.md: a harder edge comes from a lower Falloff (key O over the canvas; verified by artist-qa on 0.14.5), a lasso or rectangle mask, or Sharpen on a painted mask (a mask stroke's tip is always round, so the alpha does not matter); and X symmetry mirrors mask strokes, so turn X off first to mask one side. (Asked for in a member thread; the first wording said to pick a hard alpha, but the guide says mask strokes ignore the alpha, so it was changed.)
