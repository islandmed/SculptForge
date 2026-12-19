---
whats_new: **Grow visible / Shrink visible**: with part of the mesh hidden, **Tool > Visibility > Grow visible** (**Ctrl+]**) shows one more ring of faces around what is shown and **Shrink visible** (**Ctrl+[**) hides the outermost ring, one ring a press, so you can walk the visible area out or in ring by ring; with symmetry on both sides follow. Thanks tysoares on Discord.
highlight: Grow and shrink what is visible, one ring of faces at a time
tour: none (two buttons and two keys in the Visibility palette, no slide)
open: visibility.grow_ring
added: **Grow visible / Shrink visible** (Tool > Visibility; Ctrl+] / Ctrl+[; commands `grow_visible` / `shrink_visible`): show or hide one ring of faces
  at the edge of the visible part per press, independent of the face groups (the existing **Grow by groups** / **Shrink by groups** step by whole
  groups). A quad's halves go together, the mirrored side follows when symmetry is on, only the active Part changes, one undo step per press, and
  Shrink refuses to hide everything. About 0.1 s on 2M triangles. Thanks tysoares on Discord.
testers:
  - Hide most of a mesh (Ctrl+Shift+drag a rectangle), press Grow visible (Ctrl+]) repeatedly: the shown area gains one ring of faces each press, until everything shows.
  - Press Shrink visible (Ctrl+[) repeatedly: it walks back ring by ring and stops before hiding everything; Ctrl+Z undoes one press.
  - Turn X symmetry on with a model shown on one side only: Grow visible grows both sides alike.
---
For reviewers. Thread 1583626856555618444 (Thiago, tysoares): his video shows a top cap, cylinder wall and sphere walked ring by ring. The existing
facegroup_grow_visible / shrink_visible stay as they were (whole groups); the ring pair is new pure functions in core/FaceGroups.cpp
(hiddenGrownByRing / hiddenShrunkByRing): "touches" = shares a point, as the group version does. Symmetry: the images of the shown (grow) or
hidden (shrink) points under every copy count as touching (position match, 1e-4 of the diagonal), as hide_rect counts a mirrored shape.
Keys Ctrl+] / Ctrl+[ were free in every style (brush size keeps [ and ] plain).
