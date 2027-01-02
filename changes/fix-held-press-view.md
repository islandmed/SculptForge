---
fixed: On very heavy models, a stroke begun while the last one was still being finished no longer waits for seconds when you turn the view right after it.
testers:
  - A model of 20 million points or more, a large brush: two or three quick strokes one after the other, then turn the view at once. The last stroke shows right away, where you drew it.
---
