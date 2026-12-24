---
whats_new: **Videos work on Windows without installing anything**: pick a video in **Splats > Train** and Windows reads its frames itself. ffmpeg is only a fallback now (and is used first when it is installed).
highlight: Splat videos need no ffmpeg on Windows
added: **A video for Splats > Train works on Windows with no ffmpeg.** The frames (5 a second, at most 1600 px, up to 240 of
  them) are read by Windows' own video decoder, from video files on your computer only: never audio, tags, subtitles or
  network addresses, with limits on file size (8 GB), picture size (4096 px a side) and time (2 minutes: of a longer read the frames so far are used, and the status says how many seconds). When ffmpeg is
  installed it is still used first. If Windows cannot decode the video (an iPhone HEVC `.mov` needs the free HEVC Video
  Extensions from the Microsoft Store), a "This video can't be read" window opens with the reason on top and the ffmpeg install command under it.
tour: none (a video works in the same panel, no new control)
testers:
  - Windows with no ffmpeg installed (`where ffmpeg` finds nothing): Splats > Train from capture > Video..., pick an H.264 phone video (an Android .mp4) and a 4K clip; the frames read ("Reading frames from the video (n)") and the splat trains.
  - An iPhone .mov (HEVC), with and without the HEVC Video Extensions: without them the window names the extension; with them it trains. Portrait clips may come in sideways: say so.
  - Tell us your Windows edition (Home, Pro, N).
---
A test reads a tiny H.264 clip with Windows' decoder (frame, picture-size, file-size, time and byte limits, cancel, empty, truncated and damaged files all end cleanly), and the training job runs from it with no ffmpeg.
