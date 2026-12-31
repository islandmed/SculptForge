---
fixed: On heavy models, Standard and Clay show a slow pen's stroke closer behind it, most of all with a large brush.
---
- App::pictureParts: a step on the picture was five parts at the most (4.5 px at brush 150, whatever the pen's speed); now about a pixel a part (picturePartsOf, StrokePath.h).
- The parts only show: ScreenSculpt::pen lays whole dabs, and the mesh gets the same ones to the bit.
- Of the parts that wait at once, only the newest is run (DabQueue::popFolded): a frame costs one call a whole dab and one for the tip.
