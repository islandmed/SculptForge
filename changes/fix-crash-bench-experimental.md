---
whats_new: The experimental **Performance** settings now check there is memory for them, switch themselves back off if SculptForge crashed with them on, and a crash or a hang leaves more in the log.
tour: none (settings and the log)
fixed: **Preferences > Performance**: **Keep Strokes Editable**, **Background Preview**, **Fast Upload** and **Fast Big Brushes** are
  checked against the scene and the free memory before they turn on, and again once a second while they are on. A scene too big for
  the memory leaves them off, with the reason on the status line ("Not turned on: ..."), or switches them off for now and back on
  when there is room. A setting you turn on stays "on trial" until a session closes normally; if the next start finds the last
  session did not close, the trial's settings are turned back off and a note says so (**The last start crashed**), with **Restore**
  (also in Preferences > Performance; one that no longer fits stays off and says why). A phone or tablet ending the app in the
  background is not taken for a crash.
added: The log (Help > Open log folder) says more when SculptForge ends badly: where a crash happened (address, thread, the program's
  build id for AppImage builds, whose backtrace has no names), a note when the program quits through `exit()` before closing, a
  `STALL` line with the main thread's stack when the window stops drawing for a while (a hang that ended in a Force Quit), and the
  last memory figures (`sculptforge-vitals.txt`, kept in the log) when it ended from outside with no note.
testers:
  - Any OS, 16 GB or less free memory: build a head to a very high subdivision level and try to turn on Keep Strokes Editable in Preferences > Performance; it stays off and the status line says why.
  - Turn on Fast Upload, then force-quit SculptForge (kill -9 or the task manager) and start it again: a note along the bottom says the last start crashed and Fast Upload was turned back off; **Restore** puts it back.
  - Quit normally with a setting on and start again: no note, the setting is still on.
---
Found when the app vanished with all four on and the benchmark run again on a 33M triangle scene.
Root cause of the vanish is not established: no signal reached the crash handler (no note in the log, no core dump: an exit
without a catchable signal, or SIGKILL), no OOM in the journal, and neither the benchmark CLI nor the same four settings on a
smaller scene reproduced it. This branch makes the next one leave evidence and keeps the settings away from unsafe memory.
