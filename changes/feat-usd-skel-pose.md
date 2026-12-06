---
whats_new: **Pose with a skeleton**: a rigged USD model opens with its skeleton. Tick **Pose joints** under the Parts list, click a joint and turn it with the gizmo's rings: its branch follows the skin weights, X symmetry turns the other side by joint name, and **Reset pose**, **Rest pose**, **Save pose...**, **Load pose...** and **Apply as Part** finish the job. Requested by Hameron.
highlight: Pose rigged USD characters by their joints
member_request: true
member_credit: Hameron
added: **Pose with a skeleton** (Parts list > Skeleton; requested by Hameron): USD import reads UsdSkel skeletons (joints, bind and rest transforms) and skin bindings (`skel:skeleton`, `primvars:skel:jointIndices` / `jointWeights` with their `elementSize`, `skel:joints`, `geomBindTransform`); damaged rigs are skipped with a warning and the mesh still opens. A Part with a skeleton shows its joints; **Pose joints** picks a joint with a click and turns it with the gizmo (linear blend skinning, up to four weights per point, only the branch's points move), X symmetry mirrors by joint name, every Part bound to the same skeleton follows as one undo step. **Reset pose** (exactly the bind pose), **Rest pose**, **Save pose...** / **Load pose...** (JSON presets), **Apply as Part** (the posed mesh as a new Part), **Remove skeleton**; the pose is saved in the project. Scripts and AI tools: `skeleton_info`, `skeleton_pose`, `skeleton_reset`, `skeleton_rest`, `skeleton_apply`, `skeleton_remove`, `skeleton_pose_save`, `skeleton_pose_load`. Exporting skeletons and weights (USD, glTF, FBX skins) comes in a later release.
fixed: USD import: a damaged file with an impossible face count is now rejected safely.
testers:
  - Any OS: open a rigged `.usda` (Blender: export USD with Armatures on; Maya / Houdini: USD with skinning), tick Pose joints under the Parts list, click a shoulder joint and drag a ring: the arm follows smoothly, the body stays.
  - Turn on X symmetry, turn a left arm or leg joint: the right one turns as its mirror image. Ctrl+Z undoes the whole drag, Reset pose returns exactly to the start.
  - Save pose..., Reset pose, Load pose...: the pose comes back. Save the project, reopen it: still posed.
  - A dense character (1M triangles or more) on a modest laptop: a joint drag stays smooth.
---
Branch feat/usd-skel-pose. Parser limits per cto (io/UsdIO.cpp readSkeleton / readSkinBinding); fuzz targets usdskel*,
project_skeleton in sf_fuzz_parsers. Slice 2 (not here): writing skeletons and weights to USD, glTF and FBX skins.
Test rig: Khronos sample RiggedFigure (CC-BY 4.0, Cesium) converted by tools/usdskel/gltf_to_usdskel.py.
