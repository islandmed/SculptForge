---
whats_new: **Turn the gizmo without moving the model**: hold <kbd>Alt</kbd> and drag a Move arrow and the whole gizmo swings toward the pointer (<kbd>Ctrl</kbd> for 15 degree steps); **Reset gizmo orientation** puts it back. **Pivot at** in the Gizmo panel: Unmasked centre, Centre of mass, Masked centre or Mask border centre.
highlight: Aim the gizmo, new pivot choices
member_request: true
tour: none (gizmo keys and the Gizmo panel)
added: **Gizmo: turn it toward the pointer** (thanks _wacom on Discord): Alt+drag a Move arrow swings the gizmo's axes toward
  the pointer, the model and the pivot stay (Ctrl or Shift: 15 degree steps). A **Reset gizmo orientation** button shows in the
  Gizmo panel while the axes are turned, and the command is in Search. Resting on an arrow lists the key.
added: **Gizmo pivot menu** (thanks tpqz.draw on Discord): **Pivot at** in the Gizmo panel puts the pivot at the Unmasked centre
  (the default), the Centre of mass, the centre of the masked zone or the centre of the mask border, remembered for the
  session. Each is a command in Search.
changed: Alt+drag a Move arrow now turns the gizmo toward the pointer; to move only the pivot, Alt+drag a square or the centre.
queue: 1581101489139613766
queue: 1576309782669697115
testers:
  - Any OS, mouse: W on a sphere; hold Alt and drag the X arrow down: the axes swing, the sphere and the pivot stay; Ctrl+Z has nothing to undo.
    Hold Ctrl too: the turn goes in 15 degree steps. Click Reset gizmo orientation in the Gizmo panel: the axes are the world's again.
  - Alt+drag the centre or a square: only the pivot moves, as before. Alt+drag a ring still turns the axes about it.
  - Mask half the sphere, then Pivot at: Masked centre in the masked half, Mask border centre on the edge between them, Centre of mass
    in the middle; with no mask the last two say so in the status line.
  - Pen tablet: the same drags with Alt on the keyboard.
---
Overlaps: merged origin/feat/gizmo-wacom-pass (Alt on scale balls keeps its meaning); Alt on Move arrows and Rotate rings only here.
