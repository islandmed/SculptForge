---
whats_new: **Mask strokes follow the stroke type and the alpha**: Ctrl+drag with Drag Stamp, Slide Stamp, Spray or Lazy Stroke masks the way those sculpt, and the brush's alpha shapes the mask. The plain round tip in the alpha picker is now labelled **No alpha**.
added: **Mask strokes** (Ctrl+drag on the model) follow the brush's stroke type: **Drag Stamp** masks one stamp sized by the drag, **Slide Stamp** one stamp of the brush Size, with symmetry, as **Spray** and **Lazy Stroke** already did. The brush's alpha (and its angle options) now shapes the mask, not only a round tip. Ctrl+drag that starts off the model still draws the mask rectangle. On a Micro level the stamp types work but the alpha does not shape the mask yet (round tip). In the alpha picker the plain round tip is labelled **No alpha** (and found by searching "no alpha").
testers:
  - Any OS: pick Drag Stamp (J, Strokes), Ctrl+drag on the model; the mask is one stamp sized by the drag, not a line of dots. Try a Square alpha, symmetry on (X), Slide Stamp and Ctrl+Alt to erase; each is one undo step.
  - Any OS: Ctrl+drag starting beside the model still draws the mask rectangle with any stroke type.
  - Any OS: in the alpha picker, type "no alpha" in the filter; the round tip is labelled No alpha.
---
Mask strokes had no stamp version: Drag/Slide Stamp called a sculpt dab and restoreStroke never put the mask back.
