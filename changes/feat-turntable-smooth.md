---
whats_new: **Smoother turntables**: **Material > Still Render > Turntable...** now saves one MP4 video (30 or 60 fps) or PNG frames, turns in 3 degree steps by default (120 frames) with a little motion blur, and keeps the same noise on every frame so playback is smooth.
highlight: Smooth turntable videos
tour: none (a Still Render option, no slide)
changed: **Turntable** (Material > Still Render): 120 frames by default instead of 36 (pick 60, 120 or 240 under **Length**), one-click **MP4 video** at 30 or 60 fps next to **PNG frames**, **Motion blur** on by default (each frame's samples are spread over half a frame's turn), and the same sample pattern on every frame so the grain doesn't crawl. The loop closes exactly. The Turntable options show an estimated time from the last turntable, and the window shows the time left. `still_render` gains `mp4`, `fps` and `motion_blur`; `frames`, `turntable_samples` and `folder` work as before (default frames 120).
testers:
  - Desktop: Material > Still Render > Turntable... with MP4 video at 30 fps, choose a file; play it in a loop: the spin is even and the loop point has no hitch.
  - Phone or tablet: Turntable... saves PNG frames in the app's folder (no video there without ffmpeg).
---
This note is for the release notes only.
