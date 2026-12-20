---
whats_new: **Gizmo keys on the scale balls**: <kbd>Alt</kbd>+drag a ball scales from the opposite side (that end stays put), <kbd>Ctrl</kbd>+drag flattens from that end (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>: from the far end), <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag inflates. <kbd>Ctrl</kbd>+drag copies with the move handles only. Rest the pointer on a handle to see what each key does. **Mirror twins** (Parts panel): link two Parts, a left and a right ear, and while Symmetry is on the Gizmo moves, turns and scales both, mirrored, as one undo step.
highlight: Clip, inflate and one-sided scale on the Gizmo; Mirror twins move together
member_request: true
tour: none (gizmo keys and a Parts panel row, shown in their tooltips)
added: **Gizmo scale modifiers**: Alt+drag a scale ball scales from the opposite side (the far end of what moves stays
  put); Ctrl+drag a scale ball clips flat along the gizmo axis (a plane comes in from that end, everything past it lands on
  it, the mask holds; Ctrl+Alt+drag from the far end); Ctrl+Shift+drag any scale handle inflates along the normals. Each is one undo step. Resting on a
  gizmo handle shows a tooltip with what Shift, Ctrl and Alt do there.
added: **Mirror twin** (Parts panel): link the active Part with another Part by name (never guessed); while Symmetry is on
  along the link's axis, a Gizmo move, turn or scale of either takes the other along as its mirror image, one undo step for
  both. Unlink ends it; saved in projects; a Mirror Copy pair shows as twins. Command `part_twin with=... axis=x|y|z`
  (`clear=true`).
changed: Ctrl+drag (and Duplicate on drag) copies only with the gizmo's move handles; Ctrl on a ring just turns.
testers:
  - Any OS, mouse: E (Scale) on a sphere; Alt+drag the X ball outward: the -X side stays still, +X stretches.
  - Ctrl+drag the Y ball toward the centre: the top is pressed flat, nothing below the plane moves; Ctrl+Z restores it.
    Ctrl+Alt+drag it: the bottom is flattened instead. Esc mid-drag puts it back.
  - Ctrl+Shift+drag the centre ball: the sphere swells; mask half first and the masked half stays.
  - Rest on any handle about a second: the tooltip lists Shift, Ctrl and Alt.
  - Two Parts (Append a sphere, move it to +X, Append another at -X): Parts panel > Mirror twin, pick the other. Symmetry X on,
    W, drag one up: both rise; one Ctrl+Z puts both back. Symmetry off: only one moves. Unlink: they move alone.
  - Pen tablet: hover a handle with the pen (tooltip), then the same drags holding Alt / Ctrl on the keyboard.
---
Threads: Discord member thread (12-14, 12-16). Gizmo to surface normal already existed (Alt+click / To Surface): now in
the guide (docs/guide/gizmo.md, "Lining the gizmo up with the surface").
