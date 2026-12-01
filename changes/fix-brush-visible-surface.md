---
whats_new: **Visible surface only** (Sculpt > Brush, off at first): a brush moves only the surface you can see, so a stroke across an eye or the mouth no longer reaches the hidden inside of the opening. In the Classic layout it shows with **Show newer menu rows**.
added: **Visible surface only** (Sculpt > Brush): a brush skips what the model covers along the view (the inside of an eye socket or the mouth behind the lips, the far wall of a deep fold), with Symmetry too. Off at first; saved with the preferences, the project and brush files. Reported on Discord.
member_request: true
member_credit: @_wacom
testers:
  - Any OS: Human Head starter, front view, Standard brush, X symmetry, stroke down the face across an eye and the mouth. Turn on Sculpt > Brush > Visible surface only and stroke again on a fresh head: the eyelids and lips move, the inside of the eye and the mouth do not.
  - Any OS: save the project and a brush with it on, reopen; it is still on. Projects from before open with it off.
---
Core: keepVisibleSurface (Sculpt.cpp), one ray per candidate vertex to the camera eye (DabParams::eye), only with the option on; fused batching is skipped with it. Covers dabs, recipes, Move/Grab. Not Micro levels, Kelvinlet grabs, nor other Parts.
