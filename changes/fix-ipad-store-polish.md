---
changed: **iPad and Android top bars**: the full-screen app no longer draws the desktop minimise and close buttons (there is no window to minimise or close). The tool row under it keeps room for its readouts (Size in px and in the model's unit, Intensity) and, when the window is still too narrow, the last items (Dynamic, symmetry) fold behind a labeled **More** button instead of being cut off. The brush shelf fades at an edge that has more brushes to scroll to.
tour: none (layout fit, no new control)
testers:
  - iPad (any size, both ways up) and an Android tablet: the top bar shows the cube, name, menus and search with no "—" or "X" at the right. Desktop: both buttons are still there.
  - 13-inch iPad: the row under it reads Sculpt, tools, Add / Sub, Size with its px and mm, Intensity, then More. Tap More: Dynamic and the symmetry buttons are in a row, each works. Turn the iPad: the row refits, nothing is cut mid-word.
  - Brush shelf at the bottom: with more brushes than fit, a soft fade shows at the edge with more behind it, and drags or scrolls to them.
---
Brief: fix/ipad-store-polish (store-shots-53 found it in the CI iPad simulator shot). Shell.cpp: windowButtons = !touchLayout() in both title bars (drawTitleStrip, drawStatusBar), so a UI test's touch_display hides them too; drawShelf top shelf: slider minimum width from the longest readout, topShelfFold_ (hysteresis by topShelfFoldNeed_) behind a More pop-over; bottom shelf edge fade. Test: ipad_top_bar.sfui (1032 pt and 11-inch widths). Edge grabbers untouched.
