---
whats_new: **Wacom Intuos Pro on Linux (Wayland)**: a fix for short strokes that went missing. We haven't tried it with a
  real pen ourselves, so please tell us how it goes.
tour: none (a fix, no slide)
fixed: On Linux with Wayland, strokes could go missing with pens that go on reporting a hover distance while they touch,
  such as the Wacom Intuos Pro. They should now all start. Checked with simulated pen events; we haven't tried this
  version with a real pen, so please tell us how it goes (#280, thanks @sashokbg).
testers: Wacom Intuos Pro on Linux (Wayland): 20 short strokes, lifting between them, all draw. A hard stroke, then a very light one: the light one has no heavy blob at its start. Press harder and lighter within a stroke: the width follows. A Bamboo or another pen, and X11: as before.
---
- Cause: SDL 3.4.18's Wayland code makes a tablet frame's pressure 0 when the frame has a hover distance above 0, and SDL sends only changes: with a pen that keeps reporting a
  distance while it touches, the app got no pressure for the whole stroke and waited for one until the lift. cmake/SdlWaylandPen.cmake puts SDL's own later fix (d424cb93d on its main)
  into the SDL we fetch, and leaves out a distance in every frame of a touch. tests/sdl_wayland_pen.c runs SDL's handlers before (no pressure event) and after (every one).
- A system's SDL (Arch package) has no such fix yet: PenPressureTracker sees a distance above 0 that no pressure set back, and starts the stroke after 3 touching motions, or at a tap's
  lift, at pressure 0.25 until a real sample comes. Never with the last stroke's pressure; a real 0 on the tablet and a hovering pen draw nothing. Linux only (holdLostZero); Android's
  pens report no distance; Windows, macOS, mouse, touch and Classic pen timing are as they were.
- Troubleshooting details: "Hover distance while touching" and "strokes begun without pressure".
