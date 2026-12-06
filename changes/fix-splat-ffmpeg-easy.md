---
whats_new: **Videos for splats say how to get ffmpeg**: when ffmpeg is missing, a window gives the exact install command for your computer with a Copy button, Check again (no restart) and a way to use a folder of photos instead.
fixed: **Splat training from video**: starting a video without ffmpeg only said "install it". A window now names the command for this computer (Windows: winget install Gyan.FFmpeg, macOS: brew install ffmpeg, Linux: your distribution's package) with Copy command, Check again and Use a folder of photos instead; the guide no longer says ffmpeg is usually installed.
testers:
  - Windows without ffmpeg: Splats > Train from capture > Video..., pick a video; the window shows the winget command. Run it, click Check again: training starts without restarting SculptForge.
  - Any OS: with ffmpeg missing, click Use a folder of photos instead and pick a photo folder; it trains.
---
Windows finds the winget install through its package folder, so no PATH change or restart is needed.
