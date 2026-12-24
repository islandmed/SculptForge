---
added: Automated tests for the UV packing options: defaults, limits, and how columns, rows and tiles work together. Thanks to
  @NoobPvPerL on GitHub (pull request 293).
changed: Known issue, **Fill layers with Noise**: after sculpting, the noise pattern can shift once, a few seconds after you
  open the project again. To settle it yourself: in Tool > Paint Layers, under Fill Layers, press the small Bake button on the
  Mesh Maps line after your last stroke, wait until it is done, then save. The pattern may shift at that moment; what you see
  then stays that way. To keep exactly the pattern you see now, press Flatten in Paint Layers before saving (the layers become
  one and hidden layers are thrown away, so do it in a copy).
---
Release notes of 0.16.24: a credit, a known issue and a few wordings in other branches' notes (all of them on main).
