---
whats_new: **Mirror Copy**: **Tool > Parts > Mirror Copy** (X, Y or Z) makes a linked copy of the active Part standing as its mirror image. Sculpt either and both change; move or turn either and the other moves mirrored. **Apply** makes it real geometry.
highlight: Mirror Copy: a mirrored Part that follows the original
tour: none (a Parts button, no slide)
added: **Mirror Copy** (Tool > Parts, right-click a Part > Mirror Copy, `part_mirror_copy`): a linked copy of the Part standing as its mirror image across the X, Y or Z plane, through the world's centre or the Part's own. It shares the mesh, so a stroke on either shows on both, and it keeps up with moves, turns and scale of either one (one undo step each; undo and redo keep the pair in step). It is drawn and exported as a true, outward-facing mirror image. **Apply** (`part_mirror_apply`) makes it real geometry. Projects keep the pair. Thanks tysoares on Discord.
added: Local symmetry is documented as working with every brush (a test now covers the common ones), not only Insert.
member_request: true
testers:
  - Any OS: sculpt an ear, Tool > Parts > Mirror Copy > X; stroke on either ear, both change; drag the ear with the Gizmo, the other ear moves the opposite way; Ctrl+Z undoes both.
  - Select the copy, click Apply, then move it: it no longer follows. Save and reopen a project with a Mirror Copy: still live.
---
Brief: thread 1583632628957839361 (tysoares). Local symmetry already worked for every brush (Symmetry::local in symmetryCopies); added a test and a guide line.
