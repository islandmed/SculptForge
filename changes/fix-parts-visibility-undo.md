---
whats_new: **Parts**: Shift+click (or Alt+click) on an eye shows only that Part. Showing and hiding Parts is one **Undo** step, whichever way you do it: an eye click, **Alt**+click, a drag down the eye column, **Solo** or **Unhide all**. Undoing a deleted Part also makes it the active Part again.
tour: none (undo of existing Parts controls, no slide changes)
fixed: Shift+click on a Part's eye shows only that Part, like Alt+click (thanks tysoares on Discord); the eye's tooltip and the guide name both. Hiding or showing a Part (the eye, Alt+click, Solo, Unhide all, and the commands `part_visibility`, `part_solo`, `part_show_all`, `part_visibility_set`, also from the Command bar and MCP) is one undo step, like the eye column drag; Solo's memory of what was shown goes back with it. A Part named twice in `part_visibility_set` counts once. Undoing the delete of the active Part makes it the active Part again, and Redo takes it away again. After Undo took an added Part away, undoing and redoing an earlier step no longer loses it: Redo still brings it back.
testers:
  - Any OS: click a Part's eye, press Ctrl+Z: it is back. Alt+click an eye, Ctrl+Z: every Part is as it was. Solo, then Unhide all, then Ctrl+Z twice: back to the first state.
  - Any OS: delete the active Part (Delete... > Delete), Ctrl+Z: the Part is back and it is the selected one; Ctrl+Y deletes it again.
---
Core: Document::editVisibility records any show/hide change as one PartStep::isVisibility step (only the Parts that changed). PartStep::wasActive and Document::redoSwitch (+ redoSwitchBelow) let Redo find the delete step in the neighbour's history after Undo made the restored Part active. `part_visibility_set` takes an optional `opposite` list (the Command bar's Isolate is one step).
