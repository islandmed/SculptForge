---
whats_new: **Morph panel**: a **Switch** button swaps the surface with the stored Morph Target, so you can keep the original as the surface, the detailed version as the target, and bring detail back with the Morph brush.
added: **Switch** (Tool > Morph): swaps the surface with the stored Morph Target (suggested in the 2026-12 members session):
  the surface becomes the stored shape and the target becomes the shape it was. Whole Part, positions only (the mask and
  hidden faces hold nothing back, so Switch again returns exactly), one undo step, works with the Morph brush afterward.
  Greyed with a line saying why when there is no target or it was stored on a different mesh. Command `morph_switch`
  for scripts and the AI assistant.
queue: 1579662357058289827
tour: none (a button in the Morph panel, no slide)
testers:
  - Any OS: Tool > Morph > Store Morph Target, sculpt a bump, press Switch; the bump is gone. Switch again, it is back. Ctrl+Z undoes each in one step.
  - Any OS: after Switch, pick the Morph brush and stroke over the surface; it pulls toward the detailed version.
---
Member request (top fix #1 of the 2026-12 members session). Same file area as the Morph panel; no other queued branch touches it.
