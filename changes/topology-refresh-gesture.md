---
whats_new: **Quick Remesh** is on in the Classic layout too: **Shift+R**, or **N** held on the model, refreshes or remeshes without opening **Tool > Remesh**. **Remesh after each stroke** now works on Parts with a painted texture and asks first on Parts with subdivision levels.
added: **One-gesture topology refresh**: Quick Remesh (<kbd>Shift</kbd>+<kbd>R</kbd>, and <kbd>N</kbd> held to refresh
  the stretched triangles under the brush or remesh the Part from the background) is on by default in the Classic layout
  as well; switch it off in Tool > Remesh > Quick Remesh. **Remesh after each stroke** carries a painted texture over
  (Keep Texture) instead of skipping the Part, and on a Part with subdivision levels it asks first (Freeze Levels and
  Proceed; Cancel is remembered for the Part). Parts with sculpt layers are still skipped. Requested by a member.
member_request: true
testers:
  - Classic layout, fresh preferences: Tool > Remesh shows Quick Remesh ticked; Shift+R remeshes the Part, Ctrl+Z undoes it in one step.
  - Hold N and drag over a long Move pull on the model: only the stretched triangles split, one undo step.
  - Remesh after each stroke on, a Part with a painted texture: a long pull remeshes it in the background and the texture stays.
  - Same on a Part with subdivision levels: the levels dialog appears; Cancel keeps the Part and says why once.
---
