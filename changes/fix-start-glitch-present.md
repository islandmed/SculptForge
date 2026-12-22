---
fixed: On Windows with a fast display (240 Hz, two screens) the whole UI could blink off for one frame, the 3D view alone on screen, in the first seconds after the app starts. The window now waits for the desktop's own composition after each frame instead of the graphics driver's vertical sync (SF_PRESENT_VSYNC=1 brings the old wait back). If the desktop stops pacing the window (minimised, locked screen, remote session) the driver's vertical sync takes over again for a minute.
tour: none (a start-up fix, no new control)
testers:
  - Windows, a 144 Hz or faster display, ideally with a second screen: start the app six times and watch the first 10 seconds with a 60 fps capture; count the frames where the 3D view shows alone (none expected). Then start with SF_PRESENT_VSYNC=1: the blink may come back.
  - Any Windows: orbit and sculpt for a minute; the motion is as smooth as before, and the fan and CPU use at idle are unchanged.
---
Found with sfwin captures: the blink was in 5 of 6 starts with the driver's vsync, and none in 6 of 6 with swap interval 0 plus DwmFlush (swap interval 0 alone: 3 of 6; a 60 Hz limit: 0 of 6; a 240 Hz limit: 2 of 6). The frame the app drew was always complete (SF_UI_PROBE=1: the UI is in the back buffer). DwmFlush is loaded at run time (no new link dependency). A flush that fails, or that returns at once 24 times in a row, hands the pacing back to the driver's vsync for 60 s (unit tests: present_pacer_*); Help > Benchmark and takes with vsync off run without the wait.
