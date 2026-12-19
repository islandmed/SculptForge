---
whats_new: **Pose all Parts never loses a pose**: Ctrl+Z right after **Apply Pose** or **Cancel Pose** brings the Pose Mesh back with every move, **Cancel Pose** asks first (**Keep posing** is the default), and Apply says which brush strokes it couldn't carry over instead of doing nothing.
tour: none (a safety change inside Pose all Parts, no new control)
fixed: **Pose all Parts**: brush strokes on the Pose Mesh made **Apply Pose** do nothing and **Cancel Pose** threw the
  whole pose away. Apply now carries the Gizmo moves and names the brush strokes it left out (with only brush strokes it
  keeps the pose and says why), the Parts panel warns about brush strokes before you apply, Cancel Pose asks first with
  **Keep posing** as the default, and both are one undo step: Ctrl+Z brings the Pose Mesh back with its whole history,
  Ctrl+Shift+Z applies or cancels again. Thanks to _wacom and ABHITAR on Discord.
testers:
  - Any OS: a model with 3+ Parts, Tool > Parts > Pose all Parts. Mask the body, rotate an arm with the Gizmo, then one
    Move-brush stroke on the Pose Mesh. The panel says 1 brush stroke won't carry over. Apply Pose: the arm turns on
    every Part, the status line names the Move stroke. Ctrl+Z: the Pose Mesh is back with the rotation and the stroke.
  - Cancel Pose with moves on the Pose Mesh: "Discard the pose?" opens, Enter or Esc keeps posing; Discard ends it;
    Ctrl+Z brings the pose back.
  - Only brush strokes on the Pose Mesh, then Apply Pose: nothing changes, the pose stays, the message says why.
---
Item 2 of the brief (carrying brush moves to the Parts) waits for the owner's patent call (docs/design/pose-all.md §7)
and is not in this branch.
