---
fixed: iPad: on a heavy model, a quick stroke with the Apple Pencil right after tapping a panel could still be lost. It now counts
  even when the lift and the next touch arrive together. The same for any pen that doesn't report hovering.
testers:
  - iPad, Pencil: open a heavy model, tap a brush and draw on the model at once, as quickly as you can. Every stroke should show.
---
