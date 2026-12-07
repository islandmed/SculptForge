---
whats_new: **Symmetry follows the bind pose**: on a posed rigged Part, a mirrored stroke lands where the other side is in the bind pose, not across the world plane. Raise one arm, sculpt the other and the strokes mirror onto the raised arm. A **Symmetry follows bind pose** checkbox sits under **Pose joints** (on by default; off gives the old world-plane mirror). Requested by Hameron.
highlight: Symmetry follows a posed character
member_request: true
member_credit: Hameron
added: **Symmetry follows bind pose** (Parts list > Skeleton; requested by Hameron): on a Part with a skeleton that is posed, X, Y, Z and Local symmetry (and Radial) work in the bind pose the mesh was modelled in. Each dab goes back through the skin to the bind pose, is mirrored there, and goes forward through the skin of the matching place, so sculpting one arm mirrors onto the other in any pose, and the chest of a leaning figure mirrors to the matching place; brush directions and stamps turn with the bones. The cursor's mirror dots show where the copy lands. Unrigged Parts, the bind pose itself and a dab the bind pose can't follow (nothing within reach, fingers touching) mirror exactly as before; unticking the checkbox restores the world-plane mirror.
testers:
  - Any OS: open a rigged `.usda` with both arms (Parts list > Skeleton > Pose joints), raise the left arm with a ring drag, turn X symmetry on and sculpt a Standard or Inflate dab on the right arm: the left, raised arm gets the matching dab, and the dots on the cursor sit on it.
  - Untick Symmetry follows bind pose: the dab mirrors across the world plane again (into the air next to the raised arm).
  - Sculpt the chest or spine of a leaning pose: the other side gets the matching dab. Reset pose: symmetry is the plain mirror again.
---
Branch feat/skel-bind-symmetry. Design and measurements in REPORT.md (worktree skel-bind-symmetry). Core: core/Skeleton.{h,cpp} BindMirror,
Sculptor::resolveBind, Symmetry::bind; tests/test_skeleton_bind_symmetry.cpp.
