# Projects, autosave and snapshots

![The Library showing project thumbnails](images/library.jpg)

> **In short:**
> - A project (`.sfproj`) saves the whole scene in one file.
> - **File > Save** (<kbd>Ctrl</kbd>+<kbd>S</kbd>) saves; **File > Open...** (<kbd>Ctrl</kbd>+<kbd>O</kbd>) opens.
> - Autosave, crash recovery and snapshots keep your work safe.

A SculptForge project (`.sfproj`) saves your whole scene in one file, so you can close the app and carry on exactly
where you stopped. This chapter covers saving and opening projects, the unsaved-changes prompt, recent files,
autosave and crash recovery, snapshots, and the Library tabs that show your work.

## What a project keeps

A `.sfproj` file holds everything SculptForge knows about the scene:

- every [Part](parts.md), with its name, visibility, mesh, mask, vertex paint, face groups, hidden faces and UVs;
- every [sculpt layer](layers.md) with its weight, and the active layer of each Part;
- each Part's [Quad Remesh Guides](retopology.md#quad-remesh-guides), the curves Quad Remesh's edge loops follow;
- loaded [Gaussian splats](splats.md) and their placement;
- your custom brushes, so a project opened on another computer still has them;
- the camera, the material and display settings, the brush, Size, Intensity (and Smooth's), Colour intensity, Falloff, paint colour and symmetry;
- a thumbnail, shown in the Library.

Undo history isn't saved: an opened project starts with a clean history.

Model formats such as OBJ, GLB or FBX can't hold all of this (masks, hidden faces, splats, brushes), so writing
them is an export, not a save. See [Exporting](exporting.md).

## Save a project

- **File > Save** (<kbd>Ctrl</kbd>+<kbd>S</kbd>) saves to the current project. The first time, it asks for a file
  name.
- **File > Save As...** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>) saves under a new name.
- **File > Save Version Up** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>) saves the project as the next numbered file
  beside it: `Dragon.sfproj` becomes `Dragon_v002.sfproj`, then `Dragon_v003.sfproj`, and so on. One click, and it never
  writes over a file: a name that is taken is skipped. The earlier file stays as you last saved it, and the window now
  works on the new one. An untitled scene asks for a name first, like Save As.
- **File > Save Visible Parts As...** saves a copy with only the Parts you can see (hidden ones are left out), keeping
  their materials, layers, folders and the scene's cameras and settings. The open project stays as it is.
- In the Classic layout, clicking the document name in the title strip also saves.

The bar along the top shows the file name with `*` after it while there are unsaved changes, and so does the window
title, which starts with the file name. Any edit in any Part counts, as do splat edits and layer weight changes.
The window title and the top bar also show the SculptForge version, so a screenshot says which one you run.

If you opened a model file (an OBJ, say) rather than a project, **Save** asks where to save a new `.sfproj`; the
original model file is left alone.

## Start with a project

**Edit > Preferences > Files** sets a **startup project**: a project that opens each time SculptForge starts, instead of a
sphere (a base scene with your lights, Parts and brushes, say).

- **Choose startup project...** picks a project file. **Save current as startup project** keeps a copy of the scene you
  have now (the open project keeps its own name and file).
- **Clear startup project** goes back to the sphere; the file itself is not deleted.
- If SculptForge stops while the startup project is opening, the next start shows a sphere instead and says so;
  **Open startup project now** (same place) tries it again.
- It opens as an untitled copy, so **Save** asks for a name and the startup file is never written over.
- If the file has been moved or deleted, SculptForge starts normally and the status line says so. A file named on the
  command line, or a *Welcome back* after a crash, comes first.

## Open a project or model

- **File > Open...** (<kbd>Ctrl</kbd>+<kbd>O</kbd>) opens a project, a model or a splat capture. Opening a project
  or model replaces the scene.
- **File > Open Recent** lists the last 10 files you opened or saved. Files that no longer exist are dropped from
  the list. **Clear Recent** empties it.
- Drop a file onto the window to open it.
- In the [Library](interface.md), double-click a project or model.

