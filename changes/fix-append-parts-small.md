---
whats_new: **Insert on the model** can mask the original and leave the new piece free, and **Append** can put the Gizmo's pivot on the inserted piece.
member_request: true
tour: none (two menu choices in Insert and Append; no slide)
added: **Mask the original** (Append > Insert on the model): the mask setting there is now one choice, Mask nothing, Mask the inserted piece (the option from before) or Mask the original. With Mask the original the model that was there is masked and the new piece (and its mirrored copy) is not, so you can sculpt it, split it or give it a face group at once. The model's own mask is replaced; Undo brings it back. A saved preference: an earlier setting with Mask the inserted piece on stays on. The `insert_primitive` and `insert_mesh` commands take `mask_original=true`. (Requested by _wacom)
added: **Pivot on the inserted piece** (Append menu, beside Place at origin): after Insert on the model the Gizmo's pivot, and the rotation about it, sits at the centre of the new piece. Off at first, so nothing changes until you turn it on. Undo puts the previous pivot back. In the Classic setup the row shows with Show newer menu rows (once on, it stays). (Requested by _wacom)
testers:
  - Any OS: Parts > Append > Insert on the model > Mask the original, then drag a Cylinder onto a sphere; the sphere is masked, the cylinder is not (brush it, or Tool > Masking). One Undo takes both away.
  - Mask the inserted piece still masks the piece only; restart, the choice is kept. With Symmetry on, the mirrored copy follows the choice.
  - Parts > Append > Pivot on the inserted piece, press W for Move, insert a shape: the Gizmo sits on the new piece, Rotate turns about it. Undo: the Gizmo goes back to where it was. Off (the default): the Gizmo stays on the model's centre as before.
---
Insert's mask is `UiPrefs::insertMask` (0 nothing, 1 piece, 2 original; ui.json reads 0.15.7's `insertMasked` once). The pivot is `insertPivot`:
insert_primitive / insert_mesh return `placedCentre` (the first piece's box centre, not its mirrored copies'), App::afterCommand puts the
Gizmo pivot there (`place_pivot`, the UI's own argument) and remembers it as a Gizmo undo step. A Part with subdivision levels takes the piece
as a Part of its own: Mask the original and the pivot don't apply. Tests: insert_primitive_mask_original_*, insert_primitive_reports_the_centre_*, ui insert_mask, insert_pivot (+ _classic).
