---
whats_new: **Hide by shape takes what it touches**: the rectangle, lasso and circle in **Tool > Visibility** now take every face they touch, so a small rectangle on a big low-poly face hides or keeps it. **Faces: Centre inside** brings back the old rule.
tour: none (a Visibility option, no slide)
changed: **Hide / keep by rectangle, lasso or circle** (Ctrl+Shift drag): a face counts as inside when any part of it is under the shape, not only its centre, so a small shape on a big low-poly face no longer does nothing. **Tool > Visibility > Faces: Touching / Centre inside** picks the rule (Touching by default); `hide_rect` and `hide_lasso` take `touching`. Dense meshes barely change. Thanks tysoares on Discord.
testers:
  - Tool > Visibility, Select Rectangle: on a low-poly cube drag a small rectangle inside one side with Ctrl+Shift; that side stays, the rest hide. Switch to Centre inside: the drag does nothing. Ctrl+Z undoes it in one step.
---
