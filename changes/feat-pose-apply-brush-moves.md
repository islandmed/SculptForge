---
whats_new: **Pose all Parts never loses a pose**: Ctrl+Z right after **Apply Pose** or **Cancel Pose** brings the Pose Mesh back with every move, **Cancel Pose** asks first (**Keep posing** is the default), and Apply carries brush strokes too instead of doing nothing.
tour: none (a safety change inside Pose all Parts, no new control)
fixed: **Pose all Parts**: brush strokes on the Pose Mesh made **Apply Pose** do nothing and **Cancel Pose** threw the
  whole pose away. Cancel Pose now asks first with
  **Keep posing** as the default, and both are one undo step: Ctrl+Z brings the Pose Mesh back with its whole history,
  Ctrl+Shift+Z applies or cancels again. Thanks to _wacom and ABHITAR on Discord.
testers:
  - Any OS: a model with 3+ Parts, Tool > Parts > Pose all Parts. Mask the body, rotate an arm with the Gizmo, then one
    Move-brush stroke on the Pose Mesh. Apply Pose, then Ctrl+Z: the Pose Mesh is back with the rotation and the stroke.
  - Cancel Pose with moves on the Pose Mesh: "Discard the pose?" opens, Enter or Esc keeps posing; Discard ends it;
    Ctrl+Z brings the pose back.
---
Carrying the brush moves to the Parts is feat-pose-apply-brush-transfer (its own note).
