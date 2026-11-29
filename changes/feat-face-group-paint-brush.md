---
whats_new: **Face group brush**: paint face groups straight onto the model. Pick **Face Group** in the brush picker (or **Tool > Face Groups**), drag over the surface, and the triangles under the brush join a new group. Shift+click a group to paint with it, Alt+drag to take one back.
highlight: Paint face groups with a brush
added: **Face group brush** (Brush picker, Tool > Face Groups, bottom shelf): a stroke gives the triangles under the brush a face
  group, a new group each stroke or the group you picked (Shift+click it on the model, or C over it). Alt+drag takes the group
  you press on back to its neighbour. It respects the mask, hidden parts, symmetry and Front faces only, works with Dynamic on
  and on micro levels (the base triangles), and is one undo step per stroke. The brush card and the ring show the group's colour.
testers:
  - Windows or Linux, any model: pick Face Group in the brush picker (B), drag over the model. The painted patch gets its own colour; Ctrl+Z takes the stroke back.
  - Shift+click the patch, then drag over another area: it joins the same group. Alt+drag along the border moves it back.
  - Mask half the model with Ctrl+drag, then paint across it: the masked half stays as it was. Turn on X symmetry: the mirror gets the group too.
---
Reviewers: core in core/FaceGroups.cpp (faceGroupDab), renderer update in Renderer::updateGroups, brush mode in
app/PanelFaceGroupBrush.cpp. Tests: tests/test_facegroup_brush.cpp, tests/ui/facegroup_brush.sfui.
