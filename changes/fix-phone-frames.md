---
whats_new: **Phone scans need no ffmpeg**: the phone cuts your scan video into photos before sending, so training a splat from a phone-link video works without installing anything on the computer.
fixed: **Splat from a phone-link video**: a video sent from the phone link needed ffmpeg on the computer, which Windows and macOS don't have; the phone page now sends JPEG frames (5 a second, at most 240) instead, and the video itself only when that phone's browser can't read it.
testers:
  - iPhone (Safari) and Android (Chrome): File > Capture from phone, Scan an object, record or choose a 20-30 s video. The button counts "Preparing frames n of N..." and then sends photos (Captures/<time>-splat/ holds frame_0001.jpg ...). Does it start training with ffmpeg not installed on the computer (Windows without winget ffmpeg is ideal)? How long did the preparing take on your phone?
  - A phone video in HEVC (iPhone default, Android "high efficiency"): same check; if "Preparing" ends at once and the whole video is sent instead, tell us the phone and browser.
---
The page only reuses the existing upload endpoints; the computer reads the JPEGs as a photo folder.