**File > New Sphere** (<kbd>Ctrl</kbd>+<kbd>N</kbd>) and **File > New Plane** start a fresh scene.

When you open a project, its saved camera, material and brush settings come back too.

## Start from a starter mesh

Instead of a sphere, start from a base mesh with clean, even quads: **File > New from Starter Mesh** lists them,
the Library's **Tool** tab has a **Starter meshes** folder with a thumbnail of each, and the welcome's
**Start from a head** opens the human head straight away.

| Starter mesh | What it is |
|---|---|
| Human Head | A neutral head and neck with loops round the eyes and mouth, for portraits |
| Bust | Head, neck, shoulders and upper chest |
| Full Body | A human figure in A-pose, 167 cm tall |
| Human (male, A-pose) | An athletic adult man, 180 cm, with UVs: edge loops round the eyes, mouth, shoulders, elbows, knees, fingers and toes. The muscle definition (pecs, abs, obliques, deltoids, quads, calves) is a sculpt layer called **Definition**: turn it down in Layers for a plain body, or step down to the untouched base cage |
| Hand, Foot, Ear | A left hand (raised, palm to the front), a left foot and ankle, a left ear |
| Eye | An eyeball 24 mm across, with the cornea and rings of quads round the pupil |
| Stylised Head | A cartoon head: big cranium and eyes, small nose and jaw |
| Creature Head | A dragon or creature blockout: skull, jaw and two horns, each its own [Part](parts.md) |
| Torso | A human torso from the neck to the upper thighs |
| Rounded Box, Cylinder, Capsule, Ring | Hard-surface primitives with bevelled edges and quad caps |

Every starter mesh is life size in centimetres, centred, standing on the ground and looking down +Z, and the
symmetric ones are exactly symmetric, so [X symmetry](sculpting.md) works from the first stroke. The Hand, Foot,
Ear, Head, Bust and Torso are cut from a body, so they have open edges where they were cut.

A starter mesh opens with subdivision levels (two, or one for the Full Body; the Human opens at about 430 000
triangles, its definition sculpted on the first level, and takes a third and fourth level for pores and fine detail): block out the big forms at
**Level 1**, the base cage, and step up for the detail (see [Geometry](geometry.md)). It opens as a new, unsaved
scene: **Save** asks for a name. Double-click a tile to open it; <kbd>Shift</kbd>+double-click appends its base
cage as a Part, for example an Eye next to a head.

The human meshes come from the MakeHuman base mesh and, for the Human (male), its shape targets, which MakeHuman
released into the public domain (CC0); the others are made by SculptForge's own build script. You may use them for anything, including commercial work.

## The unsaved-changes prompt

When the scene has unsaved changes, **New Sphere**, **New Plane**, **Open...**, **Open Recent**, dropping a model or
project, **Quit** (<kbd>Ctrl</kbd>+<kbd>Q</kbd>) and closing the window first ask:

- **Save** saves the project (asking for a name if it has none), then carries on;
- **Don't Save** discards the changes and carries on;
- **Cancel** goes back to your work.

Dropping an image or a `.sfbrush` file never asks, because it doesn't replace the scene.

## Autosave and crash recovery

While the scene has unsaved changes, SculptForge writes a recovery copy every few minutes (every 5 minutes by
default; it waits until you finish a stroke). Change the interval, or turn it off with 0, in
**Edit > Preferences > Autosave** or with the **Autosave (min)** slider in the File palette (0 to 60 minutes).

The recovery copy is `autosave.sfproj` in the SculptForge settings folder (see
[Troubleshooting](troubleshooting.md) for where that is on your system). It is deleted once your work is saved or
you discard the changes.

SculptForge runs once per user. Starting it again (the icon, or a file you double-click) brings the open window to the
front and opens that file in it, asking about unsaved changes first; it never starts a second copy that would offer to
restore the first one's autosave. If the open copy doesn't answer within a few seconds, the second start says so.

If SculptForge didn't close normally (a crash or power cut), the next start opens a **Welcome back** card with the
project's name, when it was saved and a small picture of it:

