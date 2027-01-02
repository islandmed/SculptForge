---
fixed: With several strokes still being finished, the next stroke's first dab no longer goes through all of their dabs again before it shows.
---
- A new picture stroke takes the point grid of the one before (ScreenSculpt::beginOn) instead of laying an empty one and replaying every earlier dab. Same point spacing and same mirror only; anything else is done as before.
- The grid is moved, not copied. The stroke it came from lays one of its own again if it is ever asked, its own dabs in it.
- Same mesh to the bit, on 1, 2 and 8 threads (tests/test_screen_sculpt_waiting.cpp, _again.cpp, _ahead.cpp).
