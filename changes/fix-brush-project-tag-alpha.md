---
changed: A project's copy of a brush you already have is now tagged "project (older copy)" in the Library, with a tip
  saying yours is kept, and the status bar names the exact copy it made (for example "Mine (project 2)").
changed: When a brush's saved picture (alpha) can't be loaded any more because the image moved or was deleted, the
  status bar says so and that Save Brush Settings keeps the picture you pick next. It used to stay silent.
testers:
  - Any OS: tune a custom brush, open an older project that carries a different copy of it; Library > Custom shows "project (older copy)" after the copy's name, and the status bar names that copy.
  - Any OS: pick a picture for a brush, Save Brush Settings, move the image file away, restart: the status bar says the picture could not be loaded.
---
Follow-up to fix/brush-save-roundtrip and fix/brush-project-copy-p3 (input-26, cto p3). Rides the next train.
