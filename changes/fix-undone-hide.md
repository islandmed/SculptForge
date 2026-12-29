---
fixed: After you undo hiding some faces or masking, heavy models sculpt as fast as before again.
---
- core/Undo.cpp: undoing the first hiding or the first mask (or redoing Show All, Clear Mask) leaves no list of hidden faces and no mask, as commitHidden() and maskClear() do.
