---
whats_new: **Polygon mode follows symmetry (first slice)**: with X, Y, Z or Local on, **Extrude, Inset, Bevel, Delete and Flip** and **gizmo moves, turns and scales of the selection** also act on the selection's mirror image, as one undo step, and the mirrored selection is drawn dimmer. The symmetry toggles are no longer greyed in Polygon mode. Radial mirrors the five operations but not gizmo moves yet; Edge loop, Span, Dissolve, Merge and Collapse do not mirror yet (they say so in the status line).
tour: none (the existing toggles now apply, no new control)
changed: **Polygon mode symmetry, first slice**: the X, Y, Z and Local toggles now work in Polygon mode. Follow symmetry: Extrude, Inset, Bevel, Delete and Flip (also under Radial), and gizmo moves, turns and scales of the selection (X, Y, Z and Local only: a gizmo move says it does not follow Radial yet). Do not follow it yet: Edge loop, Span, Dissolve, Merge and Collapse are applied to the selection only, not its mirror image, and the status line starts with "Not mirrored (selection only)". On a mesh that isn't symmetric the elements without a mirror partner are counted in the status line. Requested by abhitar on Discord.
testers:
  - Any OS: Tool > Polygon > Polygon mode with X on; select one face on the left of a cube: its mirror face shows dimmer; Extrude pulls out both; one Ctrl+Z puts both back.
  - Select a few points and drag the gizmo: the other side moves the mirrored way (points on the middle plane slide along it).
  - Turn X off (or use a mesh that isn't symmetric): only your side changes, or the status says how many partners were not found. With Edge loop, Span or Dissolve the status starts with "Not mirrored (selection only)".
---
Core: PolySymmetry.{h,cpp} (PolyMirrorIndex finds each vertex's partner under every SymCopy by position, mirrorPolySelection
expands a PolyOpSelection, mirrorPolyWeights does the same for transform weights). poly_op takes symmetry / radial /
radial_axis / local and PolyOp::mirrors says which ops follow it; transform selection=true mirrors through TransformSession.
Extrude and Inset now take a quad's normal from both its triangles (polyFaceCross), so a curved quad and its mirror image cut the
other way agree.
