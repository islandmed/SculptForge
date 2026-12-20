---
whats_new: **Make Symmetric, both sides**: **Tool > Geometry > Symmetry > Both sides (average)** blends the two sides, then mirrors the result. **Grow visible** also answers to **Ctrl+Shift+X**.
tour: none (a choice beside a button and a second key)
added: **Both sides (average)** for **Make Symmetric** (Tool > Geometry > Symmetry), beside + to -, - to + and Last stroke:
  each point moves halfway to the spot where the other side mirrors it, then the result is copied across, so neither side
  wins. The two sides may have different topology; layers, face groups and paint come along as before. One undo step.
  Thanks tysoares on Discord.
added: **Grow visible** is also on **Ctrl+Shift+X** (Classic and SculptForge keys; **Ctrl+]** still works). **Shrink visible** stays
  on **Ctrl+[**: Ctrl+Shift+S is Save As. Thanks tysoares on Discord.
testers:
  - Any OS: sculpt a bump on one side of a sphere and a dent on the other, Tool > Geometry > Symmetry > Both sides (average), Make Symmetric; the result is the same on both sides, between the bump and the dent. Undo is one step.
  - Any OS: hide part of a mesh, press Ctrl+Shift+X; one ring more is shown; Ctrl+[ takes it back.
---
Thread ids: 1583626856555618444 (loop keys), 1583627269375787108 (both sides).
