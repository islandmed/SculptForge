---
whats_new: Repo tooling only.
tour: none (CI only)
---
Repo tooling only: tools/ci/check_ui_labels.py (T0 build job + ctest `ui_label_guard`, `--self-test` runs its fixtures) reads every CMakeLists.txt; add_test
commands naming --ui-test, --ui-serve, --bench-view, --measure-* or --calibrate-quick (also through ${args}) must have `ui` in their LABELS
(retro 98, texture_16k_frames_*). `--ref REF` checks a branch. Also labels ui_store_gate_first_run (billing builds), which had none.
