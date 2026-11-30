---
whats_new: **Remesh after each stroke** now works on Parts with a painted texture (it keeps the texture) and asks first on Parts with subdivision levels.
added: **Remesh after each stroke** carries a painted texture over (Keep Texture) instead of skipping the Part, and on a Part
  with subdivision levels it asks first (Freeze Levels and Proceed; Cancel is remembered for the Part). Parts with sculpt
  layers are still skipped. The Quick Remesh keys (Shift+R, N held) are unchanged: on in the SculptForge layout, a tick in
  Tool > Remesh in Classic. Requested by a member.
member_request: true
testers:
  - Remesh after each stroke on, a Part with a painted texture: a long Move pull remeshes it in the background and the texture stays; Undo is one step.
  - Same on a Part with subdivision levels: the levels dialog appears; Cancel keeps the Part and says why once; Freeze Levels and Proceed remeshes, Undo brings the levels back.
---
