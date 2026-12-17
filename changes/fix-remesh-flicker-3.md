---
whats_new: **Orbiting a model with thin parts** (flaps, a visor, folds, a shell) no longer shows dark specks and lines while the view moves.
fixed: Dark specks and lines over a model while orbiting, gone at rest (seen after a Quad Remesh): a model's thin parts kept their full
  detail in the lighter view used while the view moves, and the seams between them and the lighter parts around them opened into
  small cracks. The lighter view now never mixes the two: where a thin part is in view, the model draws in full detail (or its
  motion view) while it moves (reported by rand_gogh on Discord).
tour: none (a drawing fix, no slide)
testers:
  - A model with thin parts (a figure with a suit, flaps or a visor; Make Shell on a sheet) over the View budget in Preferences > Performance, or set Performance to a lower tier: orbit slowly and stop; no dark specks or crack lines appear on it while it moves.
---
Reviewers: reproduced on Windows (RTX 3060, 0.16.15 release build, real driver) with a closed slab thick at one end and paper-thin at
the other: coarse frames showed dark crack lines along cluster seams, full frames none. Cause: buildCoarseLevels caps a thin-shell
cluster's levels (a cell holding both faces), and cullCoarse drew such clusters in full beside coarse neighbours, whose cell points
are not their vertices. coarsePickLevel now picks only a level every visible cluster has, else -1 (cullCoarse then draws in full, or
the motion proxy while the view moves; the proxy keeps shell faces apart and its clusters meet at their seams). Tests:
coarse_frame_has_no_cracks_beside_a_thin_shell (open edges of the frame's triangles; the old mixed draw has them),
coarse_level_pick_only_a_level_every_visible_cluster_has (replaces the 0.16.14 pick test), UI test coarse_lod_thin_shell (dark pixels on
the model, coarse vs full). Cost: a Part with a thin shell in view draws no coarse level; two-sided cells would bring them back.
