---
changed: Groundwork in the engine: a stroke now says when the model has it, before the graphics card does. Nothing looks or works differently yet.
tour: none (no slide)
---
- App::strokeMeshRight: points, normals and tree of a stroke are on the mesh, said before its packing for the graphics card, and never once Undo has it (MeshRight.h).
- App::meshHold / meshRelease: who only reads the mesh from then on. The next stroke is laid, and a command run, once that is over.
