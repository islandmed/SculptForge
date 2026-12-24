# Parts

![The Parts sub-palette with several Parts, the active one highlighted](images/parts.jpg)

> **In short:**
> - A scene holds separate meshes called Parts: body, eyes, teeth, helmet, sword.
> - Only the active Part is sculpted, painted or changed by a command.
> - The Parts list is in **Tool > Parts**; <kbd>Alt</kbd>+click picks a Part on the canvas.

A scene in SculptForge can hold several separate meshes, called Parts (experienced sculptors: Parts): a body, eyes, teeth,
a helmet and a sword can each live in their own Part. This chapter covers the Parts list, selecting, adding,
hiding, reordering, merging, combining with Booleans and splitting Parts, and how they travel through files.

## How Parts work

- Only the **active** Part is sculpted, painted, masked or changed by a command. The others are drawn slightly
  darker and greyer so you can see which one you are working on.
- Each Part keeps its own mesh, mask, vertex paint, face groups, hidden faces, UVs and
  [sculpt layers](layers.md).
- Each Part has its own undo history. <kbd>Ctrl</kbd>+<kbd>Z</kbd> undoes the last change in the active
  Part, and switching Parts doesn't lose the history of the others.
- Adding, deleting, reordering, merging and splitting Parts are **not undoable**, except **Split hidden**,
  **Split masked**, **Split unmasked** and **Make Boolean Mesh** (one undo step each). Merges and deletes ask for confirmation first.
- The Parts list highlights the active Part. In the Classic layout the title strip also shows it and its place
  in the list, for example `Part Helmet (2/5)`.

## The Parts list

The list is in **Tool > Parts**, which is open in the right tray by default.

