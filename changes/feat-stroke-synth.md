---
---
Test-only (no CHANGELOG entry): human-like strokes for UI tests and seed sweeps.

- core/StrokeSynth: seeded stroke synthesis (minimum-jerk path through waypoints with a bow, skewed speed profile,
  8-12 Hz tremor, sample gaps 4-16 ms, overshoot + correction or an abrupt stop at speed, pen pressure ramp + noise).
  Same seed = same samples on every platform (own sine, no FMA, quantized output; golden hashes in
  tests/test_stroke_synth.cpp run on the Linux, Windows and macOS runners).
- UiTest: `stroke_synth` step (mouse or pen events carry their sample times), `sweep FROM TO | LINE | ...` (one
  generated case per seed, failing seed's replay in ui-out; SF_SWEEP_SEEDS=N for long runs), values folded_edges,
  spike_verts, last_stroke_ms, synth_samples, synth_end_speed, synth_hash.
- tests/ui/stroke_synth_sweep.sfui: Smooth, Crease, Tendril, Clay, mouse abrupt + pen smooth per seed, no folds,
  no spikes, cost under budget. T0 runs a few seeds; ui_stroke_synth_sweep_night (labels ui;nightly) runs 200.
