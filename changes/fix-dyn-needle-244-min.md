---
whats_new: **Dynamic topology** no longer squeezes a spike on an open edge into a long needle that Smooth can't remove, and no longer freezes the brush on it.
fixed: Dynamic topology with Smooth over a thin spike on an open edge split it into more and more needles every dab (a long needle off the edge on a pinched fan, the brush and the app freezing for seconds per dab) and never dissolved it, as it does needles in the open (#244). Needle-only edges are no longer split, and the dissolve pass walks along an open edge too.
testers:
  - Dynamic on: pull a thin spike off the edge of a plane (or a thin wall) with Tendril, then Smooth along it a few times. It shrinks back and disappears, the brush never stalls.
---
tests/test_dyn_fold_needle.cpp drives the scenes (crease, open edge, thin shell, fine cluster, across the mirror plane, existing needles and spikes) and measures folds, needle reach, how far a strand stands out, max valence, triangle growth and ms per dab; the nightly case runs each guard off on its own. SF_DYN_TRACE=1 prints every topology operation that makes a fold.
