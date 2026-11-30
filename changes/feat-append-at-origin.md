---
whats_new: **Place at origin**: **Parts > Append > Place at origin** puts a new Part's centre on the world origin (0, 0, 0), so symmetry works at once.
added: **Append at origin** (Parts > Append > Place at origin): the new Part's bounding-box centre lands on 0, 0, 0 instead of
  beside the visible model on +X; for primitives and **From file...** (a file with several objects is centred as a group).
  Off by default; saved in the preferences. `part_append at_origin=true`.
member_request: true
testers:
  - Any OS: Parts > Append > Place at origin, then Append > Sphere; it sits on the grid's centre. Turn Symmetry X on and sculpt; both sides match.
  - Any OS: with it on, Append > From file... an off-centre model; it lands on the origin. Turn it off; the next Append is beside the model.
---
