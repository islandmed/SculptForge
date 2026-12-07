# Working with ArtCraft

> **In short:**
> - **File > ArtCraft > Open from ArtCraft...** lists the models ArtCraft saved and opens the one you pick; a Clean up step makes it ready to sculpt.
> - **File > ArtCraft > Send to ArtCraft...** writes your Parts as a GLB into a folder you choose, to drop into ArtCraft.
> - Files only: no connection, nothing runs, and nothing is read until you choose a folder.

ArtCraft is a separate app that makes 3D models from images. SculptForge works with it through ordinary files in
folders that you choose, and through nothing else: it opens no ports, makes no connection, starts no program and
never reads ArtCraft's settings or accounts.

The **ArtCraft** menu sits in **File** with the newer menu rows (the SculptForge layout); the Classic layout shows it once you
choose a folder, and the command palette (**F3**) finds **Open from ArtCraft** at any time.

## Open a model from ArtCraft

1. Choose **File > ArtCraft > Open from ArtCraft...**. The first time, choose the folder ArtCraft saves its models
   in (it usually is `Artcraft/downloads` in your home folder; the window says so, and nothing is read until you
   pick it). **File > ArtCraft > Models folder...** changes it later.
2. The window lists the `.glb`, `.gltf` and `.obj` files in that folder and in the folders directly inside it,
   newest first. Links, and files bigger than 200 MB (256 MB for an OBJ), are not shown.
3. Pick one and choose **Open** (double click does the same; it replaces the scene, asking about unsaved work
   first) or **Add as Part**.

Nothing opens by itself: you always pick the file. Every file is read once and checked before the importer sees
it: a GLB must be well formed, and a GLB or glTF that points at other files on your computer is refused.

## Clean up

Generated models are often one rough, uneven surface with holes or doubled triangles. After a model opens, the
window offers **Clean up** with these steps (each is one undo step, and you can switch any off):

- **Fix mesh problems**: the problems found are listed; this repairs them (holes stay open).
- **Remesh to an even surface**: [Voxel Remesh](geometry.md) at resolution 200, so sculpting brushes behave.
- **Quad Remesh**: all-quad topology near 5,000 quads, off by default.
- **Centre on the origin and drop to the floor**.
- **Scale to the size of a new sphere**: the longest side becomes 2 units, like a new sphere.

The terms of a generated model depend on the model or service you used: check them. SculptForge adds none.

## Send a model to ArtCraft

Choose **File > ArtCraft > Send to ArtCraft...**. The first time, choose a **Send folder**. SculptForge exports every
visible Part as a GLB there (UVs, textures and vertex paint kept; a Part with no UVs gets an automatic unwrap if it
has up to 300,000 triangles), never over an earlier file, and shows the folder. Drop the file into ArtCraft's 3D
import.

**Forget the ArtCraft folders** clears both choices; nothing in them is deleted.
