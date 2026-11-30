---
whats_new: **Redo after undoing Make Boolean Mesh** brings the made Part back (it stayed gone before).
fixed: **Redo** after undoing **Make Boolean Mesh** (or the Boolean command that makes a Part) brings the made Part
  back, active again with its sources hidden; before, Undo worked but Redo did nothing and Edit > Redo stayed grey.
testers:
  - Any OS: two Parts with a Boolean, Parts > Make Boolean Mesh, Ctrl+Z, Ctrl+Shift+Z: the Boolean Part returns and the sources are hidden again. Repeat undo and redo a few times.
---
Cause: the made Part's undo step lives in the Part's own history, which went away with the Part when undo made the source active; redo looked only in the active Part's history. Document::awayRedo keeps that step for Redo.
