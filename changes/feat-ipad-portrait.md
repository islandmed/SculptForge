---
whats_new: **Portrait on the iPad, and on upright phones and tablets**: the iPad turns to portrait as well as landscape (all four ways up), and on any upright screen a tray opens as a sheet along the bottom with the 3D view keeping more than half of the height.
highlight: The iPad in portrait
added: **Portrait on the iPad** (all four orientations; the window follows the turn without losing the model, the view, the undo history or an open tray, and a stroke in flight ends as a lift would). On an upright window narrower than 1280 logical px (an iPad, a tablet or a phone held upright) an open tray is a **sheet along the bottom**, full width, with a handle strip to tap closed; the 3D view keeps at least 55 % of the height. The iPad's home indicator band stays clear of the controls.
testers:
  - iPad (TestFlight): turn it to portrait and upside down, and back, with a tray open and without; the sphere, the undo history and the tray stay, nothing is cut off.
  - Open each tray in portrait (tap the edge tab, the sheet's handle strip closes it); the sculpt stays at least half of the screen.
  - Android phone or tablet held upright: the same sheet.
---
Reviewers: tests/ui/hidpi/ipad_*.sfui, tests/test_shell_layout.cpp (shell_upright_trays_are_bottom_sheets), docs/ipad.md.
