---
whats_new: **Face group brush**: paint face groups straight onto the model. Pick **Face Group** in the brush picker (or **Tool > Face Groups**), drag over the surface, and the triangles under the brush join a new group. Shift+click a group to paint with it, Alt+drag to take one back.
highlight: Paint face groups with a brush
added: **Face group brush** (Brush picker, Tool > Face Groups, bottom shelf): a stroke gives the triangles under the brush a face
  group, a new group each stroke or the group you picked (Shift+click it on the model, or C over it). Alt+drag takes the group
  you press on back to its neighbour. It respects the mask, hidden parts, symmetry and Front faces only, works with Dynamic on
  and on micro levels (the base triangles), and is one undo step per stroke. The brush card and the ring show the group's colour.
fixed: Face group colours on a dense model no longer drop it to full detail while you orbit or zoom: the simplified view shows the
  groups too (about 4x faster orbit on a 28M-triangle model), and the exact groups are back as soon as the view is still.
testers:
  - Windows or Linux, any model: pick Face Group in the brush picker (B), drag over the model. The painted patch gets its own colour; Ctrl+Z takes the stroke back.
  - Shift+click the patch, then drag over another area: it joins the same group. Alt+drag along the border moves it back.
  - Mask half the model with Ctrl+drag, then paint across it: the masked half stays as it was. Turn on X symmetry: the mirror gets the group too.
---
Reviewers: core in core/FaceGroups.cpp (faceGroupDab), renderer update in Renderer::updateGroups, group colours on the coarse levels in Renderer::syncCoarseGroups (render/Clusters.cpp coarseGroups), brush mode in
app/PanelFaceGroupBrush.cpp. Tests: tests/test_facegroup_brush.cpp, tests/ui/facegroup_brush.sfui, tests/ui/coarse_lod_groups.sfui.
