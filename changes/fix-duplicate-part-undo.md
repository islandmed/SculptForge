---
fixed: **Duplicate Part** (the Parts panel, its row menu, **Duplicate folder**) is one undo step now: Ctrl+Z takes the copy (or every copy of a several-Part or folder duplicate, and the new folder) away and puts the active Part back, Ctrl+Shift+Z brings it back. Duplicate Part did not undo before.
tour: none (undo behaviour, no new control)
testers:
  - Parts panel: Duplicate with one Part, then tick two more Parts (Ctrl+click) and Duplicate, then right-click a folder > Duplicate folder. After each, one Ctrl+Z leaves the Parts list exactly as it was (names, order, folders, the active Part); Ctrl+Shift+Z brings the copies back.
---
Queue row 12-09 (found reviewing feat/parts-duplicate-mask). part_duplicate pushes ONE PartStep (Document.h: `copies`, `folderId`, `moreStashed`) in the last copy's history; Document::applyPartStep takes every copy and the new folder out and puts them back. Tests: part_duplicate_is_one_undo_step (fails on main), tests/e2e/parts_duplicate_undo.sfui. The Gizmo Ctrl+drag copy is duplicate_unmasked (a mesh step inside the Part), not this path, and was already undoable. Known limit shared with Boolean's "Make Mesh": two Part-creating steps undone back to back keep only the newest redo.
