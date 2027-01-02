---
fixed: On heavy models Undo right after a stroke on a sculpt layer no longer waits for the stroke to finish: it is gone at once, as without layers.
---
- Sculptor::keepPlaces(): with layers a stroke's record holds the layer's offsets; where its points were is kept beside it until the stroke is with the renderer, so takeBack() gives every bit back.
- Counted in PictureMemory (Kind::Places, 12 bytes a point the stroke moves). No room for it: Undo waits as before, and the log says why.
