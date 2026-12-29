---
fixed: After you undo hiding some faces or masking, heavy models sculpt as fast as before again.
---
- core/Undo.cpp: undoing the first hiding or the first mask (or redoing Show All, Clear Mask) leaves no list of hidden faces and no mask, as commitHidden() and maskClear() do.
- core/Masking.h maskDropEmpty(): the same at the end of a mask stroke that rubs out the last of it, or that rubs on a model with no mask.
