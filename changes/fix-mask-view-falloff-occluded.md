---
whats_new: **Mask brush with View falloff**: with **Back faces** ticked, a mask stroke no longer reaches the surface the model covers (the chest under the chin from the top view). **Ctrl**+drag on the background says it zooms while nothing is masked.
fixed: The Mask brush and the sculpt brushes with **View falloff** and **Back faces** both on took every vertex in the brush's cylinder through the model, including surface hidden behind it; they now skip what other surface covers along the view, the **Visible surface only** test. View falloff alone still reaches through.
changed: In the SculptForge input style, the first **Ctrl**+drag on the background that zooms (nothing masked) shows a note that **Rectangle Mask** or the Classic sculpting keys draw a mask rectangle.
testers:
  - Any OS: load a head, Clay or the Mask brush, tick View falloff and Back faces, look from the top and Ctrl-drag over the crown; nothing under the chin or on the chest is masked. Untick Back faces: it reaches through as before.
  - SculptForge input style, nothing masked: Ctrl-drag on the background zooms and a note names Rectangle Mask and the Classic sculpting keys; it shows once per session.
---
Reply for the reporter is in REPORT.md.
