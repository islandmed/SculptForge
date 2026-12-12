---
whats_new: **iPad**: after you leave the app and come back, it fills the whole screen again; before, it could be drawn too narrow and cut off at the bottom, with black on the right.
fixed: **iPad**: after the app was minimised and brought back, the picture could stay at the portrait shape in the top-left of a landscape screen (black band on the right, the 3D view cut off at the bottom). The view is now put back to the window's own size on every frame and event, and the layout follows it.
tour: none (a fix, no slide)
testers:
  - iPad in landscape: swipe up to minimise, come back; the toolbar, shelves, timeline and 3D view reach the right edge and the bottom, no black band.
  - Same in portrait, and after turning the iPad while the app is away.
---
Cause: SDL's UIKit view-frame code swaps width and height when the interface orientation it reads is stale; seen in the owner's iPad Pro 12.9 (4th gen) screenshot, 2048 of 2732 px drawn. Flow test: tests/ui/ipad_resume_resize.sfui (window sizes change mid-run, the shell fills the window, no gap).
