---
whats_new: **What's New** reads better on a new install: cards without a picture show their words alone instead of an empty picture tile, the **Read more** and **Try it** labels are dark on the orange (white was 2:1), and the window's pieces always stay inside it.
fixed: What's New cards of a release with no pictures drew a row of placeholder tiles; they are now words alone, and the card is only as tall as they need. The check on the picture files (`ui_whats_new_fresh`) fails when a picture a card names does not load.
fixed: The Read more and Try it buttons on the orange had white labels at about 2:1 contrast in the Classic look; the label is now whichever of near-black and white reads better on the button and its hover (4.5:1 or better in every look).
fixed: "Memory is tight" showed in the status bar on a blank scene right after a first start: the memory guard counted the first run's own measuring as a computer short of memory. It now waits for the measuring and 20 seconds after it; real memory pressure after that still steps the tier down.
fixed: What's New's window was see-through for a frame while it faded in, so the 3D view's sphere showed through its hero and cards (a flicker, seen on Windows). The window is solid from its first frame; only the dim behind it and its contents fade.
testers:
  - Windows, fresh install (no data folder): start the app. What's New shows its cards as words, with no empty picture tiles; Try it / Read more is readable; at 1366 and 1920 wide nothing is cut off on the right.
  - Watch What's New open (a phone video at 30 fps will do): no ghost of the sphere through the window at any frame.
  - Same start: the status bar does not say "Memory is tight" on a blank scene. Fill memory with other programs: it still does.
---
Window sizes checked: 1366x768, 1920x1080, 800x1280 (the ui_whats_new_fresh test); fresh HOME/APPDATA.
