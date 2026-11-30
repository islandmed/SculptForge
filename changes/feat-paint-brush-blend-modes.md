---
whats_new: **Paint blend modes**: **Blend** in Sculpt > Draw & Tablet sets how the Paint brush's colour mixes with what is there: Multiply, Screen, Overlay, Add, Darken, Lighten and more, or Erase. Each brush keeps its own.
highlight: Paint brush blend modes: Multiply, Screen, Overlay, Add and more
added: **Paint blend modes** (**Sculpt > Draw & Tablet > Blend**): the Paint brush, and sculpt brushes with Rgb on, mix their colour with the colour already there by the same maths as paint layers (Normal as before, Multiply, Screen, Overlay, Soft Light, Add, Subtract, Darken, Lighten, Difference), plus Erase. Works on vertex paint, paint layers and painted textures. Kept per brush (Save Brush Settings stores it) and in the project; scripts use `brush_paint_blend`.
testers:
  - Windows, a Part with vertex colour: pick the Paint brush, set **Blend** to Multiply, stroke over a lighter colour; it darkens. Screen lightens, Erase goes back to white.
  - Add a paint layer, paint Normal, then stroke over it in Multiply; the layer's own colour darkens, and where the layer is empty the colour goes down as picked.
  - Pick another brush, then back: each keeps its Blend. Restart after Save Brush Settings; it is kept.
---
Design: one shared function (blendedPaintColor in core/PaintLayer.cpp) used by paintVertex and the texture painter; the layers' blendColors does the maths.
