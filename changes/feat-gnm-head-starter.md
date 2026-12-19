---
whats_new: **Parametric Head**: **File > New from Starter Mesh > New Parametric Head** starts from a realistic head
  you shape before you sculpt (Masculine - Feminine, an Ancestry mix, Strength, named expressions, Random Face and
  fine sliders), then **Sculpt It** to sculpt it.
tour: none (a starter option, no slide)
added: **Parametric Head** (Tool > Parametric Head; File > New from Starter Mesh; Library > Tool > Starter meshes):
  a realistic, closed human head (skin, eyes, teeth and tongue as Parts, all quads with UVs; eyes and mouth
  coloured) reshaped live by Masculine - Feminine, an Ancestry mix (African, Asian, European, Middle Eastern), a
  Strength (character) slider, 16 named expressions (Smile, Frown, Surprise, Wink Left...), 40 face-shape sliders, 16 mouth sliders and 8 eye
  sliders (both eyes alike, or one set per eye), with Random Face, Reset Face, Reset Expression, Sculpt It (two
  subdivision levels, ready for brushes) and Shape Again. Commands `new_parametric_head` and
  `parametric_head_shape`. Head model: GNM Head by Google, Apache-2.0 (1.7 MB, no network, no neural network at
  runtime).
testers:
  - File > New from Starter Mesh > New Parametric Head: Tool > Parametric Head opens; click Random Face a few times,
    every face should look like a plausible real person.
  - Click each named expression: Wide Smile and Surprise show teeth and tongue, never a hole; Wink Left closes only
    one eye.
  - Move each Ancestry slider to 1 with the others at 0, and Masculine - Feminine to both ends: the face changes
    subtly and stays natural; Strength at 2 makes the same change clearly visible.
  - Sculpt It, then sculpt with X symmetry on: strokes mirror cleanly; look under the bust: it is closed. Shape Again
    brings back the sliders.
---
Reviewers: tests/test_gnm_head.cpp checks the evaluator against the baked float components, symmetry, closed
Parts and the named sliders; docs/parametric-head.md has the provenance and what the sampler decoders contribute.
