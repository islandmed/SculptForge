---
fixed: The test of the pick on an open Micro ball read past the end of a list and could crash now and then. The test only, not the app.
  Reported by @thegrasstrainer.
---
One line in tests/test_dab_pick.cpp: the neighbour lists are rebuilt after half the ball's triangles are taken away. Address sanitizer on Linux: the test
stopped 200 of 200 times before, 0 of 200 after.
