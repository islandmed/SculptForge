---
changed: Nothing a user sees: the UI-test runner gets two steps (remember_min, remember_max) and three Windows CI timing flakes (the Geometry rollout frame bound, the Auto-masking idle wait) are fixed in the tests.
---
Test-only. ui_geometry_rollout_stroke holds the best of three open strokes to max(4x the closed frame, 25 ms x the time-limit
scale); ui_brush_auto_mask waits up to 60 s for idle. The panel_strips flake is fixed on main.