- **Restore my work** opens the autosaved scene as an untitled, unsaved document. Save it to keep it.
- **Start fresh** starts with an empty scene. The recovery copy stays until you next save or quit.

Closing SculptForge without choosing either leaves the question open: the next start shows the card again, and the offered
copy is not written over until you have answered.

The card also has **Details**, **Show log folder**, **Copy log** and links to report the problem; see [Recovering work
after a crash](troubleshooting.md#recovering-work-after-a-crash).

The autosave also appears first in the Library **Snapshots** tab while it exists. Opening a recovery
copy, from there or any other way, gives an untitled, unsaved document: **Save** asks for a name, and the copy itself
is never saved over.

> **Note:** Autosave is a safety net, not a substitute for saving. It keeps only the latest copy and is removed as
> soon as you save.

## Snapshots

**File > Save Snapshot** (also the **Snapshot** button in the Classic layout's title strip) saves a timestamped copy of the whole
scene (experienced sculptors: QuickSave). Your project file, its name and its unsaved state are not changed, so a snapshot
is safe to take before any risky step.

- Copies go to the `QuickSave` folder of your library (by default `Documents/SculptForge/QuickSave`), named like
  `Snapshot 2026-10-21 23-15-04.sfproj` (older `QuickSave ...` files are listed too).
- The last 10 snapshots are kept; older ones are deleted.
- They appear in the Library **Snapshots** tab, newest first, labelled with their date and time. Double-click one
  to open it. The tab also has a **Save now** button.

With the Classic sculpting keys (**Edit > Preferences > Input**) <kbd>9</kbd> takes a snapshot; otherwise it has no default
shortcut. To give it one, hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd>, click the **Snapshot**
button and press a key (see [The interface](interface.md)).

## Your library folder and the Library

SculptForge keeps a library folder for your work, by default `SculptForge` in your Documents folder. It is created
on first use with these sub-folders:

| Folder | Library tab | What goes there |
|---|---|---|
| `Projects` | Project | Your `.sfproj` files |
| `Tools` | Tool | Models to open or append as Parts |
| `Brushes` | Brush | `.sfbrush` files |
| `Alphas` | Alpha | Grayscale images for brush alphas |
| `LitSpheres` | Material | Lit Sphere images, loaded as materials at start-up |
| `Images` | Image | Sketches and concept art for Generate 3D |
| `Splats` | Splats | Gaussian splat captures |
| `QuickSave` | Snapshots | Snapshots |

Change it in **Edit > Preferences > Library > Library folder**; the setting saves itself.

Press <kbd>,</kbd> (comma) to show the Library. The tabs that matter for projects:

- **Project**: the projects in your `Projects` folder, plus any recent project saved elsewhere. Each shows the
  thumbnail saved with it.
- **Snapshots**: the autosave (when there is one) and your snapshots, newest first.
- **Recent**: everything in **Open Recent**, of every kind.

Double-click a tile to open it (you are asked about unsaved changes first). In the **Tool** tab,
<kbd>Shift</kbd>+double-click a model to append it as a Part instead.

## Scripting

| Command | What it does |
|---|---|
| `save_project path=work/dragon.sfproj` | Save the project (without `path`, to the current project) |
| `open_project path=work/dragon.sfproj` | Open a project (`open` also recognises `.sfproj`) |
| `open path=scan.obj` | Open a model, splat capture or project |
| `new_sphere` / `new_plane resolution=128` | Start a new scene (`quad=true`: a quad sphere) |
| `new_starter_mesh name=human-head` | Start from a starter mesh (`levels=0` for the bare base cage) |

Projects saved by `sculptforge-cli` or Python open in the app too. For the file layout, see
[docs/project-format.md](https://github.com/islandmed/SculptForge/blob/main/docs/project-format.md).

## See also

- [The interface](interface.md): Library, shortcuts and saving the layout
- [Parts](parts.md)
- [Exporting](exporting.md): formats for other applications
- [Troubleshooting](troubleshooting.md): where settings and the autosave live
