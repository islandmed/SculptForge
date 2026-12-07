---
whats_new: **Work with ArtCraft**: **File > ArtCraft > Open from ArtCraft...** lists the models ArtCraft saved in a folder you choose and opens the one you pick, then a **Clean up** step fixes mesh problems, remeshes to an even surface, centres it, scales it to a new sphere's size and drops it to the floor. **Send to ArtCraft...** writes your Parts as a GLB to a folder you choose, ready to drop into ArtCraft. Files only: no connection, and nothing is read until you choose a folder.
highlight: Open ArtCraft models and send GLBs back
added: **Open from ArtCraft / Send to ArtCraft** (File > ArtCraft): a models folder (kept in `artcraft.json`, never read before the user picks it; the dialog starts at `~/Artcraft/downloads` as a suggestion only) is listed for `.glb`, `.gltf` and `.obj`, one folder level deep, newest first, at most 200 files; links and files over 200 MB (256 MB OBJ) are refused. A picked file is read once, checked (a well-formed GLB, no external file references in a GLB or glTF, a text OBJ) and imported from a private copy, so it cannot change between check and import. Clean up: Fix mesh problems, Remesh to an even surface (Voxel Remesh 200), optional Quad Remesh, centre on the origin, scale to a new sphere's size, drop to the floor. A licence reminder shows after each import. Send writes a GLB (UVs made first for a Part with none up to 300,000 triangles) into a send folder, never over an earlier file, and shows the folder. Guide: Working with ArtCraft.
testers:
  - Any OS: File > ArtCraft > Open from ArtCraft..., choose a folder holding a .glb, pick it, Open, then Clean up: the model sits on the floor, centred, about 2 units across, with an even surface.
  - Put a link to a model in that folder: it is not listed. A renamed text file called x.glb opens with a plain message, not a crash.
  - Send to ArtCraft..., choose a folder: a .glb appears there and the folder opens; a second send writes a second file.
  - A folder name with non-English letters works on Windows.
---
Adds File > ArtCraft (files only; no ports, no connection).
