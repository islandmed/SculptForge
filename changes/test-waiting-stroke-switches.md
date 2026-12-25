---
tour: none (a bug fix; no slide)
fixed: Esc while a stroke is still being finished keeps saying what it cancelled.
testers:
  - Any OS, a heavy model: draw two strokes quickly, press Esc at once. The status line says the queued commands were cancelled.
---
The "Finishing stroke" line is cleared once nothing waits, without also clearing the line Esc writes. Also new tests: Undo, Save, New, closing and another Part keep a waiting stroke.
