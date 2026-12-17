---
tour: none (a fix, no slide)
fixed: Opening one of SculptForge's recovery copies (**Autosave**, **Autosave (previous session)**, an AI-replaced scene) now
  gives untitled work: **Save** asks for a name, so what you save is no longer replaced by a later autosave.
testers:
  - Any desktop OS: with an **Autosave** entry in **Library > Snapshots**, open it, press Ctrl+S: a Save As window appears.
  - In that window pick `autosave.sfproj` itself in the settings folder: it is refused and the window comes back.
---
tests/test_recovery_files.cpp and tests/recovery/check_recovery_card.py (`copies`, the real app, Linux).
