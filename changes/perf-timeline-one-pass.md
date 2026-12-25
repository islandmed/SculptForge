---
fixed: On a very dense model the frame after a big stroke is shorter: the Sculpt Timeline went over the stroke's points twice on one processor core to note them. Now it does so once, on all of them.
---
Timeline::captureFrom: index check and bounds in one poolFor pass, fixed blocks joined in order: the same bytes in the node.
Tests: test_timeline.cpp (stored step against one point after the other, jump back and forth). Frame times at 28M: owed.
