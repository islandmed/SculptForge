---
whats_new: "**Mask Pen** (<kbd>Ctrl</kbd>+drag) now masks only what faces you, so painting over an ear or another thin part leaves its far side alone. To paint through, untick **Tool > Masking > Front faces only** with Mask Pen picked. The **Front faces only** tag by the brush cursor now shows for about two seconds when you switch the option on, then fades."
added: "**Mask Pen** (Ctrl+drag) masks only the side facing you by default: **Front faces only** is on for it, and in **Tool > Masking** it shows with Mask Pen picked. Lasso, Rectangle and Circle masks keep theirs off. A new preference (`maskPenFrontFaces`), saved once changed."
changed: "The **Front faces only** tag by the brush cursor shows for about two seconds when the option is switched on, then fades, instead of staying on every stroke. The Brush palette still says it is on."
testers:
  - "Any OS: Ctrl+drag a mask across an ear or a thin plane; the far side stays unmasked. Untick Front faces only (Tool > Masking, Mask Pen) and drag again; it masks through."
  - "Any OS: Draw > Brush > Front faces only on: the tag by the cursor shows about two seconds, fades, and stays away while you stroke."
---
Mask strokes used the brush's own Front setting; the Mask Pen now has its own.
