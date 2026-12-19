---
whats_new: **Pose all Parts carries brush moves**: Move, Clay and other brush strokes on the Pose Mesh now carry over to every Part at **Apply Pose**, on top of the Gizmo moves, in the same single undo step.
tour: none (no new control; Apply Pose does more)
changed: **Pose all Parts**: brush strokes on the Pose Mesh are carried over at **Apply Pose**: each Part moves by
  what the strokes moved the Pose Mesh at that spot, blended smoothly between its points, on top of the Gizmo moves,
  in the same one undo step (Ctrl+Z brings the pose back). Thanks to _wacom and ABHITAR on Discord.
testers:
  - Any OS: a model with 3+ Parts of very different density, Tool > Parts > Pose all Parts. Rotate an arm with the
    Gizmo, then a few Move-brush strokes (a bent elbow, a raised shoulder). Apply Pose: every Part follows the strokes,
    no steps or seams at Part borders, small Parts (eyes, teeth) move with the surface around them.
  - Ctrl+Z after Apply: the Pose Mesh is back with the rotation and the strokes; Apply again gives the same result.
---
Follows feat-pose-apply-brush-moves (same train or the next).
