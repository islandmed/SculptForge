---
tour: none (CI only)
changed: **Build checks**: a test that opens the app's window now has to carry the `ui` label, so the headless test runs never try to start it; the members' store build's first-run gate test was missing it.
---
tools/ci/check_ui_labels.py (T0 build job + ctest `ui_label_guard`, `--self-test` runs its fixtures): static read of every CMakeLists.txt, add_test
commands naming --ui-test, --ui-serve, --bench-view, --measure-* or --calibrate-quick (also through ${args}) must have `ui` in their LABELS
(retro 98, texture_16k_frames_*). `--ref REF` checks a branch. Fixed on main: ui_store_gate_first_run (billing builds) had no LABELS.
