---
whats_new: **Pose all Parts**: the Gizmo stays where you put it while you mask and sculpt on the Pose Mesh. New adjustable **Pose Mesh detail** above the button.
tour: none (a fix and a slider, no slide)
fixed: **Pose Mesh Gizmo**: in Pose all Parts the Gizmo stays where you put it while you mask and sculpt on the Pose Mesh (reported by _wacom on Discord). It used to jump to the new mask's centre, or to the world origin when nothing was left unmasked, so it had to be placed and turned again after every mask step. Outside a pose it follows the mask as before.
added: **Pose all Parts**: an adjustable **Pose Mesh detail** above the button sets how detailed the Pose Mesh is (the same value as `figure_pose_begin triangles=N`).
testers:
  - Tool > Parts > Pose all Parts, press W, Alt+drag an arrow to put the Gizmo on a joint; mask something else, then sculpt on the Pose Mesh. The Gizmo stays; Ctrl+Z and redo keep it too.
  - Change the Pose Mesh detail down and up before Pose all Parts; lower builds a lighter Pose Mesh.
---
Pivot recompute in App::updateGizmoPivot (Gizmo.cpp) now treats the Pose Mesh session as "placed": a new mask no longer releases the pivot, and an empty unmasked set keeps it instead of vec3(0).
