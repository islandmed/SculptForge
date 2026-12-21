---
whats_new: A new install now opens with a choice: **Classic** or the **2027 preview**, each with a picture of what it looks like. One click picks; **Preferences > Interface** switches any time.
tour: none (the first start's card, not a tour slide)
added: **Pick your interface** on the first start: a new install shows one card with a real picture of **Classic** and of the **2027 preview**
  (the 2027 preview is highlighted and tagged Suggested). A click or a tap picks, Esc keeps the highlighted one, and nothing blocks sculpting; the
  "Where are you starting from?" question follows. A card left unanswered never changes the layout under the pen: somebody who has sculpted past it keeps the interface
  they are in. A line under the pictures says where to change it later. **Preferences > Interface** now has an
  **Interface** row (Classic / 2027 preview) in front of Language; the **Experimental** entry works as before. Existing installs are not asked: they are switched to 2027 once, with the way back (feat-mobile-2027). Works on desktop, iPad and phone sizes.
testers:
  - Any OS, a fresh settings folder (or a new user): start SculptForge; the card shows two pictures, 2027 preview highlighted. Click Classic; the Classic look comes back and the question below appears. Restart: it is not asked again and Classic stays.
  - Same again, clicking the 2027 preview (or pressing Esc): the 2027 preview stays after a restart. Preferences > Interface > Interface switches either way.
  - iPad and phone: both pictures fit side by side, a tap picks, a finger still sculpts with the card up.
---
Pictures are assets/start/pick-*.png, made from the live interface by tools/start-pick/capture.sh (re-run when the 2027 layout changes).
