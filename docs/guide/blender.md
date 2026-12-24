# Working with Blender

![The Blender menu](images/blender-menu.jpg)

> **In short:**
> - The **SculptForge Bridge** add-on sends selected objects to SculptForge with one click.
> - One click sends them back; transforms, materials and modifiers stay as they were.
> - Works through a shared folder on Linux, Windows and macOS, with Blender 4.2 or newer.

Keep Blender for the scene, rigging, shading and animation, and sculpt in SculptForge: the **SculptForge Bridge**
add-on sends the selected objects from Blender to SculptForge with one click, and one click in SculptForge sends them
back. The objects update in place in Blender: their transform, materials and modifiers stay as they were.

It works through files in a shared folder, on Linux, Windows and macOS, with Blender 4.2 or newer; every release is tested on Blender 4.2 LTS, 5.2 and 5.3. Gaussian splats go
the same way with Blender 5.3 or newer ([Splats with Blender](#splats-with-blender)).

## Install the add-on

1. Download `sculptforge_bridge.zip` from the
   [latest release](https://github.com/islandmed/SculptForge/releases/latest/download/sculptforge_bridge.zip)
   (or the [SculptForge website](https://sculptforge.app/)).
2. In Blender choose **Edit > Preferences > Get Extensions**, open the menu at the top right and choose
   **Install from Disk...**, then pick the zip. (You can also drag the zip into Blender's window.)
3. The **SculptForge** tab appears in the 3D View's sidebar (press <kbd>N</kbd>). Send and Receive are also in the
   **Object** menu and in **File > Import / Export**.

Start SculptForge once after installing it: it records where it is installed, so the add-on can start it for
you. If the add-on still can't find it (for example an AppImage you keep somewhere unusual), set its path in the
add-on's preferences (**Edit > Preferences > Add-ons > SculptForge Bridge**).

The add-on's own version (1.3.1 now) is on its entry in **Edit > Preferences > Get Extensions**
(**Add-ons** in the classic install) and at the top of its preferences. Install the zip from the same SculptForge
release you run: when the add-on is older than the one SculptForge comes with, both say so (SculptForge in
**File > Blender** and after a send, Blender in the SculptForge panel), because an older add-on can put moved Parts and
linked copies at the origin.

> **Tip:** Older Blender versions or a classic add-on install: `sculptforge_bridge-<version>-legacy.zip` installs
> through **Edit > Preferences > Add-ons > Install from Disk**. The add-on needs Blender 4.2 or newer either way.

## A round trip

1. In Blender, select one or more mesh objects and click **Send to SculptForge** in the SculptForge tab.
   SculptForge starts, or, if it's already open, loads them within a second. Each object becomes a Part with
   the object's name, placed as it is in the Blender scene.
2. Sculpt, paint, mask, divide, remesh: anything SculptForge does.
3. In SculptForge choose **File > Blender > Send to Blender**. Every visible Part goes back.
4. Blender picks it up by itself within a second (or click **Receive from SculptForge**). Each object that came
   from Blender is updated; a Part you added in SculptForge becomes a new object.

Sending again from Blender updates the same Parts: each update is one undo step on that Part in
SculptForge, and each receive in Blender is one undo step there.

## What comes across

| | Blender | SculptForge |
|---|---|---|
| Shape | The object's mesh, in its own space | The Part, placed in the scene with the object's transform |
| Faces | Triangles and quads; n-gons as triangle fans | Triangles and quads (Wire shows the quads) |
| UVs | The active UV map | UVs |
| Colour | The active colour attribute (point or face corner) | Vertex Paint |
| Mask | The sculpt mask | Mask |
| Face sets | Sculpt mode face sets | Face Groups |
| Name | Object name | Part name |

Blender is Z-up and SculptForge Y-up, both in metres; the add-on and SculptForge convert between them, so the
model stands the same way in both and a round trip changes nothing. Objects with a negative scale (mirrored)
come across the right way out.

**When the topology doesn't change** (you only sculpted, painted or masked), Blender's mesh keeps everything
it had: its n-gons, edges, seams, creases, custom attributes and the other UV maps; only the positions, the active
UV map, colour, mask and face sets are updated.

**When the topology changes** (Add Level, a remesh, Quad Remesh, Subdivide...), the object's mesh is rebuilt from what
SculptForge sent. The object keeps its transform, materials, modifiers and the names of its active UV map and
colour attribute; things tied to the old faces (material per face, shape keys) can't follow and are reset. The
active UV map comes back from SculptForge, with its name, its islands and its seams following the old ones (Quad
Remesh keeps it). The seams and the other UV maps are reset, unless you turn on **Carry seams and UV maps** (below);
the status line names every UV map that was reset.

## Modifiers

The **Modifiers** setting in the SculptForge tab chooses what an object with modifiers sends:

- **Keep live** (the default): the mesh under the modifiers. They keep working in Blender on the sculpted mesh,
  for example a Mirror or a Subdivision Surface.
- **Apply**: what you see, with the modifiers applied. When it comes back, the mesh holds their result, so the
  add-on turns those modifiers off (they stay on the object, switched off, if you want them again).

## Settings

In the SculptForge tab:

- **Receive automatically**: after a send, load what SculptForge sends back as soon as it arrives (on by
  default). Off: click **Receive from SculptForge** yourself.
- **Carry seams and UV maps** (off by default): when the topology changes, copy the object's seams and its other UV
  maps (not the active one, which SculptForge sends) onto the new faces, instead of resetting them. Each new face
  takes the island of the old face under it, and each of its corners the UVs of the closest point of that island
  alone, so a face next to a seam never reads the island across it; every map keeps its name, and the active and
  render maps stay as they were. A new edge becomes a seam when the faces on its two sides were on different sides
  of an old seam (or of a UV border next to one), so the seams follow the old ones, as a row of edges that is
  stepped where a seam crosses the new faces at an angle. A short seam that ends inside an island (a slit, free at one or both ends, or joined to a
  longer seam) is carried too, end to end: the new faces on its two sides read their own lip of it, and the UVs split
  along a row of new edges with no branches. A seam that is neither the border of a UV island nor
  cuts the surface apart (marked but not yet unwrapped) is not carried. UVs can stretch where the new faces are much bigger than
  the old ones and a new face straddles a seam; check the UV Editor after a remesh. It adds about 5 seconds per
  million face corners for each UV map to the receive (a search per corner: a million quads is about 20 seconds).
  A UV map Blender has no room for is named on the status line. Material per face and shape keys are not carried.

In SculptForge's **File > Blender**:

- **Receive automatically**: load what Blender sends as soon as it arrives (on by default).

The add-on's preferences add the path of SculptForge and the exchange folder (below).

## Classic sculpting keys in Sculpt Mode

Sculpting in Blender too? Turn on **The Classic sculpting keys in Sculpt Mode** in the add-on's preferences
(**Edit > Preferences > Add-ons > SculptForge Bridge**) and Blender's Sculpt Mode answers to the Classic sculpting
keys where Blender has the same thing.

Turning it off removes them again, and Blender's own keys are back; so does disabling the add-on. The preferences list
every key while it's on.

| Classic key | In Blender's Sculpt Mode |
|---|---|
| <kbd>S</kbd> / <kbd>U</kbd> / <kbd>O</kbd> | Size / Intensity (Strength) / Falloff (Hardness), dragged at the cursor |
| <kbd>Space</kbd> | Blender's Sculpt quick menu at the cursor (brush, size, strength) |
| <kbd>B</kbd> | The brush list by name (Standard, Sharp Crease, Clay, Clay Block, Move, Tendril...): type a few letters, <kbd>Enter</kbd> picks |
| <kbd>Alt</kbd>+drag | Sub: the brush digs in |
| <kbd>Ctrl</kbd>+drag / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+drag | Mask / unmask, drawn as a lasso |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd>+drag | Show only what's inside / hide what's inside |
| <kbd>Ctrl</kbd>+<kbd>W</kbd> | Group the masked part as a face set and clear the mask (with nothing masked: the visible part) |
| <kbd>Ctrl</kbd>+<kbd>D</kbd> / <kbd>D</kbd> / <kbd>Shift</kbd>+<kbd>D</kbd> | Add Level (a Multires level) / Level up / Level down (never adds a level) |
| <kbd>X</kbd> | Symmetry X |
| <kbd>Shift</kbd>+<kbd>F</kbd> | Wireframe (the wireframe overlay) |
| <kbd>F</kbd> / <kbd>P</kbd> | Frame the model / perspective on and off |
| <kbd>L</kbd> | Steady Stroke (Blender: Stabilize Stroke) |
| <kbd>W</kbd> / <kbd>E</kbd> / <kbd>R</kbd> | Move / Scale / Rotate |
| <kbd>Shift</kbd>+drag | Smooth (Blender already does this) |

brushes map to Blender's closest: Standard = Draw, Sharp Crease = Draw Sharp, Clay Block = Clay
Strips, Move = Grab, Move Elastic = Elastic Grab, Plane Trim = Trim (Scrape in Blender 4.2), Crease = Crease
Sharp, MaskPen = Mask.

What Blender has no key for, or can't do:

- <kbd>I</kbd> (Colour intensity): Blender's sculpt brushes don't paint.
- <kbd>Ctrl</kbd>+drag on the model doesn't paint the mask with a round brush: Blender can't switch to the Mask
  brush for one stroke, so it draws a lasso mask (pick the Mask brush with <kbd>B</kbd> to paint it).
- Dragging on the empty background doesn't rotate: a keymap can't tell the model from the background. Use the
  middle mouse button, or Blender's *Emulate 3 Button Mouse*.
- <kbd>Ctrl</kbd>+click on the background (invert or clear the mask) and <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+click
  (show all): use <kbd>Ctrl</kbd>+<kbd>I</kbd>, <kbd>Alt</kbd>+<kbd>M</kbd> and <kbd>Alt</kbd>+<kbd>H</kbd>.
- <kbd>B</kbd> then two letters: a Blender menu takes one key at a time, so <kbd>B</kbd> opens the list and the
  letters filter it.
- <kbd>Alt</kbd>+click a Part: Blender's objects aren't Parts (<kbd>Alt</kbd>+<kbd>Q</kbd> switches the object
  you sculpt).
- Stroke types (Drag Stamp, Spray...): each Blender brush sets its stroke method in its Stroke panel.

These keys take Blender's place while they're on: <kbd>F</kbd> no longer sets the radius (that's <kbd>S</kbd>),
<kbd>B</kbd> no longer draws a box mask, <kbd>Ctrl</kbd>+drag no longer inverts the brush (that's <kbd>Alt</kbd>),
and <kbd>Space</kbd> no longer plays the animation in Sculpt Mode.

## Divide levels and Multires

A Part with Divide levels (**Tool > Geometry > Divide**) goes to Blender as its base mesh with a **Multires** modifier of
the same number of levels, and the modifier carries the shape of the top level. A Multires modifier in Blender goes the
other way: SculptForge gets its base mesh and Divide levels. Sculpt at any level on either side, send again, and the
detail comes along.

Blender keeps one displacement field at its top level and shows the lower levels by sampling it, so the **top level is
carried exactly** and the lower levels look the way Blender (or SculptForge) works them out from it; they are not copies of
the other program's lower levels. Both programs subdivide with Catmull-Clark, but they number the new vertices
differently, so the add-on and SculptForge pair them by position and use the result only when the two subdivisions then
have the same faces; if they don't (n-gons in the base, creases, flat levels) the object arrives as the base mesh or the
level you're on, and the status line says why. Needs a Multires modifier that is shown in the viewport, an object without
shape keys, and **Modifiers: Keep live**.

## Vector displacement maps

SculptForge's VDM brushes and Blender's use the same maps (see
[Vector displacement brushes](sculpting.md#vector-displacement-brushes)):

- **From Blender**: a map baked with Blender's *VDM Brush Baker* loads with **Sculpt > Brush > Vector Displacement > Load
  VDM...** as it is.
- **To Blender**: **Export EXR...** writes the VDM brush's map. In Blender, in Sculpt Mode with a Draw brush:
  in the brush's **Texture** panel add a new image texture and open the EXR (set its Color Space to
  **Non-Color**), set **Mapping** to **Area Plane**, turn on **Vector Displacement**, then set the stroke method
  to **Anchored** and Strength to 1. Drag on the model to stamp it.

## Splats with Blender

Blender 5.3 draws Gaussian splats natively (a point cloud of the type **3D Gaussian Splat**) and imports them, but it
can't save them. With the add-on, splats go the same way meshes do, both ways, with everything that makes a splat look
right: positions, sizes, rotations, opacity and colour including the view-dependent colour (spherical harmonics, up to
degree 3).

It needs Blender 5.3 or newer; on older versions the splat buttons say so and the mesh bridge works as before. The
file formats and what SculptForge does with a capture are in [Gaussian splats](splats.md).

**From Blender to SculptForge**

1. Select the splat object (import a capture with **File > Import > Stanford PLY (.ply)**, or just drop a `.ply` or
   `.spz` capture on Blender's viewport).
2. Click **Send to SculptForge**. The capture loads next to your sculpt, as a reference, exactly as if you had opened
   the PLY there, placed as it is in the Blender scene. (A scene holds one capture: with several selected, the first
   goes.)

**From SculptForge to Blender**

1. With splats loaded (a capture, or **Sculpt to splats**), choose **File > Blender > Send to Blender**.
2. They arrive as a splat object named after the capture. Send again and the same object is updated in place, with
   its materials and modifiers; **Flip**, **Turn 90** and **Fit** in SculptForge move the object, not the splats.

![Splats in SculptForge, ready to send to Blender](images/splats.jpg)

**Drag and drop**

- Drop a `.ply` or `.spz` capture on **Blender's viewport**: Blender 5.3 imports it as splats by itself. The add-on adds
  the compact `.splat` format (the one many web viewers use) to that.
- Drop a `.ply`, `.splat`, `.glb` or OpenUSD splat file on **SculptForge's window**: it loads as a reference.

**Saving splats from Blender**

**File > Export > Gaussian Splats (.ply)** saves the selected splat object as a standard 3D Gaussian Splatting PLY
(Blender has no splat export of its own), which SculptForge, SuperSplat, Postshot and most tools open. By default it
applies the object's transform; turn off **Apply Object Transform** to write the splats as they are in the object. A
turned splat keeps its view-dependent colour: it turns with the splat, so the capture looks the same from the turned view.

> **Note:** Blender's own **Apply > All Transforms** doesn't update a splat's rotations and spherical harmonics yet
> (Blender 5.3 release notes), so move splat objects with their transform and let SculptForge or the export apply it.
> Blender also assumes splats are in sRGB, so very faint, bright splats can look different from a splat viewer.

## How it works

The two programs share a folder in your user data: `~/.local/share/SculptForge/SculptForge/blender` on Linux,
`%APPDATA%\SculptForge\SculptForge\blender` on Windows, `~/Library/Application Support/SculptForge/SculptForge/blender`
on macOS. Each side writes its meshes there as Bridge files with a
small list of the objects, and checks the other side's list once a second. Nothing goes over the network.

To use another folder, set it in the add-on's preferences and start SculptForge with the environment variable
`SCULPTFORGE_BLENDER_EXCHANGE` set to the same folder.

From scripts and the MCP server: `blender_send` and `blender_receive` (both take `folder=`). Starting
SculptForge with `--blender` loads what Blender last sent.

## Limits and troubleshooting

- **Blender as a Flatpak or Snap** sees a different user data folder and may not be allowed to start other
  programs. Set the add-on's exchange folder to a folder both can reach, start SculptForge yourself with
  `SCULPTFORGE_BLENDER_EXCHANGE` set to it, and send.
- **Linked duplicates** (objects sharing one mesh) all show the last one received.
- **Shape keys**: the Basis and the keys named like SculptForge's layers are updated; other keys keep their shapes (a key you
  add in Blender goes to SculptForge as a layer the next time you send).
- **Subdivision levels** go to Blender as a **Multires** modifier with as many levels as Divide made, and a Multires
  modifier's levels come back as Divide levels (see [Divide levels and Multires](#divide-levels-and-multires)). A Part
  whose levels can't go that way (Loop or flat levels, sculpt layers, a top level over 4 million triangles) sends the
  level you're on, and the status line says why.
- **Sculpt layers and shape keys** go both ways. A layer arrives in Blender as a **shape key** (Basis plus one key per
  layer, with its name and weight), so the 52 [facial shapes](facial-shapes.md) keep their ARKit names. A shape key
  sent from Blender arrives in SculptForge as a [sculpt layer](layers.md) with its name and value, in the same order;
  each key counts from the Basis (not from the key it is "relative to"), and a key limited by a vertex group or a
  slider range is sent as it is. With **Apply modifiers** on, the keys are baked into the sent mesh and don't travel.
  Textures stay in SculptForge.
- **Nothing arrives in SculptForge?** Check **File > Blender > Receive automatically**, or choose **Receive from
  Blender**. **Nothing arrives in Blender?** Click **Receive from SculptForge**; automatic receiving starts after the
  first send from that Blender session.
- **Splats** need Blender 5.3 or newer. With several splat objects selected only the first is sent (SculptForge holds one
  capture); the compact `.splat` format loses a little precision in colour and rotation, and has no view-dependent colour.
- Objects in Edit Mode or Sculpt Mode are updated too: the add-on switches to Object Mode for the update and back.

## See also

- [Exporting, Unreal and Bridge](exporting.md): files, game engines and Bridge
- [Parts](parts.md): each Blender object is a Part
- [Face Groups and visibility](face-groups.md): Blender's face sets
