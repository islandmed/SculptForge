---
fixed: <kbd>Ctrl</kbd>+drag beside the model now clears the mask with the Blender keys, and with **Start strokes off the model** on.
testers:
  - Preferences > Input > Style: Blender. Mask part of a sphere, then hold Ctrl and drag a box on the empty background: the mask clears, Ctrl+Z brings it back.
  - With nothing masked the same drag still zooms.
  - Turn on Start strokes off the model (Shift+L), mask something, Ctrl+drag on the background without touching the model: the mask clears.
---
Ctrl+drag over empty space did not clear the mask (reported in the community, Blender keys): it zoomed or unmasked.
