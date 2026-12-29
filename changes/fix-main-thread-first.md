---
fixed: On Windows, the view and the panels stay smoother while a stroke is still being worked into a heavy model.
tour: none
---
- ThreadPool: the thread that draws goes before the pool's workers on Windows (THREAD_PRIORITY_HIGHEST); at the same priority a stroke laid on every core kept it off the processor for up to 20 ms. SF_DRAW_FIRST=0 to compare.
