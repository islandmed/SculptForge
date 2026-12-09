---
changed: **After a crash**, the next start opens a calm **Welcome back** card instead of a plain question: what happened in plain words, which project was saved (its name, when and a small picture of it), a big **Restore my work** and a quiet **Start fresh** that keeps the autosave until you next save or quit. **Details** shows the version, graphics card, memory and the last thing SculptForge did; **Show log folder**, **Copy log**, **Report it** and **Ask on Discord** sit beside it. Nothing is sent anywhere. On a phone or an upright tablet the card fills the screen inside its safe area with buttons a finger tall, and Reduce motion turns its fade off. A crash now leaves a short summary in the log: what stopped SculptForge, the last thing it did, your graphics card and driver, and the memory in use.
tour: none (the Welcome back card only appears after a crash, so there is no slide to show it on)
testers:
  - Windows, macOS, Linux: start SculptForge, sculpt a stroke, wait for the autosave (Preferences > Autosave), end it from outside (Task Manager, Force Quit, kill -9), start it again: the Welcome back card shows the project's name, the time and a picture; Restore my work opens it, unsaved.
  - Same, then Start fresh and quit normally: the next start shows no card. Same, then Start fresh and crash again before saving: the card comes back.
  - Details shows the version, graphics card and last thing it did; Copy log puts the last 60 lines of the crashed session's log on the clipboard; Show log folder opens the folder.
  - iPad and a phone, upright: the card fits inside the screen, both buttons are at least 44 pt tall, and Details scrolls when the screen is short.
  - Preferences > Interface > Reduce motion: the card appears with no fade. Enter restores, Esc starts fresh.
---
Look and wording: the card is the Quick tour's look (teal accent, pill buttons). The picture is the autosave's own thumbnail; the project name rides in autosave.sfproj.info beside it. The crash note gains `CRASH: graphics:`, `CRASH: memory:` and `CRASH: summary:` lines (Linux and Android read the memory from /proc; elsewhere that line is left out).
