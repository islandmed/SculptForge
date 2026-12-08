---
fixed: **iPad: the app draws nothing while its window is minimised.** The first swipe up (the card shrinks to the app switcher) now
  stops drawing and saves the sculpt at once, like going to the background; the app draws again when you come back.
testers:
  - iPad: swipe up once (app switcher), swipe up again on the card to close, reopen: the model is as you left it.
  - iPad: swipe up once, then tap the card to return: the view draws again at once.
---
Window events with no pixels, minimised or hidden: no frames and no GL calls (app/WindowVisibility.h); iOS only.
