---
whats_new: **Fill layers use much less memory**, above all in the undo history: a long painting session on a 4K texture no longer fills the computer.
tour: none (no new controls)
fixed: Texture painting with many Fill layers could take over 10 GB of memory. Every undo step of a Fill layer kept
  whole copies of its texels; it now keeps the layer's settings and computes them again on undo. Unpainted masks
  and one-value tiles take no memory either.
testers:
  - Any OS: 4K texture, add 8 Fill layers and change each a few times; memory stays moderate, undo and redo through
    every change look the same as before.
  - Any OS: paint on a Fill layer's mask, merge a layer into a Fill layer, delete a layer, then undo each.
---
Undo of a Fill layer edit now re-evaluates the layer instead of copying texels. A generator layer is evaluated from
the current Mesh Maps: after sculpting and a new bake, undoing an older edit shows today's wear, not the old one.
