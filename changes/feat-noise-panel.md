---
whats_new: **Noise**: **Tool > Reshape > Noise > Make Noise** opens a window that adds noise over the whole Part (Bumps,
  Ridges, Cells or a tiled alpha) with a curve, a live preview that changes nothing until **Apply**, **Mask** and
  **Unmask by noise**, Mask Magnify and presets you can save in the Library. Works on micro levels too.
highlight: Noise window: procedural or alpha noise with a curve and live preview
added: **Noise window** (Tool > Reshape > Noise > Make Noise): procedural noise (Bumps, Ridges, Cells) or an alpha tiled
  over the surface from three sides, with Scale, Strength (negative for dents), Detail, Seed, Symmetric and a curve
  that shapes it. The active Part previews it as you set it, with nothing changed until **Apply** (one undo step; on
  a micro level at full micro resolution). **Mask by noise** and **Unmask by noise**; **Mask Magnify** sets what the mask
  does (holds, ignored, or stronger noise where masked). Built-in presets and your own, saved as `.sfnoise` in the
  Library's Noise folder. Commands `noise_apply` and `mask_by_noise` for scripts and the AI.
testers:
  - Any OS: Tool > Reshape > Noise > Make Noise on a sphere; drag Scale, Strength and the curve: the model follows,
    and Undo is greyed until Apply. Close the window: the model is as before.
  - Mask half the model, Mask Magnify 0 then 3, Apply each (undo between): the masked half stays, then gets deeper noise.
  - Micro level (Tool > Geometry > Micro): Apply a Pebbles preset; close-up of the result; Undo restores it.
  - Save preset with a name, restart, open Presets: it is listed and loads the same settings.
---
Queue row "Noise panel" (public, no requester credit). Preview = a copy of the active Part drawn in its slot (Tube
Subtract's pattern), never an undo step. Shared curve graph with the brush pressure curve editor (Precision.cpp).
