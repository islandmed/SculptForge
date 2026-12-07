---
fixed: In-app update: the new version no longer hands over to the old one that is still closing, so Restart to update works again (reported on Linux).
testers:
  - Linux AppImage or macOS app, one older version installed: Restart to update from the banner. The new version opens and stays; no "didn't start, so this version was kept" message.
  - Any OS: start SculptForge, then start it again; the first window comes to the front and the second launch ends (as before).
---
In the new version only. Updating from 0.15.6, 0.15.7 and 0.16.0 works with it. Windows installs are not affected (a helper starts the new version after the old one has ended).
