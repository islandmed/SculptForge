---
whats_new: **Preferences > Performance on Micro levels**: Background Preview, Keep Strokes Editable and Fast Upload no longer refuse a Part with hundreds of millions of fine triangles for memory it doesn't take.
tour: none (a fix, no slide)
fixed: **Performance settings on Micro levels**: the memory check counted every fine triangle as a full one ("needs about 300 GB" at 1.8
  billion). It now uses what a Micro level really takes. A setting that doesn't fit is grey, with the reason under it, and Background Preview
  says when it does nothing on the Part you have.
testers:
  - Open a Part with a Micro level, then Preferences > Performance; the memory in a "Not now" line looks right for your computer.
---
