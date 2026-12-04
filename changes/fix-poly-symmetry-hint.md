---
whats_new: **Polygon mode**: the symmetry toggles (X, Y, Z, R, Local) are greyed out while Polygon mode is on, and their tooltip says why: polygon operations and moves with the gizmo don't mirror yet.
changed: **Polygon mode and symmetry**: Polygon's operations and gizmo moves of a selection don't read symmetry, so the top-bar X / Y / Z, R and Local toggles used to do nothing there without saying so. They are now greyed out in Polygon mode, with the tooltip "Symmetry doesn't apply in Polygon mode yet (operations and gizmo moves)", and work again when you leave it (their on / off state is kept). The guide's Polygon page says so. Reported by rand_gogh.
testers:
  - Any OS: Tool > Polygon > Polygon mode; the X Y Z R Local toggles in the top bar are greyed out, resting the pointer on one says symmetry doesn't apply in Polygon mode yet (operations and gizmo moves); Esc, and they work again.
---
Action::enabled on the five transform.symmetry_* actions (Shell.cpp), the reason in ui::HelpAction (Ui.cpp). Mirrored polygon operations are a queued feature.
