---
fixed: **Alpha picker**: an image loaded with **Load image...** stays in the list after you pick another alpha (it used to disappear, and only came back when you loaded the file again). Loaded images are kept in your settings, so they are there after a restart too, until you remove one with right-click > **Remove from list** (the image file itself is not touched). Reported by _wacom.
testers:
  - Any OS: Sculpt > Alpha > Load image..., pick a PNG; pick Square; the PNG is still in the list. Click it to use it again.
  - Restart the app: the image is still listed. Right-click it > Remove from list: it goes, the file stays on disk.
---
Before: the picker listed an image alpha only while it was the brush's current alpha. Now `UiPrefs::importedAlphas` (ui.json) remembers it.
