---
member_request: true
member_credit: Tpqz_
queue: 1580646168235483156
whats_new: **Built-in brush settings**: see and change the values of Clay, Smooth, Crease and the other built-in
  brushes in **Sculpt > Brush** or Brush Lab. A changed brush shows an M, and **Restore factory settings** puts it back.
highlight: Change the built-in brushes, restore them any time
tour: none (a settings section, no slide)
added: **Built-in brush settings** (Sculpt > Brush, and Brush Lab): Size, Intensity, Falloff, stroke, alpha and pen
  pressure curve of a built-in brush, editable and kept for that brush; Brush Lab also has Accumulate, pen pressure and
  auto-masking. A changed brush carries an **M**; **Restore factory settings** puts one brush back (it asks first).
changed: `brush-settings.json` now holds only the values that differ from the shipped ones, so untouched values follow
  later versions. Older versions still read it. **Reset Brush to Default** also resets the brush's pressure curve.
testers:
  - Pick Clay > Sculpt > Brush > Clay settings > move Falloff: an M appears on the Clay tile. Restart: the Falloff is kept.
  - Restore factory settings > Keep my settings changes nothing; Restore factory settings > Restore removes the M.
  - With settings saved by an older version: every brush starts as it did before.
---
