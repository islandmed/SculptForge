---
fixed: After you undo hiding some faces or masking, heavy models sculpt as fast as before again.
---
- core/Undo.cpp: undoing the first hiding or the first mask (or redoing Show All, Clear Mask) leaves no list of hidden faces and no mask, as commitHidden() and maskClear() do.
- core/Masking.h maskDropEmpty(): the same at the end of a mask stroke that rubs out the last of it, or that rubs on a model with no mask.
- After the eraser a mask of which nothing shows (every point under half a 255th) is none; the traces go into the same undo step. Strokes that add mask, undo and redo don't ask.
