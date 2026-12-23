---
whats_new: **Custom alphas are remembered**: a picture you pick as an alpha stays the brush's alpha after a restart or an update, with its Roll, angle and tiling, without Save Brush Settings.
tour: none (a fix, no slide)
fixed: A custom picture alpha was forgotten at the next start unless Sculpt > Brush > Save Brush Settings was pressed. Picking a picture (Load image..., the library's or a pack's) now keeps it for that brush at once together with its alpha options (Roll, angle, tiling), also when changed after the pick, and picking another alpha replaces it; the status line says "Alpha 'name' kept for this brush". Imported alphas stay in the Alpha list when you switch to another alpha, and a saved picture that can't load says so (both from earlier versions). Suggested in the 2026-12 members session; reported by _wacom and Rand_Gogh.
testers:
  - Sculpt > Alpha > Load image..., pick a picture, quit and start again: the brush starts with that alpha.
  - Pick Square after the picture, quit and start: the brush starts with Square (the last pick wins).
  - Move the image file, start again: the status line says the saved picture could not be loaded.
---
