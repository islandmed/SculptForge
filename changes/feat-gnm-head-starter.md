---
whats_new: **Parametric Head**: **File > New from Starter Mesh > New Parametric Head** starts from a realistic head
  you shape with sliders (face shape, mouth and jaw, eyes, Random Face), then **Sculpt It** to sculpt it.
tour: none (a starter option, no slide)
added: **Parametric Head** (Tool > Parametric Head; File > New from Starter Mesh; Library > Tool > Starter meshes):
  a realistic human head (skin and both eyes as Parts, all quads with UVs) reshaped live by 40 face-shape sliders,
  16 mouth and jaw sliders and 8 eye sliders (both eyes alike, or one set per eye), with Random Face, Reset Face,
  Reset Expression, Sculpt It (two subdivision levels, ready for brushes) and Shape Again. Commands
  `new_parametric_head` and `parametric_head_shape`. Head model: GNM Head by Google, Apache-2.0 (1.7 MB, no network).
testers:
  - File > New from Starter Mesh > New Parametric Head: Tool > Parametric Head opens; click Random Face a few times,
    every face should look like a plausible real person.
  - Drag Shape 1 and Mouth 1 fully both ways: the head reshapes as you drag, no spikes or holes; double-click puts the slider back.
  - Turn off Both eyes alike and drag Left eye 1: only one eye's lids move (a wink).
  - Sculpt It, then sculpt with X symmetry on: strokes mirror cleanly. Shape Again brings back the sliders.
---
Reviewers: tests/test_gnm_head.cpp checks the evaluator against the model's own float maths; docs/parametric-head.md has the provenance.
