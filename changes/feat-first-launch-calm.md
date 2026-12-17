---
whats_new: **A calmer first start**: a new install opens straight on a lit clay sphere with the Clay brush in hand, no welcome window in front. One small bar asks once whether you are new to sculpting or have sculpted before (the latter offers the Classic sculpting keys or Blender keys in one tap), and **New here? Your first sculpt (10 min)** sits beside the how-to line. **Help > Getting started** opens the welcome any time.
tour: none (a first-start flow, no slide)
added: **Calm first start**: a new install no longer opens the welcome. It opens on the scene with the brush ready; the machine note and the membership card wait until the first moves (turn, zoom) are learned. One non-blocking bar, once, asks "Where are you starting from?": **New to sculpting** (also Esc, the close, or no answer for two minutes) keeps the how-to line and its **New here? Your first sculpt (10 min)** button; **I've sculpted before** hides the line and offers **Classic sculpting keys**, **Blender keys** or keep the current keys (never switched silently). The answer is kept in ui.json and changes in Edit > Preferences > Interface > Starting point. The welcome is now **Help > Getting started**. A new install also starts with three soft lights (key, fill, rim) and the Clay brush, which lays a readable ridge where Standard raised a faint one; an existing install keeps its look and brush. In all 10 languages.
testers:
  - Fresh settings folder: no welcome; the sphere, the how-to line with its lesson button, and one small bar above it. Drag on the sphere with the bar up: it sculpts, the bar hides during the stroke.
  - Press Esc (or the close button): the bar is gone and never comes back after a restart; the how-to line stays. Turn and zoom by hand: the machine note ("Tuned for your machine") then shows.
  - Fresh folder again, "I've sculpted before": Classic sculpting keys, Blender keys or Keep SculptForge keys; the keys change only when you tap one. Edit > Preferences > Interface > Starting point switches back.
  - Help > Getting started opens the welcome. iPad landscape: the bar's buttons are finger sized and clear of the shelves.
---
The flow tests first_five*.sfui now start at the scene with 0 steps before the first stroke (budget lowered in tools/ci/first_five_budget.json);
first_launch_calm.sfui and first_launch_calm_esc.sfui cover the bar, the keys offer, Esc, the hint button and the machine note's order.
On Android the welcome still shows on the first start: it carries the one-network-request disclosure (update check) until that moves to a note of its own.
