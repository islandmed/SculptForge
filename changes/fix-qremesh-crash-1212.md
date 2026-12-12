---
fixed: **Quad Remesh** from the console, a script or an AI tool (the `qremesh` command) no longer freezes the window for the
  whole run: on a big Part (about 600k triangles) it took minutes with the window not answering, and quitting it then
  left nothing in the log. It now runs in the background like the Quad Remesh button, with progress, **Cancel** and the
  status line, and the Part stays as it was when it fails or is cancelled. A failure inside the remesh (no memory, a failed
  check) is reported as an error instead of ending the app, and the log now says when a command has held the window for
  more than 10 seconds ("still running after N s").
testers:
  - Open a dense Part (500k+ triangles, ideally with open holes and a few duplicate triangles), run `qremesh target=30000 fill_holes=true keep_original=true` from the console: the window keeps drawing, the status shows the percentage, Cancel (Tool > Geometry > Quad Remesh) stops it and the Part is unchanged.
  - Let it finish: the result and the hidden "Original" Part appear, one undo step brings the Part back.
  - Help > Show the log: a run that is still going after 10 s has a line "The window is held by ... still running".
tour: none (a fix)
---
The live and console command ran the whole remesh on the UI thread.
