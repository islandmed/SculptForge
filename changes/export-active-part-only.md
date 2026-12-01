---
whats_new: **File > Active Part only** makes exports write just the Part you're on, not every visible Part.
added: **Active Part only** (File > Import / Export): OBJ, STL, GLB, LOD chain, USD, FBX and the Unreal exports write only the
  active Part, shown or not; remembered between sessions, off by default. Scripts: `only_active=true` on `save_obj`,
  `export_glb`, `export_usd`, `export_fbx`, `export_stl`, `export_ply`, `export_lods` and `export_unreal`. Requested by @HG4Science.
testers:
  - Any OS: add two Parts, tick File > Active Part only, export OBJ, GLB, FBX and STL; each file holds only the active Part (Solo too). Untick: every visible Part again.
---
Guide: exporting.md ("Export one Part").
