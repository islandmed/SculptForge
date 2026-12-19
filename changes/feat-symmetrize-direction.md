---
whats_new: **Make Symmetric both ways**: beside the button in **Tool > Geometry > Symmetry**, pick **+ to -**, **- to +** or **Last stroke**, which keeps the side you sculpted last. The choice is kept for the session.
highlight: Make Symmetric works in either direction
tour: none (a choice beside an existing button, no slide)
added: **Make Symmetric direction** (Tool > Geometry > Symmetry): **+ to -** (as before, the default), **- to +**, or **Last stroke**, which copies the side you sculpted last onto the other (until you have sculpted the Part it keeps +). It applies to every axis that is on, is kept for the session, and is one undo step; the `mirror_and_weld` command gains `sides` (one + or - per axis). Thanks tysoares on Discord.
testers:
  - Sculpt a bump on one side of a sphere, Tool > Geometry > Symmetry: **Last stroke**, then Make Symmetric: both sides have the bump. Ctrl+Z undoes it in one step.
  - Same sphere, **+ to -** and **- to +** keep opposite sides; the choice stays when you select another Part and come back.
---
Reviewers: the core already took `side`; the panel was the gap. `sides` is for Last stroke with several axes (one undo step, not one per axis).
Last stroke reads the app's lastStrokeLocal_ (the Part's own coordinates, the plane's too); another Part active or none yet -> + (a hint line says so).
