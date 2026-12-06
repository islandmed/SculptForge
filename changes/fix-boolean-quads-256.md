---
fixed: **Boolean keeps quads**: the result of a Boolean (Make Boolean Mesh, Boolean of two Parts, with or without a Blend) kept its quads only by luck of the triangle order, so a model sent to Blender or saved as OBJ, FBX or USD came out with scattered triangles among the quads. Every quad of a Part that the cut doesn't touch is now one quad in the result (Fixes #256, reported by @infinder).
testers:
  - Windows: two quad Parts (Parts > Add quad sphere, a cube), Boolean Add on both, Make Boolean Mesh, auto UVs, send to Blender: the faces away from the cut arrive as quads (Blender's statistics show far fewer triangles than before).
---
Tests: boolean_invariant_quads_stay_quads (tests/test_mesh_boolean.cpp): Add, Subtract and a blended Add through the scene Boolean, the OBJ it writes, and a chain of exact cuts.
