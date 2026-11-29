---
fixed: Local symmetry follows a Part you have turned: rotating the whole Part (the Gizmo or the transform command) now turns its mirror planes and radial axis with it, so a turned head mirrors onto the matching feature for sculpt, mask, paint, face-group strokes and masked-transform poses. Reset local axes (under Local in Symmetry) puts the planes back on the world axes.
testers:
  - Anyone: turn a head about 15 degrees with the Gizmo, switch on X and Local, and sculpt or mask an eye; the other eye gets the matching stroke. Reset local axes goes back to the world planes, and Undo undoes the reset.
---
Branch fix/local-symmetry-frame. Mesh::localAxes (in memory only: a reopened project starts with the world axes; the saved field follows in the next change) is turned by whole-Part rotations in TransformSession and swapped by undo (UndoRecord::axes); Symmetry::frame carries it into every SymCopy (F M F^T about the Part's centre, taken in the Part's own axes). The masked-transform mirror (Gizmo, transform command with local) uses the same planes.
