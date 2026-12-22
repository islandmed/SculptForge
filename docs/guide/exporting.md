# Exporting, Unreal and Bridge

![A game-ready lion bust](images/hero-game-ready.jpg)

> **In short:**
> - Export to glTF, FBX, OpenUSD, OBJ, STL and PLY; every visible Part is written.
> - Make LOD chains for games, or send a mesh straight into a running Unreal Editor.
> - To keep everything (Parts, layers, mask, paint), save a project instead.

This chapter covers getting your sculpt out of SculptForge: the export formats and what each one keeps, LOD
chains for games, sending a mesh straight into a running Unreal Editor, and exchanging models with another sculpting
application through the Bridge. To keep everything (Parts, layers, mask, vertex paint, brushes) use a project file instead; see
[Projects, autosave and snapshots](projects.md).

## Export formats at a glance

Exports write every **visible** Part. Hidden Parts are left out (to write just one Part, see
[Export one Part](#export-one-part)). Exporting doesn't rename the document
or mark it saved, so your next <kbd>Ctrl</kbd>+<kbd>S</kbd> still saves the project.

| Format | Where in the app | Keeps | Use it for |
|---|---|---|---|
| glTF binary (`.glb`) | **File > Export GLB...** (<kbd>Ctrl</kbd>+<kbd>E</kbd>) | One node per Part, sculpt layers as morph targets, vertex paint as vertex colour, UVs and the painted texture (embedded) | Games, Blender, three.js, web viewers |
| LOD chain (`.glb` per level) | **File > Export LOD Chain...** | As GLB, one file per level, blend shapes on every level | Game engines |
| OpenUSD (`.usda`, `.usdz`) | **File > Export USD / USDZ...** | One Mesh prim per Part, quads, layers as UsdSkel blend shapes, vertex paint as `displayColor`, UVs (`primvars:st`) and the painted texture through a preview material (inside a USDZ), a [glass](parts.md#glass-water-and-diamond) Part's index as `ior` (opacity stays 1: set the renderer's transmission from it), loaded splats | Film pipelines, Omniverse, Apple AR Quick Look |
| FBX (`.fbx`) | **File > Export FBX...** | One model per Part, quads, UVs, layers as blend shapes, the painted texture as a PNG beside it; no LOD copies, so the file stays small | Blender, Maya, Unity, any FBX pipeline |
| FBX for Unreal (`.fbx`) | **File > Export FBX for Unreal...** | Unreal naming and scale, quads, UVs, LOD group, layers as blend shapes, the painted texture as a PNG beside it | Unreal Engine (by hand) |
| Wavefront OBJ (`.obj`) | **File > Export OBJ...** | One `o` object per Part, quads, face groups as `g` groups, vertex paint as vertex colour, UVs, the painted texture through a `.mtl` (`map_Kd`) and a PNG beside it. Layers are baked into the current blend | Any 3D app |
| Bridge file | **File > Bridge > Export Bridge file...** | Quads, face groups, mask, vertex paint, UVs, the painted texture as a PNG beside it | The [Bridge](#exchange-models-through-the-bridge) |
| STL (`.stl`) | **File > Export STL...** | Geometry only (triangles), visible Parts merged, in millimetres with Z up | [3D printing](#3d-printing) |
| PLY (`.ply`) | `export_ply` command | Geometry, quads and vertex paint, visible Parts merged | Scan tools, MeshLab, Blender |
| FBX with LODs | `export_fbx` command with `lods` | As FBX, plus LOD groups | Other FBX pipelines |

The GLB, LOD chain and FBX for Unreal exports are also in the **Tool** palette under **Export**, together with
the LOD and Unreal settings. The **Export** button at the top of the Tool palette, beside Open, Save and Import, lists
the formats above (OBJ, STL, GLB, LOD chain, USD, FBX, FBX for Unreal); each one asks where to save.

"Quads" means the quads the model came in with (or got from Plane, Cube, Subdivide or Voxel Remesh) are written
as quads, the rest as triangles; see [Quads and triangles](geometry.md#quads-and-triangles). glTF and STL can
only hold triangles.

![The Tool > Export sub-palette with a generated LOD chain and the Unreal Engine settings](images/export.jpg)

UVs are kept through OBJ, FBX, USD, glTF and Bridge files, in and out. A Part with a painted
[texture](texture-painting.md) is exported with it: the PNG is written next to the file as `<name>_color.png`
(`<name>_<Part>_color.png` with several Parts) and referenced by the model, or embedded in GLB and USDZ files. Spaces
in the file name become `_` in the names of the files written beside it (`my scene.obj` gets `my_scene.mtl` and
`my_scene_color.png`), because OBJ and MTL separate file names with spaces.

**Tool > Texture Image > Auto UV** gives any sculpt UVs before export. Normal, displacement and other maps come from
[Tool > Bake](baking.md) as separate image files.

[Edge creases](edges.md#creases) go out and come back in through USD only (`creaseIndices`, `creaseLengths`,
`creaseSharpnesses`, with `subdivisionScheme` set so other apps subdivide the cage with them). glTF, OBJ, FBX, PLY
and STL have no creases: export Level 1 to USD to keep them, or add levels first to bake them into the shape.

Textured exports are checked against other tools, not only read back by SculptForge: GLB files pass the Khronos
glTF validator with no errors or warnings; USD and USDZ files pass OpenUSD's validators (the USDZ files are
uncompressed, 64-byte aligned and have the root layer first); FBX files load in ufbx's strict mode with their
textures connected; and in all four formats plus OBJ, the texture is sampled the right way up (each format's
UV convention), checked colour by colour against SculptForge's own sampling. The scripts are in
`tools/export_check/` in the source tree.

### Scale and axes

- glTF, USD and OBJ are written Y-up with 1 unit = 1 metre, the same space you sculpt in.
- FBX uses centimetres: `export_fbx` multiplies positions by 100 by default (`scale=`), so 1 unit = 1 m.
- STL is written in millimetres with Z up, as slicers expect: a 0.3 m sculpt prints 300 mm tall, standing
  upright. `export_stl height_mm=80` scales it to a print height instead (see [3D printing](#3d-printing)).
  Opening an STL converts back, so a downloaded print model comes in upright and at its real size. STL files
  from SculptForge 0.5 and earlier (metres, Y up) are recognised and open as they were saved.
- PLY keeps positions as they are (no unit conversion).
- USD files in other units (`metersPerUnit`, e.g. centimetres from Maya or Houdini) open at their real size.
- For Unreal, **Height** sets the real-world size directly (see below).

### Real-world size and units

A part keeps the size it was opened with through every export:

- OBJ, PLY and STL have no units. A scene opened from one of them remembers its unit: exporting OBJ or PLY writes
  that unit back (an STL opened in millimetres exports a 50 mm OBJ, not 0.05), and an STL written from an STL
  keeps its numbers. Decimal sizes come back exactly (12.7 stays 12.7). Projects remember the unit.
- **Edit > Preferences > Interface > OBJ/PLY in** says what OBJ and PLY numbers mean: **m** (the default; Blender and game
  tools), or **mm** for files made for 3D printing, **cm** or **in**. STL is always read as millimetres. From
  scripts: `open path=part.obj unit=mm` (`open_obj` and `part_append` take `unit=` too; `unit=in` reads an inch STL).
- **Edit > Preferences > Interface > Units** picks the unit sizes show in: mm, cm, m or in. The active Part's width x
  height x depth shows under its name in **Tool**, the size the exports write in **File** (Import / Export), and the
  brush size by the brush ring.

## Export a model

1. Show the Parts you want to export and hide the others (the eye icon in **Tool > Parts**).
2. Choose the export in the **File** palette and pick a file name.
3. The status line confirms the export ("Exported ...").

### Export one Part

Tick **File > Import / Export > Active Part only** (Classic shows it with Show newer menu rows) and the OBJ, STL, GLB, LOD chain, USD, FBX, FBX for Unreal and
Send to Unreal exports write just the active Part (the one selected in **Tool > Parts**), even if it is hidden, instead
of every visible Part. The choice is remembered, and **Export size** shows the active Part's size while it is on.
**Solo** and export work together as before. From a script, add `only_active=true` to any `export_*` command, `save_obj`
or `export_ply`: `export_fbx path=sword.fbx only_active=true`.

A Part with [subdivision levels](subdivision-levels.md) is exported at the level you are on. To write the base
cage (or any other level) without stepping to it, use `subdiv_export path=base.obj level=1`.

From a script, each format is one command:

```sh
sculptforge-cli -c 'open path=bust.sfproj; export_glb path=bust.glb'
sculptforge-cli -c 'open path=bust.sfproj; export_usd path=bust.usdz'
sculptforge-cli -c 'open path=bust.sfproj; save_obj path=bust.obj'
sculptforge-cli -c 'open path=bust.sfproj; export_fbx path=bust.fbx lods=3 ratio=0.5'
sculptforge-cli -c 'open path=bust.sfproj; export_stl path=bust.stl; export_ply path=bust.ply'
```

## Record video

**File > Record video...** saves an MP4 of what you do while you work: for a tutorial, a progress post or a bug report.
There is no sound, and the video stays on your computer.

1. **Record**: the **Whole app window** (menus and panels included) or the **3D view only**.
2. **Frame rate**: 30 (the default) or 60.
3. **Folder**: **Videos > SculptForge** unless you choose another. Each recording gets its own name with the date and
   time; nothing is replaced.
4. **Logo in a corner**: on by default, in any of the four corners. **Choose image...** puts your own PNG or JPG there,
   **Use the SculptForge logo** goes back, and unticking the box leaves it out.
5. **Start recording**. A red **Stop recording** button with the time stays at the top of the canvas; it is not in the
   video. **File > Stop recording** does the same, and quitting SculptForge saves the video too.

The pointer is drawn as a ring, filled while a button or the pen is down. With **3D view only** the video is the model
without the panels, the brush circle or the gizmo. A panel you moved into a window of its own is not recorded. The longer
side is at most 1920 pixels. Windows 10/11, macOS and iPad need nothing installed; Linux needs ffmpeg (SculptForge shows
the steps). Not on Android yet. With Classic's File menu, find it with Search (**F3**): "Record video".

## Turntable video and GIF

**File > Export > Turntable video...** turns the model once round (360 degrees) and writes ONE file you can post: an MP4
or a GIF. Parts you have hidden stay hidden. The camera keeps your view's tilt and starts from the angle you are looking
from; the whole model is framed, so nothing leaves the picture at any angle.

1. Pick **MP4 video** (the default: sharper, smaller, 30 or 60 frames a second) or **GIF** (plays anywhere, but at 25 frames
   a second at most, so it looks choppier than the MP4: choose MP4 wherever the site accepts it).
2. Set the **Length** (2 to 30 seconds, 6 by default), the **Size** on the long side (MP4 480 to 2160, 1080 by default;
   GIF 240 to 960, 640 by default), the **Shape** (Wide 16:9, Square or Tall 9:16 for stories and reels) and the
   **Background**: Dark (the viewport's), Light, or Transparent (a GIF or PNG frames only: an MP4 has no transparency).
3. **Speed** is Even by default. **Ease in/out** starts and ends the turn slowly, so a looped clip rests at the seam.
4. Tick **Save PNG frames for an editor instead** to get a folder of numbered pictures (with alpha for a transparent
   background) for a video editor, instead of one file.
5. Check the **File** name (beside your project by default) and press **Export**. A window shows the frame and the time
   so far, with **Stop**. When it is done the status line says where the file is and how big it is. Past about 20 MB it
   suggests a smaller size or a shorter length.

It plays smoothly because of how it is made: every picture is drawn offline at an exact step (360 divided by the number of
frames, 2 degrees apart for the default 6 seconds at 30 a second), never recorded from the live view; each is drawn with the
full mesh, with the same anti-aliasing and lighting; the frame rate is constant; and the last picture is one step short of the
first, so the loop has no repeated picture and no change of speed. An MP4 is H.264, yuv420p (made by ffmpeg or on a Mac, with its index at the front: it
starts playing before it has downloaded). A GIF uses one palette for the whole turn and a fixed dither, so the colours do not
shimmer, and it repeats forever.

**An MP4 needs nothing to install on Windows 10/11, macOS and iPad**: the system's own video encoder makes it. A **GIF**,
and an MP4 on Linux (or a Windows "N" edition without the Media Feature Pack), need ffmpeg, the same one **Export timelapse**
uses. Without it, **Export** opens the same steps as the timelapse: the install command with **Copy command**, **Pick
ffmpeg...** for a copy you already have, and **Check again**, which goes on with the turntable. Or press **Save PNG frames
instead** to get the frames in a folder named `<name>-frames` now, with the command that makes the file from them; on Windows
and macOS **Make an MP4 instead** makes the same turn as an MP4 with nothing to install.

### Looping a GIF on social sites

The GIF is saved set to repeat forever, so there is nothing to switch on: upload the `.gif` file itself.

- **Discord, Slack, Tumblr, Reddit and X** show an uploaded `.gif` looping. Send the file as it is (not a link to a page
  that holds it). If a site shows it playing only once, it has converted the file: upload the MP4 there instead.
- **Instagram, TikTok and YouTube Shorts** take video only: upload the MP4. They play a short clip on repeat, and because the
  last picture is one step short of the first the repeat has no stutter. Use **Tall 9:16** for them.
- Many sites limit the size of an upload (often about 10 MB for a chat): use a smaller **Size**, a shorter **Length** or the
  frame rate 20 or 10 for a GIF, or post the MP4.

### From a script

```sh
sculptforge-cli -c 'open path=bust.sfproj; turntable_video path=bust.mp4'
sculptforge-cli -c 'open path=bust.sfproj; turntable_video path=bust.gif seconds=4 size=480 background=transparent'
sculptforge-cli -c 'open path=bust.sfproj; turntable_video path=bust.mp4 seconds=10 size=2160 fps=60 shape=square ease=true'
sculptforge-cli -c 'open path=bust.sfproj; turntable_video path=bust.mp4 frames_only=true'   # PNG frames in bust-frames/
```

`path` ends in `.mp4` or `.gif`; `seconds`, `size`, `fps` (MP4 30 or 60; GIF 25, 20 or 10), `shape` (`wide`, `square`,
`tall`), `background` (`dark`, `light`, `transparent`), `ease` and `frames_only` are the window's choices. In
`sculptforge-cli` it is drawn on the CPU (no window, display or GPU), orthographic and clay-shaded like `save_image`, and
`yaw` and `elevation` set where the turn starts and the tilt. In the app the same command, with the viewport's look
(shading, environment), runs in the background; add `wait=true` to wait until the file is written. Out-of-range numbers are
brought to the nearest limit, and a result that is not the file asked for (no ffmpeg, so frames) says so and, in
`sculptforge-cli`, exits with a non-zero status.

## Watch a USD file

**File > Watch USD file...** (Classic shows it with Show newer menu rows) opens a `.usda`, `.usd` or `.usdz` file as Parts
and keeps looking at it. Each time the file is saved again (a Houdini or Solaris scene, a script's output, another
program's export) the Parts reload, one undo step each, without picking the file again. SculptForge looks at the
file's time and size about once a second and reads it once it has stopped changing for a moment, so a program that is
still writing is not read half way. Nothing leaves the computer: no network, no sockets.

- A Part you have not touched since it loaded reloads by itself. A Part you changed here is not replaced without asking:
  a window lists the Parts changed in both places, **Reload from file** takes the file's version (Undo brings yours back)
  and **Keep mine** leaves them until the file is saved again.
- Objects are matched by their name in the file. A new object becomes a new Part; a Part whose object left the file stays.
- A file that cannot be read (cut off, or saved with an error) changes nothing; the status line says so, and the next save
  tries again.
- **File > Stop watching USD file** ends it; the Parts stay. Deleting the watched Parts ends it too.

## 3D printing

**File > Export STL...** writes every visible Part as one binary STL, ready for a slicer
(PrusaSlicer, Cura, Bambu Studio, OrcaSlicer ...). The status line gives the printed size, for example
"Exported lion.stl (47214 triangles, 320.8 x 206.6 x 436.4 mm)": width, depth and height as the slicer shows them.

- **Size:** 1 unit in SculptForge is 1 m, so 1 unit becomes 1000 mm. To print at a given height, use
  `export_stl path=lion.stl height_mm=80`, or scale the model in the slicer.
- **One solid:** overlapping Parts go into the file as they are, which some slicers and print services
  reject. **Merge visible** them ([Parts](parts.md#merge-parts)) and
  [Remesh](geometry.md#voxel-remesh) to turn them into one closed surface first.
- **Detail:** printers resolve about 0.05-0.1 mm, so millions of triangles rarely help.
  [Decimate](geometry.md#decimate) makes the file smaller without visible loss.

```sh
sculptforge-cli -c 'open path=bust.sfproj; export_stl path=bust.stl height_mm=120'
sculptforge-cli -c 'open path=bust.sfproj; export_stl path=bust.stl scale=1 z_up=false'   # sculpt space as it is
```

## LOD chains for games

A LOD (level of detail) chain is the same model at decreasing triangle counts, so an engine can draw distant
objects cheaply. SculptForge builds it with quadric decimation, keeping blend shapes on every level.

1. Open **Tool > Export**.
2. Set **LODs** (2 to 6 levels, including LOD0) and **Reduction** (0.1 to 0.9: the triangle ratio from one
   level to the next, default 0.5).
3. Click **Generate LOD chain**. A table lists each level with its triangle count and its share of LOD0.
4. Click a level (**LOD0**, **LOD1** ...) to inspect it in the viewport; the wireframe turns on. Click
   **Sculpt** to go back to the editable mesh.
5. Export with **LOD chain (GLB per level)**, or send it to Unreal (below). Changing the sliders clears the
   preview; click **Generate LOD chain** to build it again.

The LOD chain export writes `<name>_LOD0.glb`, `<name>_LOD1.glb` and so on next to the path you choose. With
several visible Parts, each Part is decimated on its own.

```sh
sculptforge-cli -c 'open path=rock.obj; export_lods path=out/rock.glb levels=4 ratio=0.5'
```

To reduce the sculpt itself instead of exporting copies, use **Tool > Geometry > Decimate**; see
[Subdivide, Remesh, Decimate and LODs](geometry.md).

## Send to Unreal

**Send to Unreal** exports an Unreal-ready FBX and imports it into a running Unreal Editor (5.x) on this
computer or another one on your network. Nothing is installed into your project: it uses Unreal's built-in
Python remote execution.

| Your sculpt | What arrives in Unreal |
|---|---|
| No sculpt layers | A **static mesh** `SM_<Name>` with the LOD chain from **Tool > Export** |
| Sculpt layers | A **skeletal mesh** `SK_<Name>` with one **morph target** per layer (Unreal adds a single root bone) |
| Several visible Parts | One FBX model per Part, combined into one asset on import |
| Any | A material slot `M_Clay`, and the real-world size from **Height** |
| A baked normal map ([Tool > Bake](baking.md)) | The texture `T_<Name>_N`, set up as a normal map (Unreal on this computer only) |
| A texture with [material channels](pbr-painting.md) | `T_<Name>_BC`, `T_<Name>_N` (DirectX) and `T_<Name>_ORM` (occlusion, roughness, metallic), plus `T_<Name>_E` when emissive is painted, and a material `M_<Name>` built from them and assigned to the mesh (Unreal on this computer only; see [Export presets](export-presets.md)) |

Sending the same asset again updates it in place (same name and folder), so references in your levels stay
intact.

### One-time setup in Unreal

1. **Edit > Plugins**: enable **Python Editor Script Plugin**, then restart the editor.
2. **Edit > Project Settings > Plugins > Python**: tick **Enable Remote Execution?**.

That's all when Unreal runs on the same computer.

### Send

1. Open **Tool > Export** and find the **Unreal Engine** section.
2. Set **Folder** (the content folder, default `/Game/SculptForge`) and **Height** (the model's height in
   Unreal, in centimetres; it starts at the model's current height with 1 unit = 1 m).
3. For a static mesh, set **LODs** and **Reduction** above (default 4 levels).
4. Click **Send to Unreal**, or press <kbd>Ctrl</kbd>+<kbd>U</kbd>. The status line reports the result.

The line under the buttons tells you what will be sent: "Static mesh with 4 LODs" or "Skeletal mesh with 2
morph targets".

### Unreal on another computer

1. On the Unreal machine, in **Project Settings > Plugins > Python**, open **Advanced** and set **Multicast
   Time-To-Live** to `1` and **Multicast Bind Address** to `0.0.0.0`.
2. In SculptForge, tick **Unreal is on another computer**.
3. Both computers must be on the same network, and the SculptForge computer's firewall must allow incoming
   connections from the Unreal machine: the editor connects back to SculptForge to fetch the file.

### Import by hand

**Export FBX for Unreal...** (in the **File** palette and in **Tool > Export**) writes the same file. The file
name becomes the asset name. Drag it into the Content Browser: static meshes pick up their LODs from the
file's LOD group; for skeletal meshes choose **Skeletal Mesh** and tick **Import Morph Targets**.

### From scripts

```sh
sculptforge-cli -c 'open path=statue.obj; unreal_send destination=/Game/Props height_cm=200 lods=4'
sculptforge-cli -c 'unreal_editors network=true'                  # list editors on the network
sculptforge-cli -c 'open path=statue.obj; export_unreal folder=out height_cm=200'
```

`unreal_send` also takes `name=`, `project=` (pick one editor when several are open) and `network=true`.

> **Note:** Layered sculpts are sent as skeletal meshes without the LOD chain, because Unreal's morph targets
> need a skeletal mesh (Unreal can generate skeletal LODs itself). The Unreal link has been tested against a
> stand-in editor that speaks the same protocol but not yet against every Unreal version. If an import fails,
> Unreal's **Output Log** shows the importer's messages.

## Exchange models through the Bridge

The **Bridge** exchanges Parts with another sculpting application through a shared bridge folder, the way that
application's own exchange plug-in does, on Windows and macOS. The commands are in **File > Bridge**:

| Item | What it does |
|---|---|
| **Send** | Writes every visible Part to the bridge folder and tells the other application (starting it if needed). Each Part arrives as its own object. Turns on **Receive automatically** |
| **Receive** | Loads what the other application last sent. Each object updates the Part it was sent from (one undo step), or becomes a new Part |
| **Receive automatically** | Checks once a second for a new send and receives it |
| **Custom bridge folder (optional)** | Use another bridge folder, for example inside a Wine prefix |
| **Import Bridge file...** | Opens a Bridge file, replacing the scene |
| **Export Bridge file...** | Writes a Bridge file. With several visible Parts, one file per Part next to the path |

On Windows and macOS the Bridge finds the shared exchange folder by itself; nothing to install. On Linux it needs a
custom folder; Bridge files still import and export.

### A round trip

1. In SculptForge, choose **File > Bridge > Send**. The other application starts or comes forward with the
   Parts. If it was not running and does not import them, use its own import from the bridge.
2. Work there, then send the model back with its exchange plug-in.
3. SculptForge receives it automatically and updates the matching Parts. Each update is an undo step on
   that Part.

The Bridge keeps face groups, mask, vertex paint and UVs. Quads stay quads both ways: Wire shows them as quads. The
format has no hidden-face flag, so hidden faces are sent like any others.

> **Note:** the Bridge is tested with files, not yet against every version of a live application. If a send does
> not arrive, export a Bridge file and import it by hand, and please report it (**Help > Report a problem**).

From scripts: `bridge_export path=`, `bridge_import path=`, `bridge_send`, `bridge_receive` and `export_stl path=` (see
[3D printing](#3d-printing) for its options).

## Blender

To sculpt Blender objects in SculptForge and send them back into the same objects, use the SculptForge Bridge
add-on and **File > Blender**: see [Working with Blender](blender.md). For a one-off exchange, OBJ, FBX and glTF
all carry Parts, UVs and quads both ways.

## Maya

To sculpt Maya meshes in SculptForge and send them back into the same objects, use the SculptForge shelf for
Maya and **File > Maya**: see [Working with Maya](maya.md).

## 3ds Max

The same for 3ds Max: the SculptForge script for 3ds Max and **File > 3ds Max**, see
[Working with 3ds Max](max.md).

## See also

- [Working with Blender](blender.md): the Blender add-on
- [Working with Maya](maya.md): the Maya shelf script
- [Working with 3ds Max](max.md): the 3ds Max script
- [Projects, autosave and snapshots](projects.md): save everything, not just the mesh
- [Parts](parts.md): which Parts are exported
- [Layers and blend shapes](layers.md): what becomes morph targets
- [Subdivide, Remesh, Decimate and LODs](geometry.md): decimate before exporting
- [Gaussian splats](splats.md): saving splats
- [For studios](studios.md): formats in a pipeline
