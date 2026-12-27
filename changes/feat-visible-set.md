---
fixed: Move with Visible surface only no longer freezes the window when you press down with a big brush on a very heavy model. The cursor shows that it is working, and the model follows as soon as it is ready.
tour: none
---
- What the brush sees is worked out off the main thread; a lift, a save or the next stroke meanwhile waits behind it and loses nothing. Undo or Esc before it is ready drops the move.
- The model holds still until then: under a second in most views of a 28 million triangle model, several seconds in some (a very big brush over a figure seen flat from above).
