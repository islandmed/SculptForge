---
changed: The Move brush's drag is now drawn by the graphics card on every model and at every size, with every option (symmetry, masks, View falloff, Surface distance, Front faces only, Visible only, Auto-masking, layers): the surface follows the pen at the view's speed, and the move goes onto the model once, when you lift the pen. The Live Move setting is gone: Move always works this way. Dynamic topology and Micro levels move as before for now.
tour: none
---
- core/GrabField: a grab's weights and their slopes for the card, 8 bytes a point; render/GrabWeights sends them at the press; the mesh and wireframe shaders draw from them.
- The lift runs on the stroke thread and the card draws the drag until the mesh has it. SF_LIVE_MOVE=0 moves the mesh with every frame, to compare.
