---
whats_new: **Masks show on a Part with a Boolean**: the Boolean preview draws the Part's mask on the result, in every shading mode.
tour: none (a fix, no slide)
fixed: **A Part with a Boolean on showed no mask**: the Boolean preview drew its result without the active Part's mask, so masking
  such a Part looked like nothing happened (the mask was there and still held strokes back). The result now carries the
  mask, follows mask edits and a mask stroke on the base, and shows it in every shading mode as on any Part. Reported by
  tysoares on Discord (thanks tysoares on Discord).
testers:
  - Any OS: Parts > append a sphere, give it Subtract, mask the cube (Mask brush or Mask rectangle): the masked area darkens on the cut cube, in Flat and PBR too.
  - Mask stroke on the cube with Preview on: the mask shows as you draw it; Clear mask removes it.
---
Display only: the Boolean result, Make Boolean Mesh and saved files are unchanged. Test: tests/ui/boolean_preview_mask.sfui.
