---
changed: Nothing a user sees: UI tests can make strokes the way a hand moves a mouse or pen (seeded speed changes,
  tremor, uneven sample timing, overshoot or an abrupt stop, pen pressure ramps), and run a scenario for many seeds.
  Smooth, Crease, Tendril and Clay are swept for folds, spikes and stroke time on every change and for 200 seeds nightly.
---
Reviewers: test-only. core/StrokeSynth (pure, bit-identical across platforms: golden hashes in tests/test_stroke_synth.cpp),
src/app/UiTestSynth.cpp (stroke_synth, sweep, folded_edges, spike_verts, last_stroke_ms), tests/ui/stroke_synth_sweep.sfui.
