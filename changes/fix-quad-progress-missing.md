---
fixed: **Quad Remesh in Clean view**: its progress shows again. Clean view hides the status bar, the only place the
  percentage showed, so a Quad Remesh started from the Quick Menu there showed no progress at all; the note at the top
  of the 3D view now shows it while it runs, then the result (Quick Remesh, Auto UV and bakes show their status there too).
testers:
  - Any OS: Shift+F11 (Clean view), right-click > Quad Remesh on a big mesh: "Quad Remesh: N%" shows at the top of the
    3D view and counts up, then the result line shows for a few seconds.
---
The status bar still shows the % in the normal layout from every entry point (Tool panel, Quick Menu in both layouts,
Command palette): all start the same job, polled once per frame (pollQRemesh). The 70% report did not reproduce at
2.6M or 5.2M triangles (2.5k and 60k quads: 5.6 s and 10 s, no step longer than 2 s near 70%); waiting on the mesh size.
