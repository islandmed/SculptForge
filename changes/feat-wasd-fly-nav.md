---
whats_new: **Fly through the scene**: tap **Ctrl+Shift+F** (rebind it in **Edit > Preferences > Navigation**), then W A S D move, Q / E go down and up, the mouse looks around, the wheel sets the speed and Shift is faster. Esc or a click lands.
highlight: Fly through the scene with W A S D
added: **Fly** navigation (Ctrl+Shift+F, rebindable in Preferences > Navigation > View keys): W A S D fly along the view, Q / E down and up, the mouse
  turns the view about the eye, the wheel sets the speed, Shift is four times faster. Tap the key to start and press it again, Esc or click to land, or
  hold it to fly only while it is down. The keys are the flight's alone while flying, by position on the keyboard (any layout). Landing makes the
  surface in the middle of the view the orbit centre. Perspective view only: with Orthographic on it says so and stays off.
testers:
  - Any OS: Ctrl+Shift+F, fly with W A S D and Q / E, look with the mouse, wheel for speed, Shift for fast; Esc lands, then orbit and check it turns about the middle of the view.
  - Any OS: hold Ctrl+Shift+F for a second while moving, let go; the flight ends. Outside a flight, W A S D Q E do what they did.
  - Laptop trackpad and a pen: the pen's hover does not matter, a click lands the flight.
---
Reviewer notes: no stroke or draw code touched (camera only), so no bench; the pure movement maths is tests/test_fly_nav.cpp, the keys and modes tests/ui/fly_nav.sfui.
