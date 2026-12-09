---
whats_new: **Transfer shape** (**Tool > Parts**): bring the shape of one Part onto another and keep exactly what you mask. Mask what stays, pick the source, and the unmasked area takes its shape, blended smoothly into the masked surface (a soft mask is a soft blend). The source is a copy, a morph or a before and after of the same mesh. One undo step.
highlight: Transfer shape between two Parts
tour: none (one button in the Parts panel; the Parts stop already shows the panel)
added: **Transfer shape from Part...** (**Tool > Parts**, command `part_transfer_shape`): the unmasked area of the active Part takes the shape of another Part with the same vertices and triangles (a copy, a morph, a before and after), blended smoothly into the masked surface, which stays exactly as it is. A soft mask blends softly, with no ridge at its edge. **Auto-scale** (on by default, remembered) scales the source's detail to this Part's size, measured around the unmasked area. Hidden faces stay. A Part that is not the same mesh is refused with the reason. Only the unmasked area is solved; big Parts solve in the background with a progress bar and Cancel. One undo step. Requested by abhitar on Discord.
testers:
  - Duplicate a sculpt, change the copy (a bigger nose), select the original, mask everything but the nose, Tool > Parts > Transfer shape from Part... > the copy: only the nose changes, the rest is exactly as it was. Ctrl+Z puts it back.
  - Same with a soft mask (blur the mask edge): the shape changes gradually across it, no ridge or dent.
  - Pick a Part that is not a copy (another primitive): it is listed greyed and the tooltip says why (different vertex counts).
  - A dense Part (1M+ triangles) with a small unmasked area: a progress bar and Cancel show, Cancel leaves the Part as it was.
---
Reviewers: core/ShapeTransfer.{h,cpp} (uniform Laplacian surface editing with soft constraints, Jacobi-PCG on the shared pool), App async job in PanelParts.cpp (as Make Boolean Mesh), tests/test_shape_transfer.cpp (geometric invariants), tests/ui/parts_transfer_shape.sfui.
