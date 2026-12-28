---
changed: The new engine now also sculpts on heavy models made of several Parts, and on Parts you have moved, turned, scaled or mirrored. A Part in front stays in front while you paint.
---
- app/ScreenFirstParts.cpp: the stroke works in the active Part's own space (App::partCamera); every way to place a Part is even, a damaged file's uneven placement stays with the brush as before.
- Renderer::activeDepth: with other Parts in the view the press draws the active one's depth by itself, so the pen finds it under them as it always did; the picture keeps what is nearer.
- With X-Ray, a Boolean cutter shown see-through or an active Part of glass, several Parts still go the way they did.
- A linked, mirrored or array copy shows the stroke when it is on the mesh, not while the pen draws.
- UI tests: `interactive_strokes picture` lets a script really paint on the picture; expect_value picture_strokes_laid counts.
