---
fixed: On a very dense model the view comes back sooner when a big stroke ends: the last dabs' shading was worked out while the view waited, and those points were prepared for the graphics card twice.
---
App::StrokeSolver::loop: a second flushDraft in the closing round, after its dabs and the Kelvinlet steps, before prepareStrokeUpload. Same positions, normals, cavity terms and undo step to the bit.
Tests: test_beta_boost (0, 1, 5, 64 dabs; groups and draft strokes on and off), tests/ui/stroke_end_leaves_nothing.sfui. Frame times at 28M: owed.
