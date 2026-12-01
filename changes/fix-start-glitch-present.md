---
changed: Four switches for tracing a one-frame blink of the whole UI at start-up on Windows: SF_SWAP_INTERVAL=0|1|2 (the main window's swap interval) and SF_PRESENT_FINISH=1 (wait for the GPU right after each swap), SF_PRESENT_DWMFLUSH=1 (Windows: wait for the desktop's next composition after each swap) and SF_FRAME_LIMIT_HZ=n (sleep to n frames a second). All are off by default; nothing changes for anyone who does not set them.
testers:
  - Windows with a 240 Hz display: start the app six times with and six times without SF_PRESENT_FINISH=1 (then with SF_SWAP_INTERVAL=0 alone, with SF_SWAP_INTERVAL=0 and SF_PRESENT_DWMFLUSH=1, and with SF_SWAP_INTERVAL=0 and SF_FRAME_LIMIT_HZ=240), watch the first 10 seconds with a 60 fps capture and count the frames where the 3D view shows alone.
---
Diagnostic only (the blink shows in desktop captures with no sign in the draw data or the back buffer).
