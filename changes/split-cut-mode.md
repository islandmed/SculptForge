---
whats_new: **Cut > Split** (Tool > Cut): draw a line or a shape and the faces it crosses are cut along it; what lies inside becomes a new Face group. Nothing is removed.
added: **Split mode for Cut** (Tool > Cut, `cut` with `mode=split`): the faces the shape's outline crosses are split along it and what lies inside the shape (the left of a line) gets a new Face group, one for each group it crosses. Nothing is removed and the Part stays closed.
testers:
  - Any OS: Tool > Cut > Split, Ctrl+Shift+drag a line across a sphere; Tool > Parts shows a second Face group, the triangle count rises a little, nothing is missing.
---
Request from the public queue. Tests: tests/test_cut.cpp (cut_split_*).
