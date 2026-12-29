---
whats_new: **SpaceMouse on macOS**: SculptForge now reads the cap through the 3Dconnexion driver when it is running, so there is no need to quit the driver to sculpt.
tour: none (input device support, no tour slide)
fixed: **SpaceMouse on macOS** works alongside the 3Dconnexion driver instead of seeing no motion while 3DxWare holds the cap (part of #110).
testers:
  - macOS with a SpaceMouse and 3DxWare running: the cap moves the view, the cursor stays still, and Preferences > Input > SpaceMouse names the 3Dconnexion driver.
  - macOS without the 3Dconnexion framework: the previous SDL joystick reading still works.
---
