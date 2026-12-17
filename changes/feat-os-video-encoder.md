---
whats_new: **Export timelapse** on Windows and macOS needs nothing installed: the video is made by the system's own encoder (MP4, H.264). Linux uses ffmpeg as before.
highlight: Timelapse videos with nothing to install on Windows and macOS
tour: none (an export, no slide)
changed: **Export timelapse** makes its MP4 with the system's own H.264 encoder on Windows 10/11 (Media Foundation; the
  graphics card's encoder when it has one) and macOS (AVFoundation): no ffmpeg to install. Linux, and a Windows "N"
  edition without the Media Feature Pack, use ffmpeg as before; `SF_VIDEO_ENCODER=ffmpeg` chooses ffmpeg everywhere.
testers:
  - Windows 10/11 WITHOUT ffmpeg: Sculpt Timeline > film button > Export (1080p, 30 s): the MP4 saves, plays smoothly in the Films & TV / Media Player app and in a browser, colours as in the viewport.
  - macOS without ffmpeg: the same; plays in QuickTime and Safari.
  - Upload the MP4 to Discord and X: it plays there.
---
cto: OS APIs only (Media Foundation: mfplat, mfreadwrite, mfuuid; AVFoundation/CoreMedia/CoreVideo), no new library,
no network, no new process. Frames converted RGBA -> NV12 (BT.709 limited) in ai/OsVideoEncoder.cpp, unit-tested.
