---
whats_new: **Blend across Parts** (Sculpt > Brush, off at first): smooth an appended Part into the one it overlaps. With Dynamic on, a stroke that starts on the join merges the two Parts and the seam remeshes away; with Dynamic off, Smooth rounds the join into a fillet and keeps the Parts apart. In the Classic layout it shows with **Show newer menu rows**.
added: **Blend across Parts** (Sculpt > Brush): Smooth and Dynamic strokes blend the active Part into the shown Parts it overlaps. Dynamic on: a stroke starting where another Part crosses the active one merges them into one Part (an exact union; the originals stay hidden, one Undo after the stroke brings them back), then remeshes and smooths across the seam. Dynamic off: Smooth fillets the active Part onto the other along the seam, about half the brush size wide, without merging. Off at first; saved with the preferences and the project.
testers:
  - Any OS: New sphere, Append a smaller sphere half sunk into its side. With the big sphere active, turn on Sculpt > Brush > Blend across Parts, Dynamic off, Smooth along the join: the big sphere curves up into the small one; the Parts list still has two Parts.
  - Any OS: same scene, Dynamic on, start a Smooth stroke on the join: the Parts list shows one merged Part (the two originals hidden), and the seam smooths away. Undo twice: the stroke, then the merge; the two spheres are back.
  - Any OS: switch off, Smooth on the join: as before (nothing merges, the crease stays).
tour: none (a checkbox in the Brush palette, no slide)
---
Core: core/PartBlend.{h,cpp} (field of the other shown Parts' surfaces, the fillet target, Sculptor::blendDab after Smooth dabs),
blendPartsIntoActive in core/PartBoolean.cpp (exact union only, no voxel fallback; refuses on mask/layers/hidden/micro). App:
App::blendPartsAtStroke at the stroke's start. Tests: tests/test_part_blend.cpp, tests/ui/blend_across_parts.sfui.
