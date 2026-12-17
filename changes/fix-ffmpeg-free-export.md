---
whats_new: **Export timelapse** without ffmpeg now shows the steps for your computer: the install command with **Copy command**, **Pick ffmpeg** for a copy you already have (no settings or variables), and **Check again**, which starts the export.
tour: none (a dialog that appears only when ffmpeg is missing)
fixed: Export timelapse when ffmpeg isn't installed: instead of an error telling you to set SCULPTFORGE_FFMPEG, a dialog
  gives the steps for Windows, macOS or Linux (PowerShell's winget command, now `winget install -e --id Gyan.FFmpeg`, which
  no longer stops at "multiple packages found"), a **Copy command** button, **Pick ffmpeg** to choose an ffmpeg you already
  have (such as ffmpeg.exe in an unzipped download; SculptForge checks it is ffmpeg and remembers it, also for scan to
  splat videos) and **Check again**, which goes on with the export you chose. No restart needed.
testers:
  - Windows without ffmpeg: Sculpt Timeline > film button > Export. The dialog shows the PowerShell command; Copy command, paste in PowerShell, Enter; when winget finishes, Check again: the timelapse renders and saves.
  - Any OS: download a static ffmpeg zip, extract it, Pick ffmpeg (ffmpeg.exe in its bin folder): the export starts at once. Restart the app: export again, no dialog.
  - Pick a file that isn't ffmpeg (a text file, ffprobe): it is refused in words, the dialog stays open.
---
Option A (a built-in encoder) and Option B (a pinned download) are designs in the branch's REPORT, not in this change.
