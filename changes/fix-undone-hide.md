---
fixed: After you undo hiding some faces, heavy models sculpt as fast as before again.
---
- core/Undo.cpp: undoing the first hiding (or redoing Show All) leaves no list of hidden faces, as commitHidden() does.
