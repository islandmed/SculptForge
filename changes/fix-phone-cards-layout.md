---
whats_new: **Phone-sized cards**: on a phone the membership card, What's New, the launch card and the small cards at the bottom fit the screen, scroll with a finger and keep their buttons (Become a member, Not now, Maybe later, Close) in reach. Their X is bigger on touch screens.
fixed: On a phone-sized touch window (390 x 844, 360 x 780, or a phone held sideways) the membership card, What's New and the launch card were laid out for a wider window: their X and buttons ran off the screen, and the small cards at the bottom were a narrow strip with "Not now" out of reach. They are now a single scrolling column with the buttons pinned along the bottom, all inside the window and at least 44 px. The close X on touch screens is drawn bigger (24 px across at 150 %); mouse layouts are unchanged.
testers:
  - Android phone, fresh install, upright and sideways: the membership card, What's New and the first-run notes show whole, scroll with a finger, and each closes with its X or its Not now / Close button.
---
Follows fix-touch-close-buttons (44 px tap areas). tests/ui/touch_phone_cards.sfui asserts every control filed by the cards is inside the window at 390x844, 360x780 and 844x390.
