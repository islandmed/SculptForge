---
changed: **Android and tablet top bars**: the full-screen app no longer draws the desktop minimise and close buttons (there is no window to minimise or close). The tool row under it keeps room for its readouts (Size in px and in the model's unit, Intensity) and, when the window is still too narrow, the last items (Add / Sub, Dynamic, symmetry) fold behind a labeled **More** button instead of being cut off. The brush shelf fades at an edge that has more brushes to scroll to.
tour: none (layout fit, no new control)
testers:
  - A tablet and a phone (upright and on its side): the top bar shows the cube, name, menus and search with no "—" or "X" at the right. Desktop: both buttons are still there.
  - A large tablet: the row under it reads Sculpt, tools, Add / Sub, Size with its px and mm, Intensity, then More. Tap More: Dynamic and the symmetry buttons are in rows, each works. Turn the tablet: the row refits, nothing is cut mid-word.
  - A phone: the row ends in More; tap it and every button is whole, inside the screen and clear of the edge tabs.
  - Brush shelf at the bottom: with more brushes than fit, a soft fade shows at the edge with more behind it, and drags or scrolls to them.
---
Found in a simulator shot of a big tablet. Shell.cpp: windowButtons = !touchLayout() in both title bars (drawTitleStrip, drawStatusBar), so a UI test's touch_display hides them too; drawShelf top shelf: slider minimum width from the longest readout, topShelfFold_ (hysteresis by topShelfFoldNeed_) behind a More pop-over (rows per group, clamped inside the screen and clear of the edge pills); bottom shelf edge fade. Tests: the big-tablet top-bar script (two sizes, both ways up) and android_top_bar_{phone,phone_landscape,tablet}.sfui at real Android densities. Edge grabbers untouched.
