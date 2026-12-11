---
changed: **Folded panels leave a thin edge grabber**: a folded shelf or Tool panel now keeps a slim accent grabber on the window edge (about 12 px, dots and a small arrow) instead of the wide "Show tools" / "Show panel" buttons, so a fully folded window gives the model all its room; the grabber widens a little under the pointer, its tooltip says what it brings back, and a click or a pull toward the middle of the model opens the panel.
tour: none (the same fold tabs, quieter when folded)
testers:
  - Desktop: fold the right bar, the Tool panel, the left shelf, the top and the brush row. Only thin orange grabbers with dots and an arrow stay on the window edges; none sits on another. Hover one: it widens a little and the tooltip says "Show tools" or "Show Tool panel". Click it, or drag it toward the middle of the model: the panel is back. A stroke that ends next to a grabber is still a stroke.
  - Edit > Preferences > Interface > Menu size > Compact: the grabbers are still there and still open their panel.
  - Phone or tablet: unchanged (the pill keeps its finger-size target).
---
Owner 12-10 ("the show tools things stick way out too far when everything is collapsed", then "thin edge grabber, dont impede the workspace", "I dont need to see the words, the edge will imply that you can move it"). Shell.cpp drawShelfHandles: the folded chips become thin grabbers (grabberAcross 12 px, grabberAlong 64 px, a 4 px widen under the pointer, softly eased, reduceMotion: at once); a rail and a tray grabber on one edge stack with a gap. Hit area is the grabber only. The words stay as the tooltip (the owner's call). Test: shelf_chips_slim.sfui at 1440 and 2880 (reach, overlaps, a stroke beside a grabber, pull to open, Compact).
