---
fixed: New Engine: turning the view right after a stroke no longer shows holes and jagged stripes in it while the stroke is still being written onto the model.
---
- core/ScreenSculptWait.cpp packs the strokes that wait for the mesh; the mesh's vertex shader (kWaitSH) moves every drawn point by the strokes' own dabs (F1) until the mesh has them, also where the picture never showed anything. The patch cut from the picture (drawTurned) is gone.
- Clusters are culled where they are drawn (Renderer::drawnBounds). A waiting stroke of a brush with a formula of its own (ScreenSculpt::Rule) shows once it is on the mesh.
