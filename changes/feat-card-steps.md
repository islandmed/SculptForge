---
fixed: Elastic Grab follows the pen at full speed on very heavy models: the graphics card draws the drag and the model takes it in one go when you lift the pen.
tour: none
---
- A long drag stays as quick as a short one: its first part goes onto the model while the pen goes on.
- With a mask, hidden faces or a falloff option the drag still moves the mesh as it goes.
- Lifting the pen in the middle of a long drag puts it on the model sooner.
- Lifting the pen after a drag on a very heavy model no longer holds the picture for a moment.
- Move over a fully masked area costs nothing any more: it sent the same points to the graphics card in every frame.
- A second drag with Elastic Grab shows at once, even while the model is still taking in the first.
