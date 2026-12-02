---
whats_new: **Auto-masking**: **Sculpt > Brush > Auto-masking** keeps each brush to the surface you want, without painting
  a mask: back faces, cavities (or ridges), the face group where the stroke begins, the connected surface, or the view angle, each
  with its own strength and curve. Every brush keeps its own.
highlight: Per-brush auto-masking
added: **Auto-masking** (Sculpt > Brush > Auto-masking; requested by foirgairwolf on Discord): per brush, Back faces, Cavity (Invert: ridges and peaks), Face
  group, Connected surface and View angle (Limit angle), each with its own Strength and Curve; they combine with each other
  and the painted mask. Kept with the brush's settings (Save Brush Settings), on the sculpt brushes, custom brushes and
  Move; scripts and the AI use `brush_auto_mask`. The Mask brush takes them too (a mask stroke from the top view with View angle
  on stays on what faces you; reported by _wacom), and Visible surface only.
testers:
  - Any OS: Sculpt > Brush > Auto-masking > Back faces on, turn on View falloff and Clay across a thin ear or a cape: the
    far side stays as it was. Switch to Standard: its Auto-masking is empty; back to Clay: Back faces is still on.
  - Face groups on a model (Tool > Face Groups > Auto Group): Face group on, Standard from one group across a border:
    only the group where the stroke began moves, the border line stays clean.
  - Mask brush (Ctrl+drag) with a small brush from the top view over a head, View angle on: the mask stays on what faces
    you; the steep sides and the back are left clear. Visible surface only does the same across an opening.
  - Cavity on a sculpt with creases: Clay fills only the creases; Invert: only the ridges take it.
---
Slice 1 of the queue row (back faces, cavity, face group, connected surface, view angle). Directional, opposite, colour and
face group boundary kinds, Micro levels, VDM, Kelvinlet and Paint are not in this branch.
