---
whats_new: **Close buttons on tablets and phones** are finger sized: the X and the Close, Got it, Not now and Later buttons on the welcome window, What's New, the membership cards, the first-run notes and the update banner each take a 44 px tap, however small they are drawn.
fixed: On a touch screen (iPad, Android) the close X of the welcome window and of the first-run cards was too small to hit with a finger (the welcome window's own X took only the middle of an icon-sized square). Every dismiss control now has at least a 44 px hit area on touch layouts; mouse layouts are unchanged.
testers:
  - iPad or Android tablet, fresh install: on each first-run screen (Tuned for your machine, the membership card, What's New, the welcome window) close it with one finger tap on the X, near its edge.
---
Shared helpers in app/Ui.h (ui::DismissHit, DismissButton, TitleCloseHit); tests/ui/touch_dismiss.sfui asserts dismiss_min_px >= 44 on every first-run screen at iPad and phone sizes.
