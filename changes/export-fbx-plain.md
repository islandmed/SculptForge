---
whats_new: **File > Export FBX...** saves the visible Parts as a plain FBX: no LODs, so the file stays small.
added: **File > Export FBX...**: a plain FBX of the visible Parts (one model per Part, quads, UVs, layers as blend shapes,
  the painted texture as a PNG beside it) without LOD copies; the Unreal export keeps its LOD chain. Also in the Quick Menu
  search. Requested by Fenix.
testers:
  - Any OS: File > Export FBX..., save, open the file in Blender or Unreal; each visible Part is one model, UVs intact, file size close to the mesh size.
---
Reuses the export_fbx writer (lods=1). Guide: exporting.md.
