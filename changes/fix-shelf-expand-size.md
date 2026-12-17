---
whats_new: **Brush shelf**: folding the left shelf with its edge line and opening it again keeps the brush tiles and the colour picker at their size.
tour: none (a bug fix, no slide)
fixed: Folding the left brush shelf with its edge line and opening it again made the brush tiles and the colour picker come back smaller,
  and smaller again on every cycle: the fold's easing squeezed the shelf's width, and the shrink-to-fit ran on those frames and never
  grew back. The right shelf folded and opened the same way (reported by tristratos on GitHub, #278).
testers:
  - macOS or any OS: click the left shelf's edge line to fold it, click again to open it, five times; the brush tiles and the colour picker keep one size. Try a short window and Display scaling at 200 %.
---
Cause: Shell.cpp drawShelf's side-shelf fit ran while the shelf's width eased between 0 and its width.
