---
fixed: **Windows N** editions: SculptForge starts again without the Media Feature Pack.
tour: none (a start-up fix, no new control)
testers:
  - Windows N or KN without the Media Feature Pack: the app starts; Timeline > Export timelapse with no ffmpeg says how to get an MP4.
---
mfplat.dll and mfreadwrite.dll are delay-loaded and checked from System32 before the first call. A check on the built programs' import table (in the test suite and in Packages) keeps a DLL that some editions lack from becoming a static import again. Not tried on an N machine.