Each row shows a small picture of the Part, its name, its triangle count, its [Boolean](#booleans), its shading and an eye. A **UV** badge on the picture marks a Part that has [UVs](uv-editor.md); pointing at a row says **Has UVs** or **No UVs**. The pictures are drawn from
the model the viewport already has on the graphics card, so they cost almost nothing even on very dense Parts,
and they catch up a moment after you stop changing a Part (not during a stroke).

| To | Do this |
|---|---|
| Select a Part | Click its row, or <kbd>Alt</kbd>+click it in the viewport; triple-click another Part in the viewport to select it and frame it |
| Sculpt the Part under the cursor | Point at it and press <kbd>Alt</kbd>+<kbd>Q</kbd> (every input style, as in Blender): it becomes the active Part, the view stays put and each Part keeps its mask |
| Rename it | Double-click the row (or right-click > **Rename**), type, press <kbd>Enter</kbd> |
| Hide or show it | Click the eye at the end of the row |
| Combine it with other Parts | Click the mark after the triangle count and pick **Add**, **Subtract** or **Intersect**; see [Booleans](#booleans) |
| Shade it smooth or flat | Click the mark left of the eye: it goes from **as the scene** (dim) to **Smooth** (a disc) to **Flat** (a faceted hexagon) and back. Only this Part changes; the scene's own setting is **Render > Materials > Shading** |
| Give it a material of its own | Select it, open the material picker (<kbd>M</kbd>) or **Render > Materials**, switch **Scene | This Part** and click a material: chrome eyes in a clay head. Pointing at the row names it; see [A material per Part](vertex-paint.md#a-material-per-part) |
| Duplicate or delete it | Right-click the row > **Duplicate** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>) or **Delete...** |
| Make a copy that shares the mesh | Right-click the row > **Linked Duplicate**, or the **Linked Duplicate** button; see [Linked Duplicates](linked-duplicates.md) |
| Make a mirrored copy that follows the Part | **Mirror Copy** X, Y or Z under the Parts list (or right-click the row > **Mirror Copy**); see [Mirror Copy](linked-duplicates.md#mirror-copy) |
| See its vertex and triangle counts | Point at the row for a moment |

The list shows six rows and scrolls when there are more. Names are kept unique: renaming a Part to a name that
is already taken adds a number.

Selecting a hidden Part shows it again, because you can't sculpt what you can't see.

### Select a Part in the viewport

Hold <kbd>Alt</kbd> and click another Part on the canvas. It becomes the active one and the list scrolls to it.

<kbd>Alt</kbd>+click only selects when you click a Part other than the active one and release without moving.
If you drag instead, <kbd>Alt</kbd> keeps its usual meaning: an inverted stroke on the active Part, or a pan when
you start off the model.

## Add a Part

Click **Append** and choose:

- **Sphere**, **Cube**, **Plane**, **Cylinder**, **Cone**, **Torus**, **Capsule**, **Pipe** (a hollow cylinder with a
  wall), **Icosphere** or **Quad Sphere**: a new primitive placed beside the visible model (to the right, on +X), sized
  to about a third of the largest visible Part. Its settings stay editable for a while: see
  [Primitive settings](#primitive-settings) below.
- **Rounded**, **Hard surface** and **Curves**: the shape pack, more primitives for blocking out (see
  [Shape pack](#shape-pack) below).
- **Low-poly (Polygon mode)**, the switch at the top of the menu: on, new primitives come as low-poly cages (a
  12-segment, 1-ring cylinder, a 1-cell cube, a 4-cell plane), the clean quads polygon modelling starts from. Off (the
  default), they are the dense meshes for sculpting, as always. A saved preference; the settings below switch either way.
- **Place at origin**, the switch under it: on, the new Part's bounding box is centred on the world origin (0, 0, 0)
  instead of sitting beside the model, so symmetry works at once; it covers **From file...** too (a file with
  several objects is centred as a group, the objects keep how they sit to each other). Off (the default), a
  primitive goes beside the visible model and a file keeps the place it was saved at. A saved preference. In the
  Classic setup the switch shows with **Edit > Preferences > Interface > Show newer menu rows** (once on, it stays).
  (Command: `part_append at_origin=true`.) With **Symmetry** on and the active Part off the mirror plane (a Part beside the
  model, say), a note over the view says so for a few seconds, with a **Centre on origin** button (**Edit > Preferences > Hints** turns it
  off).
- **Insert on the model**: choose a shape, then drag on a model to place it (the drag sets its size and turns it): a
  Part of its own, or, with **Add to: This Part** in the Insert bar, a new face group of the active Part. With
  **Symmetry** X, Y or Z on, a mirrored copy goes on the other side too, in the same undo step; a shape inserted right
  on a mirror plane isn't doubled.
  The top of that menu has one choice for the mask. **Mask nothing** (the default) leaves the mask alone. **Mask the
  inserted piece** masks the piece (and its mirrored copy), so you can sculpt around it without touching it; clear the
  mask in **Tool > Masking** to sculpt it too. **Mask the original** does the opposite: the model that was there is
  masked and the new piece is free, so you can sculpt it, split it or give it a face group at once (a mask the model
  had is replaced; Undo brings it back). A saved preference. (Commands: `insert_primitive` and `insert_mesh` take
  `mask=true` or `mask_original=true`.) A Part with subdivision levels takes the piece as a Part of its own, and its mask stays.
  While a shape (or your own mesh) is chosen, a translucent preview of it follows the pointer over the surface, standing on
  it along the surface normal like the real drop; press and drag and the preview grows and turns with the drag, mirrored
  copies included when Symmetry is on. It is only drawn: nothing is inserted until you let go, and Esc drops the drag
  and leaves the model as it was. Untick **Show a preview** at the top of the menu to turn it off (a saved preference, on
  at first); the drag inserts the same either way.
  To insert your own mesh, choose **Active Part's copy...** and pick another Part (it stays as it is), or
  **From file...** and pick an `.obj`, `.ply` or `.glb` file; then drag as with the shapes. The mesh is centred,
  scaled so its largest side matches the drag, and stood on the surface along its own up (+Y) axis. Esc, any
  brush, or Draw / Move stops inserting. (Command: `insert_mesh part=<name>` or `insert_mesh file=<path>`.)
  To insert from a **kitbash set**, choose **Insert set from file...** (one `.obj` or `.glb` with several objects)
  or **Insert set from folder...** (its `.obj`, `.ply` and `.glb` files, by name; not its subfolders). The **Insert set**
  window shows a thumbnail of each item: click one, then drag on the model as above. While inserting, `]` steps to
  the next item and `[` to the previous one (around the set; brush size keys come back once you stop). Esc or the
  window's close button stops. (Commands: `insert_set_items set=<path>` lists them;
  `insert_mesh set=<path> index=<n>` inserts item `n`, 0 being the first.)
  **Creature bones**, **Eyes**, **Ears and fins** and **Hard-surface bits**, at the end of the same menu, are sets that come
  with SculptForge: no file to pick (see below).
  The same shapes and sets are in the brush picker (<kbd>B</kbd>) as an **Insert** group of tiles: picking one starts
  Insert, and typing `kitbash` in the picker (or `insert` or `kitbash` in **Sculpt > Brush**'s filter) finds them. **Insert set...**
  there opens the file dialog; right-click it for a folder. Any brush picked afterwards stops inserting.
- **From file...**: a model (`.obj`, `.fbx`, `.glb`, `.gltf`, `.ply`, `.stl`, Bridge files, `.usda`, `.usd`, `.usdz`) or
  a project (`.sfproj`). A file with several objects adds one Part per object.

The new Part becomes the active one.

### Primitives as brushes

The shapes of **Insert on the model** are brushes: pick **Insert Sphere**, **Insert Cube**, **Insert Cylinder** and so on in the
brush picker (<kbd>B</kbd>, under **Insert**), find them in Search (<kbd>F3</kbd>), give them a key, or put them on the bottom shelf
(right-click the tile, **Add to bottom shelf**). On a touch screen they are in the brush tray, on the **Insert** row. Press on the model and drag to size and turn the shape; let go to place it.

While one is chosen the **Insert** bar shows at the bottom left of the view:

| Choice | What it does |
|---|---|
| **Add to: This Part** / **New Part** | Make each piece a Part of its own (the default: press on whichever Part you like, and a mirrored pair is one Part), or join the active Part as a new face group. Your choice is remembered. |
| **Pivot: Base** / **Clicked point** / **Centre** | Where the Gizmo's pivot lands: the foot of the piece (the default), the point you pressed, or its middle. Base and Clicked point also turn the Gizmo's axes to the surface and your drag. |
| **More** (touch screens) | Unfolds the shaping rows below. |
| **Mask: Nothing** / **Piece** / **Original** | The mask choices above (This Part only). |
| **Conform** | 0 keeps the shape as it is; towards 1 it bends to hug the surface it lands on (a strap over a shoulder). |
| **Sink depth** | How deep the piece sits, in its heights: -0.5 half in (the default), 0 resting on the surface, -1 wholly under. |
| **Variations** (sets) | Each press places the **Same item**, the **Next in set** or a **Random from set**; the set window shows which comes next. |
| **Random size** / **Random turn** | Each piece a little larger or smaller, or turned about the surface normal; the preview shows the next one. |
| **Done** | Stop inserting, as <kbd>Esc</kbd> or picking another brush does. |

Undo takes away a placed piece, mirrored copy included, in one step.

### Placing a model from the Library

Click a model or primitive in the Library, then **Place on model** (or <kbd>Shift</kbd>+double-click it): it becomes an Insert brush
that makes a new Part, so press on the model and drag. Or <kbd>Shift</kbd>+drag its tile and let go on the model: it stands there
as a new Part at its own size, its up along the surface, with its mirrored twin when **Symmetry** is on. Let go beside the model and
it is appended as before. **Append as Part** in the tile's right-click menu still adds it beside the model.

### Primitive settings

A Part made by **Append** keeps the settings it was built from, shown as a **Primitive** group under the Parts buttons
for as long as the Part is still exactly that mesh (in the Classic layout the group is a newer row: turn on
**Edit > Preferences > Interface > Show newer menu rows** to see it):

| Setting | What it does |
|---|---|
| **Segments** | Around the axis. For a cube, plane or quad sphere, **Cells** per side; for a sphere or icosphere, **Subdivisions** |
| **Rings** | Along the side of a cylinder, cone, capsule or pipe; around the tube of a torus |
| **Cap rings** | The ends of a cylinder or cone: 0 leaves them open, 1 is a fan of triangles, more gives rings of quads around a fan |
| **Quad caps** | The caps as an all-quad grid with no centre pole (segments become a multiple of 4), for subdividing and polygon modelling |
| **Radius** | As a share of the Part's size |
| **Top radius** / **Tube radius** / **Inner radius** | A cone's top (0 is a point, more a truncated cone); a torus's tube; a pipe's inside |
| **Height** | As a share of the Part's size |
| **Axis** | The shape's axis: Y (up, the default), X or Z (a wheel, an eye) |
| **Low-poly** / **Dense** | Every setting at once: the Polygon-mode cage (quad caps, so edge loops run across the ends), or the dense sculpting mesh |

Each change rebuilds the Part as one undo step, where it is. Moving the whole Part with the [Gizmo](gizmo.md) keeps
the settings. Sculpting, remeshing or editing its faces turns it into an ordinary mesh and the group disappears; undo
the edit and it is back. The settings are saved in the project.

Every primitive is a clean quad mesh (triangles only in the fan of a cap or at a pole), closed, with one face group
per part: bottom cap, side, top cap. From a script: `part_append type=cylinder low_poly=true segments=12 rings=2
caps=1 axis=z`, then `part_primitive segments=16 quad_caps=true`; `part_primitive info=true` reports the settings.

### Shape pack

Eighteen more primitives, in three sections of the **Append** menu. They work like the ones above: placed beside the
model, their settings editable under the Parts buttons until you sculpt them, **Low-poly** or **Dense**, any **Axis**.

| Section | Shape | Its own settings |
|---|---|---|
| **Rounded** | **Rounded Box** | **Bevel** (how round its edges and corners are), **Bevel steps**, **Cells**, **Depth**, **Height** |
| | **Rounded Cylinder** | **Bevel** and **Bevel steps** on both rims, with the cylinder's settings |
| | **Dome** | A half sphere on a flat base: **Radius**, **Height** (lower for a shallow dome) |
| | **Bowl** | A hollow half sphere: **Wall** thickness, **Radius**, **Height** |
| | **Egg** | **Taper** (how much fuller one end is), **Radius**, **Height** |
| **Hard surface** | **Tapered Box** | **Top size** (the top's size against the bottom's: low for a pyramid-like block), **Depth**, **Height** |
| | **Prism** | **Sides** (3 to 12), **Hole** (a hex nut, with 6 sides and a hole), **Cells** per side |
| | **Star** | **Points**, **Inner radius**, **Height** |
| | **Gear** | **Teeth**, **Tooth depth**, **Hole**, **Height** |
| | **Arch** | **Inner radius**, **Legs** (straight sides below the curve), **Depth**, **Cells** across |
| | **Stairs** | **Steps**, **Width**, **Height** |
| | **I-Beam**, **L-Beam**, **U-Channel** | Beam profiles along their length: **Thickness**, **Width**, **Height** |
| **Curves** | **Threaded Rod** | **Turns** of the thread, **Thread depth**, **Radius**, **Height** |
| | **Coil** | A spring: **Turns**, **Wire radius**, **Radius**, **Height** |
| | **Knot** | A tube looped round and through itself: **Loops**, **Twists**, **Tube radius** |
| | **Chain Link** | **Wire radius**, **Width**, **Length** |

Every one is closed and faces outwards, in quads but for the fans at a pole or the middle of a cap, with a face group
per logical part (a box's sides and its rounding, a gear's faces, teeth and hole, a staircase's treads and risers), so
**Mask by face group** and the Polygon tools find them. Box, beam and stair shapes take **Cells** for their density;
round ones **Segments** and **Rings**. From a script: `part_append type=gear count=24 amount=0.2`, then
`part_primitive count=32` (`count` is the shape's whole number, `count2` a knot's twists, `amount` its fraction:
bevel, top size, taper, wall, tooth or thread depth, legs, thickness).

### Built-in insert sets

SculptForge comes with four insert sets, all designed for it: **Creature bones**, **Eyes**, **Ears and fins** and
**Hard-surface bits**. Choose one under **Append > Insert on the model**, or from the **Insert** group of the brush picker
(<kbd>B</kbd>); click a piece in the **Insert set** window and drag on the model, as with any set. Each piece is a clean, closed
mesh of nearly all quads, standing on its base, so it takes **Add Level** and sculpting well.

- **Eyes**: Round eye, Slit eye, Lidded eye, Eye stalk, Bulging eye and Compound eye. Each has its lids or socket round it, so it
  sits in the surface like an eye in a head.
- **Ears and fins**: Pointed ear, Round ear, Cat ear, Bat ear, Frill and Dorsal fin; thin pieces, flat side facing +Z.
- **Hard-surface bits**: Hex bolt, Rivet, Gear, Pipe elbow, Vent and Piston, for kitbashing hard-surface models.
  (Commands: `insert_set_items set=builtin:eyes`, `builtin:ears-and-fins`, `builtin:hard-surface-bits`.)

### Creature bones

**Append > Insert on the model > Creature bones** opens a built-in insert set of original fantasy creature bones to
start from: Skull, Jaw, Fang, Blade tooth, Swept horn, Spiral horn, Claw, Vertebra, Tail vertebrae, Rib,
Limb bone, Wing bone and Wing finger. Click one in the **Insert set** window and drag on the model, as with any set;
horns, claws and teeth grow from where you drag. With **Symmetry** X on, a horn or a claw gets its mirrored twin.

Each piece is a clean, closed quad mesh of 500 to 4,200 faces, so it takes **Add Level** and sculpting well: insert,
then sculpt the joins smooth, or **Voxel Remesh** to fuse the piece into the model. Drag pieces onto an empty
**Plane** or **Sphere** Part to build a skeleton of their own Part.

The pieces were designed for SculptForge (tools/creature-bones in the source) and come under the app's licence,
GPL-3.0, as are the other built-in sets. (Commands: `insert_set_items set=builtin:creature-bones`; `insert_mesh set=builtin:creature-bones
index=<n>`.)

You can also add files as Parts from elsewhere:

- **Import** in the Tool palette header (or **File > Import**) adds a model file as a new Part.
- In the [Library](interface.md) **Tool** tab, <kbd>Shift</kbd>+double-click a model, or right-click it
  and choose **Append as Part**.

A model you add from a file is always seen. If it lands inside or behind what's there, or is far smaller or larger
(a print-size STL is small next to the start sphere), the view frames it and a line under the view says both sizes:
**Scale to fit** matches it to what was there, **Keep real size** leaves it as the file has it. The start sphere you
haven't touched is hidden (**Show sphere** brings it back); with your own work in the scene only the new Part is shown
(**Show all Parts**). Nothing is deleted, and one Undo takes the import back.

> **Tip:** **Duplicate** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>, also in the command palette as
> **Duplicate Part**) copies the active Part with its layers and attributes, numbers it (`Head` becomes `Head.01`,
> then `Head.02`; a copy of a copy counts on from the same name) and puts it right under the original. Use it to keep a
> safe copy before a destructive step such as a remesh.
> To copy several Parts at once, <kbd>Ctrl</kbd>+click them in the list (or right-click a Part > **Duplicate together**,
> for touch and pen) and press **Duplicate**: each copy lands right under its source.
> **Linked Duplicate** instead makes a copy that shares the mesh and changes with it (rivets, legs, columns); see
> [Linked Duplicates](linked-duplicates.md).

## Show, hide and solo

- The eye on each row shows or hides that Part.
- <kbd>Alt</kbd>+click or <kbd>Shift</kbd>+click an eye to show only that Part (same as **Solo**, from the eye);
  click it again the same way to bring the others back. The eye's tooltip says so.
- Press on an eye and drag down or up the eye column: every row you pass is set to the same state (show or hide,
  whatever the first one becomes). Letting go is one undo step. Drag back and the rows you leave stay as they were.
- On a touch screen or with a pen, rest on an eye for half a second: a small menu offers **Show only this** and
  **Show all**.
- The eye on a folder's row shows or hides every Part in the folder.
- **Solo** shows only the active Part. Click it again to bring the others back. The **Solo** button on the right
  shelf does the same.
- **X-Ray**, next to **Solo**, shows the active Part through the others: the other Parts turn see-through and only
  their nearest surface shows. When only the active Part is shown, it is see-through itself. Click **X-Ray** again
  to make them solid. **View > X-Ray** does the same.
- **See-through**, a slider that appears under the row while X-Ray is on, sets how much X-Ray lets through: 0% is
  solid, 100% a faint ghost, and 70% is the usual X-Ray look. It only changes the view (never the Part or an export),
  brushes, masks and picking work on the visible front surface as always, and it is saved with the project. A
  reference image behind the model stays visible while you sculpt. **View > Render > X-Ray** and the Quick Menu have the same slider.
- **Unhide all** shows every Part.

Every one of these (an eye click, <kbd>Alt</kbd>+click, a drag down the eye column, **Solo**, **Unhide all**) is one
undo step: <kbd>Ctrl</kbd>+<kbd>Z</kbd> puts the eyes back as they were, and **Solo**'s memory of what was shown with
them. The same goes for the commands below.

Hidden Parts aren't drawn, can't be selected with <kbd>Alt</kbd>+click, and are left out of exports.

> **Note:** Part visibility is different from hiding part of a mesh with face groups or a rectangle. That hides
> faces inside one Part; see [Face Groups and visibility](face-groups.md).

## Folders

Folders group Parts in the list, for example the eyes and teeth of a head, so you can hide, show and move them
together.

| To | Do this |
|---|---|
| Make a folder | Click the folder button under the list: a new folder holds the active Part; type its name and press <kbd>Enter</kbd> |
| Put a Part in a folder | Drag its row onto the folder's header, between two of its Parts, or right-click the row > **Folder** > the folder's name |
| Take a Part out | Drag it between Parts outside folders, or right-click it > **Folder** > **Out of the folder** |
| Fold or open a folder | Click its header |
| Rename it | Double-click the header (or right-click > **Rename**) |
| Hide or show all its Parts | Click the eye on the header |
| Move, turn or scale it | Right-click the header > **Move with the gizmo** |
| Copy it | Right-click the header > **Duplicate folder**: its Parts are copied, in the same order, into a new folder named after it (`Eyes` becomes `Eyes 2`), right below the original |
| Remove it | Right-click the header > **Remove folder (keep its Parts)** |

A Part that joins a folder moves to just below the folder's last Part, so a folder's Parts stay together. When the
folder holding the active Part is folded, its header shows the accent bar. **Move with the gizmo** makes one of the
folder's Parts active and turns on the gizmo's **Folder** option, so every visible Part in the folder moves together;
see [All Parts and Folder](gizmo.md#all-parts).

Duplicates and the pieces of a split stay in their Part's folder. Folders are saved in the project; older versions of
SculptForge open the file and simply show no folders.

## Reorder Parts

Drag a Part's row between two others: a line shows where it lands, and the tooltip says what the drop will do (above or
below that row, or into a folder when you drop on its header). Between two Parts of a folder it joins the folder; between
Parts outside folders it leaves it. One undo step. On a touch screen or with the pen, hold the row for half a second
first, then drag. The up and down arrow buttons under the list move the active Part one place at a time. The order
matters for **Merge down** and is the order objects are written to files.

## Merge Parts

- **Merge down...** merges the active Part with the one below it.
- **Merge visible...** merges every visible Part into one new Part called `Merged`. Hidden Parts stay as
  they are.

Merging keeps every attribute, gives each original mesh its own face groups (so you can split them again later) and
matches sculpt layers by name. The merged Part starts with an empty undo history. A Part with
[subdivision levels](subdivision-levels.md) is merged (or split) at the level it is on, which becomes the base of
the result; the status line names the Parts that lost their levels.

Painted textures are kept too: the merged Part gets new Auto UVs and one texture, the size of the largest,
holding each part's paint exactly (texture layers are flattened; parts without a texture are white). On big
meshes the Auto UV takes a while. Scripts can skip it with `keep_texture=false`, which drops the textures.

> **Tip:** Merge first when you want one [voxel remesh](geometry.md#voxel-remesh) to fuse several pieces into a
> single watertight surface.

## Booleans

Booleans combine Parts the way hard-surface and kitbash work does: add one shape to another, cut one out of another,
or keep only where they overlap.

1. Give each Part that takes part a **Boolean**: click the mark after its triangle count (or right-click the row >
   **Boolean**) and pick **Add**, **Subtract** or **Intersect**. The mark shows it: a plus, a bar or two overlapping
   rings; a small ring is **None**.
2. The shown Parts with a Boolean combine **in list order**. The first one is the base; each one below it is added to,
   subtracted from or intersected with what the ones above it made. Move a Part up or down to change the order.
3. While **Preview** is on (in the **Boolean** row under the list), the view shows the result in place of those Parts.
   The Part you are working on shows its mask on the result like any Part (mask it, and the masked area darkens
   in every shading mode). Sculpt or move a Part and the result follows as you go, also while you drag a cutter with
   the Transform gizmo (<kbd>W</kbd>, <kbd>E</kbd>, <kbd>R</kbd>): the cut slides along with it. The cutter you pick
   (Subtract or Intersect) is drawn see-through over the result, so you see the cut under it; **See-through cutter**
   under **Preview** turns that off. <kbd>Esc</kbd> while the button is still down puts the cutter back where the drag
   started (no undo step). A cutter inside the base shows faintly through it. Cutters that don't reach each other are
   cut in one go, so many cutters cost little more than one. Results up to about 350,000 triangles follow the drag; on
   scenes too heavy for that, the last result stays while you move or sculpt a cutter (the cutter itself is drawn as
   it is) and the new result comes when you let go.
   Sculpting the base of such a scene sculpts the result you see, cuts and all; where the brush reaches a cut edge,
   the edge catches up when you let go. The text beside **Preview** says
   how long the last result took, or that it can't be shown (point at it for why).
4. Click **Make Boolean Mesh** (also in the command search, F3) to turn the result into a new Part called `Boolean`,
   below the last source, and make it active. The sources stay as they are, hidden: show one, change it and make the
   mesh again. <kbd>Ctrl</kbd>+<kbd>Z</kbd> takes the new Part away and shows the sources again.

![A cube with a sphere and a slot set to Subtract: the Parts list with the Boolean marks, the result in the view](images/booleans.jpg)

### Blend: a soft seam

A Boolean seam is sharp by default. The **Blend** slider under the **Boolean** row gives the active Part a soft fillet
where it meets the Parts above it, the way distance-field modellers round a merge or a cut:

- The value is the fillet's radius in scene units; 0 is sharp. Drag it with **Preview** on and the view follows. The
  slider runs up to a quarter of the scene's size, or half the Part's smallest side: past that the fillets of the Part's
  two sides would meet across it.
- **Add** fills the crease between the shapes; **Subtract** and **Intersect** round the rim of the cut. Each Part below
  the base has a blend of its own, so a bolt can merge softly while a slot stays crisp. (The base, the first Part with
  a Boolean, has nothing above it to blend with: its slider is off.)
- **Make Boolean Mesh** applies it: the faces near the seam are refined so the fillet reads at any radius, and moved onto
  the rounded surface; everything farther than the radius from the seam is left exactly as it was, face groups, vertex
  paint and UVs included. The result stays watertight. A blend on big Parts takes a while (about half a minute for two
  Parts of a million triangles): Make Boolean Mesh then works in the background, the row shows how far it is, and
  **Cancel** stops it within a second or so and leaves the Parts as they are. Change one of the Parts meanwhile and the
  result is dropped, also leaving them as they are.
- Only creases are rounded: where two faces lie flat on each other (a box standing on a floor, a sphere resting on a
  slab) the join stays flat, and a Part's own sharp edges stay sharp through the blend.
- The blend is saved in the project with the Part's Boolean, and a duplicate keeps it. Scripts: `part_boolean` and
  `boolean_parts` take `blend`.

### Cutters: ready-made shapes to subtract

Press **Add cutter...** in the **Boolean** row (**Tool > Parts**) and pick a shape, then click or drag on the model. The
cutter is added as a new Part, set to **Subtract**, with its middle on the surface point and its up along the surface
normal, so the cut shows at once. If no Part had a Boolean yet, the Part you clicked on becomes the base (**Add**).

| Cutter | What it cuts |
|---|---|
| **Rounded slot** | A long pocket with rounded ends, half its width deep |
| **Countersunk hole** | A hole with a conical seat for a screw head: the width is the head, the shaft is half of it |
| **Chamfered pocket** | A rectangular pocket with a 45 degree chamfer at the rim |
| **Cylinder bore** | A round hole that stops inside the model, twice its width deep |
| **Panel groove** | A long narrow groove with a sloped floor, like a panel line |

- **Size** and **Depth** next to the button are what a click gives the cutter, written in the unit of **Preferences >
  Interface > Units** (mm by default; the readout in the status line says, for example, *12 mm x 36 mm, 6 mm deep*).
  **Auto** is 6% of the scene's largest side, and the shape's own depth. **Ctrl**+click a field to type a number; 0 is
  auto again.
- A **drag** on the model spans the cutter: its long side (a round one's diameter) runs from where you pressed to where
  you let go, centred on the surface under the middle of the drag, which is how you point a slot along a panel.
- The cutter stays armed so you can place a row of them; <kbd>Esc</kbd> (or picking a brush) stops. The model you cut
  stays the active Part; select a cutter in the list to move it with the **Gizmo**, change its **Blend** or turn it off.
  Each cutter is an ordinary Part: sculpt it, duplicate it, set it to **Add** for a boss instead of a pocket.
- **Save active Part as cutter...** (in the same menu) keeps the active Part as your own cutter in the **Cutters**
  folder of your Library. It appears under **Your cutters**, and places at any size (its wider side becomes the width
  and its bounding box centre goes on the surface point, so model it half sunk into a surface, as a cutter would be).
  The file is a plain `.obj`: copy it to share it.
- Scripts: `cutter_list`, `cutter_preset preset=bore x= y= z= nx= ny= nz= size= depth=`, and `cutter_save`.

A [tube](tube.md#cut-with-tube-a-cutter-you-can-keep-editing) can be the cutter: click **Cut with tube** in the Tube tool and the
view carves the Part it lies on with the tube, following every edit of the tube's points and radii.

The **...** button beside **Make Boolean Mesh** holds its options:

| Option | What it does |
|---|---|
| **Weld seams** (on) | The result is one closed surface. Off: each source keeps its own vertices along the cut, so the seam is a hard edge in the shading (and the surface is open there) |
| **Keep face groups** (on) | Each source keeps its face groups, apart from the others'. Off: one face group per source |
| **New face group on cut faces** (on) | The faces a Subtract or Intersect Part leaves on the result get a face group of their own, ready to mask, hide or polish |

Good to know:

- The Boolean is exact: the surfaces are cut along the curves where they cross, and away from the cut the result is
  the Parts' own faces, with their face groups, vertex paint and UVs. It is watertight when the Parts are. Sculpt
  layers are baked in; the mask, hidden faces and subdivision levels don't carry over (each Part takes part at the
  level it is on).
- Faces lying exactly on each other are fine: a cutter flush with the surface opens a clean pocket, and boxes side
  by side merge into one.
- Parts need to be closed: no holes, every edge shared by two faces. A Part with holes, or one that runs through
  itself, makes the Boolean fall back to voxels: the result is closed but remeshed into even quads, without face groups
  or UVs, and the status line says so. A flat sheet has no inside, so it can't take part. To stay exact, close the
  holes first (**Tool > Geometry > Fill Holes**).
- Where a cut meets a face at a sharp angle, smooth shading softens the edge as it does any hard edge. For crisp
  hard-surface edges, shade the result **Flat** (the shading mark in its row), or turn **Weld seams** off.
- A moved [linked copy](linked-duplicates.md) takes part where it is in the scene. A duplicate keeps its Part's Boolean,
  so copies of a cutter cut too.
- Each Part's Boolean is saved in the project.

## Pose all Parts

A character made of many Parts (body, eyes, teeth, armour plates, belts) can be posed in one go instead of Part by
Part:

1. Click **Pose all Parts** under the Parts list. The visible Parts are merged into one light grey **Pose Mesh**
   (the budget is shared by size, so small Parts such as eyes keep their shape; the slider above
   the button (**Pose Mesh: up to N triangles**) sets how detailed it is) and hidden while you
   pose. Each Part is one [face group](masking.md) on it, so Mask by Face group picks whole Parts. A Part with
   [subdivision levels](subdivision-levels.md) joins from a lower level, so even a heavy figure is ready in
   seconds.
2. Pose it with the [Gizmo](gizmo.md) (W move, E scale, R rotate) and masks: mask the body, rotate an arm
   about the shoulder with a falloff for a soft joint. Symmetry poses both sides. The Pose Mesh is small, so every
   drag is instant, and Ctrl+Z steps back through the pose. The Gizmo stays where you put it (Alt+drag an arrow
   to place it on a joint) while you change the mask or sculpt, so you place it once per joint.
3. Click **Apply Pose**. Every Part takes the same moves at full resolution, its sculpt layers, subdivision levels
   and micro level following; the Pose Mesh goes away. The whole pose is **one undo step** across every Part.
   **Cancel Pose** removes the Pose Mesh and leaves the Parts as they were; when the Pose Mesh has moves it asks
   first (**Keep posing** is the default, Enter keeps posing too).

You never lose a pose: Ctrl+Z right after Apply Pose or Cancel Pose brings the Pose Mesh back with every move on it,
and you carry on posing. Ctrl+Shift+Z applies (or cancels) it again. If undo memory fills up later (see Preferences >
Performance), the oldest steps go first; when that takes the pose's way back, the status line says so.

Brush strokes on the Pose Mesh (Move, Clay and the rest) carry over too: Apply Pose moves every Part by what the
strokes moved the Pose Mesh at that spot, blended smoothly between its points, on top of the Gizmo moves; the status
line names the strokes it carried. A Part you edit
while posing (by selecting it in the list) keeps your edit and is left out of the pose; the status line says which.

A [linked copy](linked-duplicates.md) is left out too (shown, not posed): posing it would pose every copy; Make Unique
first. Scripts: `figure_pose_begin triangles=N`, `figure_pose_apply`, `figure_pose_cancel`, `figure_pose_info`.

## Pose with a skeleton

A rigged model in a USD file (`.usda`, or a `.usdz` whose layer is text) keeps its skeleton when you open it: its
joints, how they hang together, the pose it was modelled in (the **bind pose**) and the skin weights that tie each
point to up to four joints. It opens in its **rest pose**, the pose the file shows the skeleton in (often the
same as the bind pose). A Part with a skeleton shows a **Skeleton** section under the Parts list and its joints over
the view (**Show joints**). Requested by Hameron.

1. Tick **Pose joints**. The gizmo switches to Rotate and sits on the selected joint.
2. Click a joint's dot in the view (or pick it in the joint list under the checkboxes) and drag a ring. The joint
   turns and everything below it follows by its weights: turn the shoulder and the arm, hand and fingers come
   along. Each drag is one undo step. With **X symmetry** on, the joint on the other side (by name: `LeftArm` and
   `RightArm`, `arm_l` and `arm_r`, `L_arm` and `R_arm`, `arm.L` and `arm.R`) turns as its mirror image.
3. Every Part bound to the same skeleton (a body, its eyes and teeth) poses with it, as one step.

**Reset pose** goes back to the bind pose exactly; **Rest pose** turns the joints back to the file's rest pose.
**Save pose...** writes the pose to a small `.json` preset, and **Load pose...** applies one to this skeleton or
another with the same joint names. **Apply as Part** adds a copy of the posed Part as a new Part without a
skeleton (the posed Part keeps its pose); **Remove skeleton** takes the skeleton off and leaves the mesh as posed.
The pose is saved in the project.

You can sculpt a posed Part: the next turn of a joint carries your strokes along. The skeleton follows **Subdivide** and the
subdivision levels (**Add Level**, **Lower Level**, **Higher Level**): each new point blends the skin weights of the points it
comes from, so you can pose at any level. A remesh or dynamic topology gives the Part other points than the weights were made
for; the skeleton waits until you are back on that mesh (or remove it). Posing stays interactive on dense meshes: a turn moves only the
points the joint's branch weights.

**Symmetry follows bind pose** (under **Pose joints**, on by default): while a Part with a skeleton is posed, a
mirrored stroke lands where the other side is in the bind pose, not across the world plane. Raise the left arm, sculpt
on the right arm with X symmetry on, and the left arm gets the matching stroke; sculpt the chest of a leaning figure
and the other side of the chest does. It works in the bind pose with the Part's own Symmetry setting (X, Y, Z, Local,
Radial), and the stroke's direction turns with the bones. The dots on the cursor show where each copy lands. Every dab
is mapped on its own, one rigid turn per dab, so keep the brush small against a bend. A dab whose mirror place has no
surface within about two brush radii of the bind pose (fingers touching in the bind pose, a dab in the air) uses the plain
mirror instead, and a Part at its bind pose mirrors as always. Untick the box for the world-plane mirror. Replaying a
recorded stroke uses the pose the Part has at replay time.

Exporting the skeleton and weights (USD, glTF, FBX) comes later; exports write the posed mesh. Scripts:
`skeleton_info`, `skeleton_pose joint=LeftForeArm rotate=0,0,45 symmetry=true`, `skeleton_reset`, `skeleton_rest`,
`skeleton_apply`, `skeleton_remove`, `skeleton_pose_save path=pose.json`, `skeleton_pose_load path=pose.json`.

## Split a Part

- **Split groups** makes one Part per face group. It is available when the active Part has more than one
  face group.
- **Split parts** makes one Part per disconnected piece, largest first.

Both replace the active Part with the pieces. Because a merge keeps each original mesh in its own face group,
**Split groups** undoes a merge.

### Split hidden, masked or unmasked

The **Split** row (**Hidden**, **Masked**, **Unmasked**) takes part of the active Part out into a **new Part just below it**, in the same folder, shown
as the source is and shaded the same way. Each is **one undo step**: <kbd>Ctrl</kbd>+<kbd>Z</kbd> puts the
triangles back and removes the new Part.

| Button | Moves into the new Part | Command |
|---|---|---|
| **Split > Hidden** | the hidden triangles; they are shown in the new Part | `part_split_hidden` |
| **Split > Masked** | the masked triangles; the new Part starts unmasked | `part_split_masked` |
| **Split > Unmasked** | the triangles that are not masked; the masked ones stay | `part_split_unmasked` |
| **Keep original** (checkbox below) | a **copy** of those triangles; the source Part stays as it is, levels and all, and undo just removes the copy | `keep=true` on any of the three |

A triangle counts as **masked when the average mask of its three corners is above 50%**, so a soft mask edge splits
along its middle and a single masked corner doesn't take its neighbours. UVs, face groups, vertex paint and sculpt
layers carry over to both sides.

[Subdivision levels](subdivision-levels.md) can't be cut: the split is made at the level the Part is on, which becomes
its base (undo brings the levels back). To delete instead of split, use **Remove Hidden** or **Delete masked** in
**Tool > Visibility**.

## Transfer shape

**Transfer shape from Part...** (**Tool > Parts**, below Arrays) brings the shape of one Part onto another and keeps
exactly what you mask. Use it to move a sculpt between two versions of the same mesh: a pose or a sculpt pass made on a
duplicate goes back onto the original, one area at a time; a before and after are mixed (the nose from today, the cheeks
from yesterday); a morph target is laid onto a Part.

1. Have two Parts of the **same mesh**: a duplicate, a morph, a before and after (same vertices, same triangles). Select the Part that should change.
2. **Mask what must stay** (see [Masking](masking.md)). The unmasked area takes the shape of the other Part. A soft mask is a soft blend: the shape changes gradually across it, with no ridge.
3. Click **Transfer shape from Part...** (the row shows while another Part has this one's vertex and triangle counts) and pick the source. Parts that are not the same mesh are listed greyed, and the tooltip says why (different vertex count, different triangles).
4. The unmasked area takes the source's shape, blended smoothly into the masked surface. **One undo step.**

| Setting | What it does |
|---|---|
| **Auto-scale** (in the source list) | On by default, and remembered. The source's detail is scaled by the ratio of the two Parts' sizes, measured around the unmasked area, so a copy sculpted at another size still lands at this Part's size. Off: the source's detail is taken as it is |
| Hidden faces | stay as they are, like the mask |

**How it works.** It copies the shape of the surface (how each point sits among its neighbours: curvature and detail), not
the positions, and solves the unmasked area with the masked surface held in place (differential-coordinate surface
editing). Only the unmasked area is solved, so a small area on a dense mesh stays fast; big Parts solve in the
background with a progress bar and **Cancel**. Masked vertices never move, not by a hair. With nothing masked the whole Part takes the source's
shape (positions follow this Part's centre). An area that already has the source's shape is left alone, and the message says so. So is any part of the unmasked area where the two Parts agree (a copy that changed in one place only): the change never leaves a hollow elsewhere.
It works on a Part with sculpt layers (the change lands in the active layer) and does not change symmetry settings.
A Part that is a Forge Sphere Part, a Tube or has a micro level must be baked first.

## Extract a shell

**Make Shell**, in **Tool > Parts > Extract**, makes a new Part from the masked part of the active one: a helmet from the
top of a head, a strap, a sleeve, a piece of armour that fits the surface exactly. It works:

1. Mask the part (hold <kbd>Ctrl</kbd> and paint, or use **Rectangle Mask** / **Lasso Mask**; see [Masking](masking.md)).
2. Click **Make Shell**. The shell appears as a preview, a Part just below the active one.
3. Change **Thickness**, **Edge Smooth**, **Both Sides**, **Corners** or **Border** and the preview follows. Click **Accept** to keep it.

| Setting | What it does |
|---|---|
| **Thickness** | The shell's thickness as a share of the Part's size: 0.015 (the default) is 1.5%. Negative grows it inward; 0 makes a single-sided surface |
| **Edge Smooth** | Smooths the extracted edge, which otherwise follows the mask's triangles in steps. 0 keeps it as masked |
| **Both Sides** | Grows the shell both inward and outward from the surface |
| **Corners** | Triangles instead of quads in the rim where the edge turns sharply (over 50 degrees), so tight corners don't get twisted quads |
| **Border** | The whole rim is triangles instead of quads |

![A cap extracted from the masked top of a sphere, shown with its face groups: outer, inner and rim](images/extract.jpg)

The new Part has three face groups, the outer surface, the inner one and the rim between them (a band of quads), so
you can mask, hide or [split](#split-a-part) them apart. Vertex Paint comes with it; hidden faces are left out.

Accept is one undo step: <kbd>Ctrl</kbd>+<kbd>Z</kbd> on the source Part takes the extracted one away again, and redo
brings it back. A preview you don't accept goes away as soon as you change the source Part or pick another one, and it
is never saved.

## Solidify

**Solidify**, under Make Shell in **Tool > Parts > Extract**, gives a flat, single-sided Part real thickness, in place:
a copy of the surface pushed along the normals becomes the back, and a rim of quads joins the two along every open
edge, so the result is one closed mesh. Use it on a **Plane**, or on a shell made with **Make Shell** at **Thickness** 0:
extract the flat surface first and fit it, then give it its thickness. In the Classic layout the Solidify rows show with
**Edit > Preferences > Interface > Show newer menu rows**.

| Setting | What it does |
|---|---|
| **Thickness** | As a share of the Part's size (0.03 is 3%). Positive grows the back behind the surface; negative grows it in front |
| **Centred** | Half the thickness in front and half behind, so the original surface sits in the middle |

Face groups, UVs and vertex paint stay on both sides; the rim gets a new face group of its own, so you can mask or hide
it. On a Part that is closed already, Solidify says so and changes nothing. One undo step. From a script:
`solidify thickness=0.03 both=false`.

## Panel strips

**Make panel**, in **Tool > Parts > Extract** under Panel strips, turns a region of the surface into a thick inset
panel, the plate of a hard-surface model: the region is cut along its border with a gap, the panel inside it stands
out of the surface (or sinks into it) with walls round it, and its visible edge is bevelled. Pick where the region
comes from, set the sliders and press **Make panel**. In the Classic layout the Panel strips rows show with
**Edit > Preferences > Interface > Show newer menu rows**.

| Setting | What it does |
|---|---|
| **Face group** | The region is the face group picked in **Tool > Face groups** (the number shows under the buttons) |
| **Mask** | The region is the masked area (<kbd>Ctrl</kbd>+drag) |
| **Mask border** | The region is the strip of faces the mask's edge runs through: a panel strip all round the masked area |
| **Gap** | The groove between the panel and the surface round it, as a share of the Part's size (0.01 is 1%). 0 stands the panel on the region's own border |
| **Depth** | How far the panel stands out, as a share of the Part's size. Negative sinks it in; 0 cuts the groove only |
| **Bevel** | How far the bevel cuts back from the visible edge (the top of the wall out, the foot of it when sunk in). 0 leaves it sharp; a low wall holds the bevel to half its height |
| **Segments** | Faces across the bevel: 1 is a flat chamfer, more make it round |
| **Edge Smooth** | Evens out the panel's outline: a mask or face group on a triangle mesh has a staircase edge, and this turns it into a smooth line before the walls stand on it. Needs a Gap; 0 follows the faces exactly |
| **As new Part** | The panel as a closed solid of its own, a new Part; the Part is left as it is |

While a slider is held, the Part shows the panel live, however dense it is: only the region's own faces are rebuilt (on a
background thread, so the view never waits for it) and the Part's faces under the panel are hidden for the drag. Nothing
changes until **Make panel**, which is one undo step. The edge flow follows the region's border: the groove,
the walls and the bevel are rings of quads along it, and the result stays watertight when the Part is. Face groups,
UVs, paint and the mask stay on the faces they were on; the walls and the bevel take the panel's face group, so the
whole panel is selected by one click on it. A gap or a bevel too big for the region or the wall is held back to what
fits, and the status line says so. Parts with subdivision levels or a Micro level need **Freeze Levels** or **Bake
Micro** first; a Part with no border to cut along (the whole closed model) is refused.

The walls show crisp with the Part's shading set to Flat (the **Flat** button at the right edge of the view). From a script:
`panel_strips source=group group=1 gap=0.01 depth=0.02 bevel=0.004 bevel_segments=2 smooth=6`.

## Glass, water and diamond

Any Part can be see-through. In **Render > Materials > This Part** (the same rows are in **Tool > Viewport Look**), pick
**Glass**, **Water** or **Diamond**; **Off** makes it an ordinary Part again. In the Classic layout these rows show
with **Edit > Preferences > Interface > Show newer menu rows**, and always on a Part that is glass already.

| Control | What it does |
|---|---|
| **Transmission** | How see-through the Part is: 1 is clear; less lets the Part's own surface (its colour and paint) show through |
| **Index** | The index of refraction: water 1.33, glass 1.5, diamond 2.42. The higher it is, the more the scene behind the Part bends and the more strongly the edges mirror the environment |
| **Roughness** | How frosted the glass is: 0 shows the scene behind sharp, higher blurs it and softens the reflections. Frosted Glass is 0.4 |
| **Depth** | How much glass gives the full tint, in quarter-sizes of the Part. Thick parts are tinted deeper than thin ones |
| **Tint** | The colour the glass takes on at full depth; white is clear. Water starts with a faint blue-green |
| **Glass recipe** | A ready-made look: **Clear Glass**, **Water**, **Diamond** or **Frosted Glass** ([Material Recipes](fill-layers.md#lay-a-material-recipe) with a material; they need no texture) |

What you see: the Part is drawn after the opaque ones, its far side and then its near side. The scene behind it is
seen through the view ray bent by the index (Snell's law, one bend per Part, worked out in screen space from a copy of
the frame made just before the glass is drawn), the edges reflect the environment more (Fresnel, from the index), the
tint deepens where the glass is thick, and a frosted Part blurs what shows through it. Several glass Parts draw farthest
first, which is right for Parts that don't pass through each other. It works in every shading: the Lit Sphere view uses
the sphere's light, the PBR view the environment. A Part with Adaptive Detail levels is glass like any other.

What it is not: nothing is ray traced. Only what is on screen can show through bent: where the bent ray would leave the
view, the glass shows what is straight behind it, as through a pane, and one glass Part seen through another shows the
opaque scene behind both. Fire (dispersion) and caustics are not drawn at all; send the scene to the
[Render Bridge](render-bridge.md) for those. On a graphics chip that can't make the depth target the tint needs, glass is
drawn clear and the panel says so; on one that can't copy the frame, the scene behind is seen straight.
**Edit > Preferences > Performance > Glass Refraction** turns the bending off on a slow GPU (the copy of the frame is
made only while a glass Part is on screen; scenes without glass are unaffected either way).

Glass is saved in the project, is one undo step, and is copied with the Part. In **glTF / GLB** it is written as
`KHR_materials_transmission`, `KHR_materials_ior` and `KHR_materials_volume` on the Part's material (listed as used, never
required, so a viewer without them shows the Part opaque) and read back from the same three. In **USD** the Part's
material carries the index as `ior` (UsdPreviewSurface) and its roughness, with `opacity` left at 1: USD's opacity is a
cut-out, not glass, so set your renderer's transmission from the index (Blender: Transmission 1 on the imported
material; Omniverse and Houdini read `ior` on UsdPreviewSurface; Apple's AR Quick Look shows the Part opaque). From a
script: `part_glass preset=water`, or `part_glass transmission=0.9 ior=1.7 tint=99ccff depth=2 roughness=0.3`.

## Delete a Part

Click **Delete...** (or right-click a row > **Delete...**) and confirm. Tick **Don't ask again until I quit** in the
pop-up to skip it for the rest of the session (Cancel leaves the asking on), or untick **Edit > Preferences > Interface >
Ask before deleting Parts** to stop it for good; **Ask before merging Parts** does the same for
**Merge down...** and **Merge visible...**. The last Part can't be deleted. **Undo** brings a
deleted Part back with its mesh, its place in the list and its folder.

## Parts in files

| Format | What happens to Parts |
|---|---|
| Project (`.sfproj`) | Every Part is saved with its name, visibility, folder, attributes, layers and active layer; [linked copies](linked-duplicates.md) keep their link |
| OBJ | Each visible Part is an `o` object; on import, `o` objects become Parts, `g` groups become face groups, and a `usemtl` material zone becomes a face group too (a face with its own `g` keeps that group; a file with one material adds none) |
| glTF / GLB | One node and mesh per visible Part, both ways; a [glass](#glass-water-and-diamond) Part keeps its transmission, index and tint |
| FBX | One model per visible Part (with LODs, an LOD group each), both ways |
| USD | One Mesh prim per visible Part, both ways; a skinned mesh (UsdSkel) comes in with its [skeleton](#pose-with-a-skeleton) |
| Bridge | Each visible Part is sent as its own object |
| PLY, STL, splat conversion | The visible Parts are merged into one mesh |

Opening a multi-object file replaces the scene with one Part per object. See [Exporting](exporting.md) for the
details of each format.

## Scripting

Every Part action is a command, so you can use them in the [console](scripting.md), scripts, Python and MCP
agents. Parts are addressed by `index` (0 is the top of the list) or `name`; without either, the active one is
used.

| Command | What it does |
|---|---|
| `part_list` | List the Parts |
| `part_select index=1` | Make a Part active |
| `part_append type=cube` | Add a primitive (`sphere`, `cube`, `plane`, `cylinder`, `cone`, `torus`, `capsule`, `pipe`, `icosphere`, `quadsphere`); `path=` adds a file; `size=` (0.05-2, default 0.35); `low_poly=true` for the Polygon-mode cage; `segments=`, `rings=`, `caps=`, `quad_caps=`, `radius=`, `radius2=`, `height=` |
| `part_primitive segments=16` | Change a fresh primitive's settings and rebuild it (`rings=`, `caps=`, `quad_caps=`, `radius=`, `radius2=`, `height=`, `axis=x|y|z`, `preset=lowpoly` or `dense`; `info=true` reports them) |
| `part_duplicate` | Copy a Part (or `index=` / `name=`); `indices=1,3,4` copies several at once, `folder=Eyes` a whole folder into a new one |
| `part_duplicate_linked` / `part_make_unique` | A [linked copy](linked-duplicates.md) sharing the mesh / break the link |
| `part_mirror_copy axis=x` / `part_mirror_follow follow=false` / `part_mirror_apply` | A [Mirror Copy](linked-duplicates.md#mirror-copy): a linked copy standing as the Part's mirror image, following it live / make it real geometry |
| `part_array count=8 rule=radial` / `part_array_apply` / `part_array_remove` | An [array](linked-duplicates.md#arrays) of live copies (radial, linear, grid, spiral) / make them Parts (`merge=true`: one mesh) / take it away |
| `part_delete name=Helmet` | Delete a Part |
| `part_rename to=Body` | Rename a Part |
| `part_visibility visible=false` | Show or hide (toggles when `visible` is left out); one undo step |
| `part_visibility_set indices=2,3,4 visible=false` | Show or hide several Parts at once; one undo step |
| `part_solo` / `part_show_all` | Solo the active Part (`index=` or `name=` for another one) / show every Part; one undo step each |
| `part_move direction=up` | Move a Part up or down the list |
| `part_folder_new folder=Eyes` | Make a folder holding a Part (`empty=true`: an empty one) |
| `part_set_folder name=EyeL folder=Eyes` | Put a Part into a folder (`folder=` empty: out of its folder) |
| `part_folder_visibility folder=Eyes` | Hide or show a folder's Parts (toggles when `visible` is left out) |
| `part_folder_collapse` / `part_folder_rename` / `part_folder_delete` | Fold or open, rename, remove a folder (`folder=`) |
| `transform translate=0,0.1,0 folder=true` | Transform the visible Parts in the active Part's folder |
| `part_merge_down` / `part_merge_visible` | Merge |
| `part_split_groups` / `part_split_parts` | Split |
| `part_split_hidden` / `part_split_masked` / `part_split_unmasked` | Split off into a new Part (undoable; `keep=true` copies and leaves the source as it is) |
| `part_transfer_shape source=Sculpt-2` | Transfer shape (undoable): the unmasked area takes the shape of Part `source` (or `source_index=`); `auto_scale=false` takes its detail as it is; refuses a source that is not the same mesh and says why |
| `part_shading mode=flat` | Shade a Part `default` (as the scene), `smooth` or `flat` |
| `part_material material=Chrome` | A Part's own Lit Sphere material (`studio`, or `scene` to follow the scene's again); `all=true` for every Part |
| `part_glass preset=glass` | Make a Part `water`, `glass` or `diamond` (`none`: ordinary again); `transmission=`, `ior=`, `tint=`, `depth=`, `roughness=` set the look |
| `material_recipe name=frosted_glass` | Lay a glass look from a Material Recipe: `clear_glass`, `water`, `diamond`, `frosted_glass` |
| `cutter_list` | The cutter presets (`slot`, `countersink`, `chamfer_pocket`, `bore`, `groove`), and your saved cutters in `folder=` |
| `cutter_preset preset=bore x=0 y=1 z=0 size=0.012` | Add a cutter Part set to Subtract on the surface point (`nx=`, `ny=`, `nz=` normal; `depth=`, `length=`, `twist=` degrees; `file=` a saved cutter instead of `preset=`); sizes in scene units |
| `cutter_save path=Cutters/my.obj` | Keep the active Part as a cutter (`overwrite=true` replaces) |
| `part_boolean name=Bolt mode=subtract` | Set a Part's Boolean: `none`, `add`, `subtract` or `intersect` |
| `make_boolean_mesh` | Make Boolean Mesh; `weld=`, `keep_groups=`, `cut_group=` (all `true` by default); `voxel_fallback=false` fails instead of using voxels; `resolution=` (32-512, default 256) for the voxels |
| `boolean_parts op=subtract a=Body b=Bolt` | The Boolean of two Parts into a new Part, whatever their marks (`union`, `subtract`, `intersect`; `a` and `b` are names or list indices); the same options |
| `extract thickness=0.02 smooth=5 double=false` | Preview an Extract shell from the mask; `triangle_corners` / `triangle_border` for a triangle rim; `accept=true` keeps it at once |
| `extract_accept` / `extract_cancel` | Keep or remove the Extract preview |
| `solidify thickness=0.03 both=false` | Give a flat Part thickness in place (a back and a rim of quads; `both=true` centres it) |
| `panel_strips source=group group=1 gap=0.01 depth=0.02` | Make a thick inset panel from a face group (`source=mask` or `mask_border`: the masked area or the strip along its edge); `bevel=`, `bevel_segments=`, `smooth=`, `new_part=true` for a solid of its own |

```text
part_append type=sphere name=EyeL size=0.12; part_duplicate; part_rename to=EyeR
```

## See also

- [Linked Duplicates](linked-duplicates.md): copies that share one mesh
- [Face Groups and visibility](face-groups.md): hide parts of one Part
- [Sculpt layers and blend shapes](layers.md): layers belong to each Part
- [Exporting](exporting.md): how Parts reach other applications
- [Projects, autosave and snapshots](projects.md)
