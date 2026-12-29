---
whats_new: **SpaceMouse**: tilting the cap no longer makes the view jump closer or farther now and then on a busy computer.
fixed: **SpaceMouse**: a scroll the 3Dconnexion driver sends just after the cap is let go could zoom the view when a frame
  took long; it is now judged by when it happened.
tour: none (a fix, no slide)
testers:
  - A SpaceMouse with 3DxWare running, a heavy model: tilt the cap slowly, let go, many times; the view turns and keeps its distance.
---
Cause: the hold after the cap's last stir added two clocks (frame time and real time since the last read). In CI two runs
moved the camera by exactly one of the simulated scrolls. Test: tests/ui/spacemouse_slow_frame.sfui, red without the change.
