---
whats_new: **SpaceMouse**: when a 3Dconnexion driver keeps the cap's input to itself, Preferences now says so plainly, with the one thing to do.
fixed: SpaceMouse (#110, thanks @fenixpoints): the device report called a SpaceMouse "in use" when SculptForge had only opened it, even while 3Dconnexion's driver held its input and no motion arrived. It now says "opened by SculptForge", and on macOS and Windows Preferences and the guide (Navigation > SpaceMouse) say what to do when the cap stays still. Reading the cap alongside the driver is not possible yet.
testers:
  - macOS with the 3Dconnexion driver running and a SpaceMouse: Edit > Preferences > Input > SpaceMouse shows the name, the "Opened, but no motion arrives..." line and Copy device report; paste the report. Push the cap: does the view move?
---
Design note and the shared-open question: REPORT.md in the worktree.
