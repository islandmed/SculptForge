---
added: **Set local axes from gizmo** (Symmetry > Local): for a head that is already turned (imported turned, or saved by an older version), turn the gizmo to match it (Surface, then Alt+drag a rotate ring) and click once; Local symmetry then mirrors across the head's own middle. Projects now save where each Part is (its frame), so a turned head keeps mirroring right after you reopen it.
testers:
  - Anyone: turn a head, save, reopen, switch on X and Local and mask an eye; the other eye gets the matching stroke.
  - Anyone with a model that arrives turned: Local on, gizmo to Surface, Alt+drag a rotate ring to line the gizmo up with the face, click Set local axes from gizmo; strokes now mirror onto the matching feature, and Undo takes it back.
---
Branch feat/local-axes-saved (stacked on fix/local-symmetry-frame). Mesh::frame (PartFrame: axes, origin, uniform scale) replaces the in-memory localAxes: whole-Part moves, turns and scales and Mirror update it, undo swaps it, Duplicate / Split / Merge / remesh / subdivide keep it, Append / Extract start at identity. One optional Part field "frame" (no format version change, older readers never look it up) with a reader that takes only a sane frame (axes orthonormal and right-handed, origin finite, scale finite and above 0; else the identity frame); command set_local_axes (matrix or orient), one undo step.
