---
fixed: Mirror (Tool > Geometry > Symmetry) can flip the visible Parts together, so the Eyes follow a head you mirror instead of staying behind. The new choice beside the axes, This Part or Visible Parts, starts on Visible Parts when the Part has linked copies, shares a folder, or has other Parts inside it (the Eyes of a head), and every Part flips about the same plane in one undo step. Scripts and AI tools get `mirror parts=active|visible|all` (active as before).
testers:
  - Anyone: a new head, Tool > Geometry > Symmetry, switch X off and Z on, press Mirror: the head and its Eyes turn to the other side together and the eyes stay in their sockets. One Ctrl+Z puts both back. Choose This Part and Mirror again: only the head flips.
---
Branch fix/mirror-all-parts. A linked copy flips with its mesh and keeps its place in the scene (its transform is mirrored with it); a hidden Part stays under Visible Parts.
