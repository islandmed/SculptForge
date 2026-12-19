---
fixed: **Quad Remesh** gives the same mesh on Windows, macOS and Linux for the same model and settings. The quad count could
  differ by a few hundred between systems (60240 on macOS against 60538 on Linux for one model), because each system's math
  library rounds its last digit its own way and the remesh's direction field amplified that. A project remeshed on one
  computer now comes out the same on another.
testers:
  - Any two systems: open the same model, Quad Remesh with the same settings (Target quads, Size Variation, Symmetry);
    the quad count in the status line is the same on both.
---
Reviewers: tie-breaks for every partial-key sort (stable_sort where duplicate entries are summed) and all transcendentals
in QRemesh*.cpp through core/StableMath.h (atan2/exp/log/pow/acos added beside the drape's sin/cos; std::polar/abs/arg on
complex replaced). tests/test_qremesh_deterministic.cpp asserts counts + position hashes (identical Linux gcc/aarch64 and
macOS clang/arm64, checked locally; Windows via CI). tests/test_stable_math.cpp: ulp bounds against a 60-digit decimal table
(tools/gen_stable_math_ref.py) + special values. Remesh tests unchanged (212 pass). Local A/B: +2.7% on the 3-remesh test.
