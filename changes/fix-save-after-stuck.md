---
added: A save never waits for ever: when a stroke has not finished after a minute, it says "Not saved: the last stroke is not finished" and writes nothing. As soon as the stroke moves on, the next save waits for it and saves.
---
Belongs to changes/save-waits-for-strokes.md (new in the same release, so "added", not "fixed"): the mark a given-up save left stayed until a save passed, and every
save pressed while a stroke was still being placed waited only a tenth of a second. App::commitSolverBatch ends the mark. tests/ui/save_after_stuck.sfui; the verb
dab_hang and the value solver_batches are the test's.
