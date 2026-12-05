---
whats_new: **Mannequins**: ready-made posable figures in **Library > Tool > Mannequins** (or <kbd>F3</kbd> *mannequin*): three adult bodies, a hand, a head, a four-legged animal and a bird. **Pose** mode turns a joint with everything growing from it, starter poses (A-pose, T-pose, Standing, Sitting, Walking) and your own saved poses apply in one click, and **Make Mesh** turns the posed figure into a Part to sculpt.
highlight: Posable mannequins to start a figure from
added: **Mannequins** (**Library > Tool > Mannequins**, <kbd>F3</kbd> *mannequin*, **Tool > Forge Spheres > Mannequins...**;
  requested by nana on Discord): seven ready-made figures modelled from general proportion rules, each a Forge Sphere
  Part with named joints: Adult Body (Neutral, 7.5 heads), (Male, 7.75) and (Female, 7.25), Hand, Head, Four-legged
  Animal and Bird. A figure is added beside what is shown, as tall as it. **Pose** mode (Tool > Forge Spheres): drag a
  joint to turn it about its parent with its whole branch (link lengths kept), Shift+drag to twist it, drag the root to
  move the figure; Symmetry (X) poses the twin mirrored. Starter poses (bodies: A-pose, T-pose, Standing, Sitting,
  Walking; hand: Open, Fist, Point), **Save Pose** to the library's Poses folder (a small .sfpose file) and **Apply
  Pose**; a pose stores joint directions, so it fits every figure of its kind. **Make Mesh** makes the posed figure a
  watertight, sculptable Part. Projects keep the joint names. Scripts, Python and MCP: `mannequin_insert`,
  `mannequin_list`, `pose_set`, `pose_save`.
testers:
  - Any OS: Library (,) > Tool > Mannequins: seven tiles with pictures; double-click Adult Body (Female): it appears beside the model, Pose is lit.
  - Any OS: Pose mode, X symmetry on, drag the left elbow up: the forearm and hand swing with it and the right arm mirrors; Ctrl+Z puts it back in one step.
  - Any OS: Pose list > T-pose > Apply Pose, then Shift+drag the head sideways: it turns; Make Mesh at 160: a new Part with no holes.
  - Any OS: type a name, Save Pose; insert Adult Body (Male), pick your pose in the list, Apply Pose: the same pose on the bigger figure.
  - Any OS: F3, type "mannequin bird": the bird is added; Preview (A) shows its skin.
---
Core: src/core/Mannequins.{h,cpp} (figures, rotate/aim a branch, pose JSON, starter poses, Library files, commands);
ForgeSphere::name (src/core/Mesh.h) + "forgesphere_names" in projects (optional key, no format change). App: Pose mode in
PanelForgeSpheres.cpp, PanelMannequins.cpp (actions, Pose group, Library folder), LibraryBrowser.cpp (Tool > Mannequins).
Tests: tests/test_mannequins.cpp, tests/ui/mannequins.sfui. Not in this slice: a rotate gizmo on the selected joint (Pose
drags + Shift-twist cover rotation), joint limits.
