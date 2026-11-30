---
whats_new: **Brush after Smooth**: a project saved on Smooth no longer hands Smooth's size, falloff and tip to the next brush you pick.
fixed: **Brush settings stuck on Smooth's** (Discord): a brush not used yet took the live values of the brush before it, so after opening
  a project saved with Smooth (or starting a session on it) Clay and the others kept Smooth's cursor size, falloff, stroke and alpha
  until Standard (which had its own saved values) was picked. A brush not used yet now takes the last other brush's values, or the
  defaults, never Smooth's; Smooth keeps its own.
testers:
  - Pick Smooth, save the project, reopen it, pick Clay: Clay's cursor and falloff are the default ones, not Smooth's.
---
Core: BrushSettingsStore::switchBrush (tests/test_brush_settings.cpp, brush_settings_smooth_does_not_spread_to_a_new_brush).
