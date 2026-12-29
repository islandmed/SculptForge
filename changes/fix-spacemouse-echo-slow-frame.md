---
whats_new: **SpaceMouse**: tilting the cap should no longer make the view jump closer or farther now and then on a busy computer.
fixed: **SpaceMouse**: a scroll the 3Dconnexion driver sends just after the cap is let go could zoom the view when a frame
  took long; it is now judged by when it happened. Tested with a simulated cap, not yet with the device.
tour: none (a fix, no slide)
testers:
  - A SpaceMouse with 3DxWare running, a heavy model: tilt the cap slowly, let go, many times; the view turns and keeps its distance.
---
Cause: the hold after the cap's last stir added two clocks (frame time and real time since the last read). In CI two runs
moved the camera by exactly one of the simulated scrolls. Test: tests/ui/spacemouse_slow_frame.sfui, red without the change.
What the tests cover: UI tests run in the script's time, so tests/ui/spacemouse_slow_frame.sfui shows that a slow frame no longer
counts, not that the app reads the real events' times right. The rule on those times (letting go inside a long frame) rests on
the unit test spacemouse_echo_hold_counts_from_the_events_own_time; the few lines in App that pass SDL's times to it were
only read. Nobody had the device here: answer reports with "should", not "is fixed", until someone with one has tried.
