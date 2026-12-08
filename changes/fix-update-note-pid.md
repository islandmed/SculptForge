---
testers:
  - Linux AppImage or macOS app, one older version installed: Restart to update from the banner. The new version opens and stays.
  - Same moment (the first seconds of the restart): double-click a model file. It opens once, in the new version; no second SculptForge window and no lost file.
---
Follow-up to the one-copy lock hand-over of the in-app update (unreleased, so no entry of its own). The update note carries the old copy's process id; a launch counts as the update's restart only when the old copy is its parent. A file opened while the new copy waits for the lock is kept and opened once.
