---
changed: The new engine for heavy models no longer has a switch: it is simply how SculptForge sculpts. If SculptForge crashes while it is in use, the next session goes without it and the one after has it back. A second crash in a row keeps it off until you update SculptForge or the graphics driver, and the status line says so.
---
- Gone: the button on the view, the box in Preferences > Performance, the action perf.picture_strokes (a key set for it does nothing) and the setting `pictureStrokes`: a file of an older version with it off doesn't keep it off.
- App::rollBackPictureStrokes: `pictureCrashedOnce` until a session that used the engine closes; `pictureOffFor` = version and OpenGL renderer + driver at the second crash.
- App::sayPictureOff: said after the start's own first model, and once more at the first stroke that goes the slower way; short enough to be shown whole.
- SF_SCREEN_FIRST=1 / 0 (tests) is read as it is now, not once.
