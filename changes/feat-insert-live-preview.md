---
whats_new: **Insert preview**: choosing a shape under Append > Insert on the model now shows a ghost of it following the pointer over the model, sized and turned by your drag, before you let go.
member_request: true
added: **Insert preview** (Parts > Append > Insert on the model > Show a preview): with a shape, a copy of a Part, a file or a set item chosen, a translucent ghost of it follows the pointer over the surface, standing along the surface normal like the real drop. Press and drag and it grows and turns with the drag, mirrored copies included when Symmetry is on. It is only drawn: nothing is inserted until you let go, and Esc drops the drag and leaves the model untouched. On by default; untick Show a preview to turn it off (saved in the preferences). Requested by _wacom.
testers:
  - Any OS: Parts > Append > Insert on the model > Cylinder, move over the model: a ghost follows, on the surface. Drag: it grows and turns; release inserts it (one undo), Esc during the drag inserts nothing.
  - Symmetry X on: the mirrored ghost shows too. Insert > Active Part's copy / From file: the ghost shows that mesh. Show a preview off: no ghost, the drag still inserts; restart, the choice is kept.
---
Insert places the same as before; the preview is drawing only (no mesh change, no extra undo step).
