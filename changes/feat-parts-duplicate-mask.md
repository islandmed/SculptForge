---
whats_new: **Duplicate Parts, folders and pieces**: **Duplicate** (Ctrl+Shift+D) copies every Part you Ctrl+click in the Parts list at once, and a folder's right-click menu has **Duplicate folder** (its Parts in a new folder, same order). With the Gizmo, Ctrl+drag a handle copies the unmasked part inside the same Part, in a new face group; the original stays where it was, masked. Pressing **Ctrl+W** again gives the new face group another colour.
highlight: Duplicate several Parts, whole folders, or a piece with the Gizmo
tour: none (extends Duplicate, the Gizmo and Ctrl+W; no new tour stop)
member_request: true
queue: 1580112955503284366
queue: 1580114443675639828
queue: 1580286930598232155
queue: 1580312251964072097
added: **Duplicate several Parts or a folder** (Tool > Parts): Ctrl+click Parts in the list (or right-click a Part > **Duplicate together**, for touch and pen), then **Duplicate** or Ctrl+Shift+D copies them all, each right under its source. Right-click a folder > **Duplicate folder** copies its Parts into a new folder named after it, in the same order. Scripts: `part_duplicate indices=1,3` and `part_duplicate folder=Eyes`.
added: **Gizmo: Ctrl+drag a handle to duplicate** (Tool > Gizmo): the unmasked part (everything, when nothing is masked) is copied inside the same Part as a loose shell in a new face group; the original stays put and masked, the copy stays active and follows the drag. A click that moves nothing makes no copy. **Duplicate on drag** in the Gizmo panel does the same for every drag, for touch and pen. Not for Parts with subdivision levels, paint layers, Tubes, Forge Spheres or a rig. Script: `duplicate_unmasked`.
added: **Ctrl+W again re-rolls the colour** (Tool > Face Groups): with nothing masked and nothing else done since, Ctrl+W gives the group it just made another colour, one undo step each press; the old meaning (everything visible into one group) is unchanged otherwise. Script: `facegroup_reroll group=N`.
added: **Grow / Shrink by groups** (Tool > Visibility): with part of the model hidden (for example one group isolated), **Grow by groups** shows every whole face group that touches the shown part, one ring a press; **Shrink by groups** hides the shown groups that touch the hidden part, taking back what Grow added (refused when it would hide everything). One undo step each. Scripts: `facegroup_grow_visible`, `facegroup_shrink_visible`.
fixed: **Select Lasso and Select Rectangle** (Tool > Visibility) judged each triangle on its own, so their border could cut a quad along its diagonal; a quad is now kept or hidden as a whole, by the centre of its four corners, as Face groups > From mask takes it.
testers:
  - Tool > Parts: Ctrl+click two more Parts, press Ctrl+Shift+D; three copies appear, each under its source. Delete takes a copy away.
  - Right-click a folder > Duplicate folder: a "Name 2" folder with the same Parts in the same order; the originals are untouched.
  - Mask half a model, press W for the Gizmo, Ctrl+drag the arrow: the unmasked half is copied and moves; the original stays masked. Ctrl+Z twice goes back to the start. A Ctrl+click on an arrow without moving makes no copy.
  - Pen or touch: turn on Duplicate on drag in the Gizmo panel and drag a handle.
  - Isolate a face group (Ctrl+Shift+click), then Tool > Visibility > Grow by groups: the neighbouring groups appear whole, ring by ring; Shrink by groups steps back; Ctrl+Z undoes each press.
  - Select Lasso over a quad-based model (Ctrl+Shift+drag around a part): no quad is cut along its diagonal at the border.
  - Mask an area, Ctrl+W (new group, shown in colour), Ctrl+W again and again: the group changes colour each press; Ctrl+Z steps back through the colours.
---
Requested by _wacom on Discord (feature queue rows for the gizmo duplicate, the folder and multi-Part duplicate, the Ctrl+W re-roll, the lasso keeping whole quads and Grow / Shrink by Face groups).
Reviewers: the Gizmo copy is `duplicate_unmasked` (core/FaceGroups.cpp) run by App::gizmoMouseDown before the drag begins; the two undo steps (copy, move)
are deliberate. Duplicate Part (one, several or a folder) is not an undo step, as before (a Part step per copy would need a multi-Part redo; Delete removes a copy). Ctrl+W re-roll state: App::groupedMasks_ (Part + top undo step + group id), valid until anything else happens.
