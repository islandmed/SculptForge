---
whats_new: "**Mask Pen** (<kbd>Ctrl</kbd>+drag) now masks only what faces you, so painting over an ear or another thin part leaves its far side alone. To paint through, untick **Tool > Masking > Front faces only** with Mask Pen picked."
added: "**Mask Pen** (Ctrl+drag) masks only the side facing you by default: **Front faces only** is on for it, and in **Tool > Masking** it shows with Mask Pen picked. Lasso, Rectangle and Circle masks keep theirs off. A new preference (`maskPenFrontFaces`), saved once changed."
testers:
  - "Any OS: Ctrl+drag a mask across an ear or a thin plane; the far side stays unmasked. Untick Front faces only (Tool > Masking, Mask Pen) and drag again; it masks through."
---
Mask strokes used the brush's own Front setting; the Mask Pen now has its own.
