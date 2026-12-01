---
whats_new: "**Frozen views**: **View > Frozen views > Stamp view** freezes the current view as a picture at the edge of the canvas; turn the model and stamp again to compare angles side by side. **Clear all** removes them."
highlight: Frozen views to compare angles
added: "**Frozen views** (View > Frozen views): **Stamp view** freezes the current view as a flat picture down the canvas edge; turn and stamp up to four, the oldest goes. Pictures only (at most 640 px on a side, about 2 MB of graphics memory at most each, no mesh memory), not editable, never in renders, exports or saved projects. **Clear all** removes them."
testers:
  - Any OS: View > Frozen views > Stamp view; orbit; stamp again. Both pictures stay at the right edge while the model turns; a fifth stamp replaces the oldest; Clear all empties them; strokes on the model still work.
---
Reuses the Behind-mode reference draw path (locked, unsaved, in App::viewStamps_ beside doc_.references).
