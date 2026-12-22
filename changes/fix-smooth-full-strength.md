---
fixed: **Smooth** at high Intensity now takes out detail that used to stay however long you smoothed: above 50 it also reaches wider bumps and noise, so at 100 a few passes flatten them on dense models, with Dynamic topology on or off, and the form under them stays. 50 (the default) and lower smooth as before (reported by rand_gogh).
tour: none (a fix, no slide changes)
testers:
  - Any OS: a dense model (Divide or Voxel Remesh), add bumps (Sculpt > Noise, or small Clay strokes), then Smooth at Intensity 100: two or three strokes flatten them; a bigger brush takes out wider bumps; the big form stays.
  - Any OS: the same at Intensity 50 feels as it did in the last release.
  - Any OS: Smooth at 100 with Dynamic topology on, and along thin Parts (ears, wings): no holes, knots or jagged teeth.
  - Pen: Smooth at 100 with light pressure stays gentle, full pressure flattens.
---
The first step (the grid at a fiftieth of the model's size, or the ring on a light mesh) is unchanged. Above 0.5 dab strength a second grid step follows with a cell of a quarter of the brush radius (at most a fiftieth of the model, and only where that is twice the first step's cell), faded per vertex where the points near it do not face its way (thin walls),, which gives back the form it would shrink (the same step taken again from the smoothed points).
