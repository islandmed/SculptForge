# Face Groups and visibility

![Two sculpted heads](images/shading.jpg)

> **In short:**
> - Face groups divide a Part's surface into named, coloured regions.
> - Use them to hide and isolate areas, build masks and split a model into Parts.
> - **Groups** on the right shelf shows them; **Tool > Face Groups** makes them.

Face Groups (experienced sculptors: Face groups) divide a Part's surface into named regions, shown as flat colours when you turn them on. You use
them to hide and isolate parts of a model so you can reach what you want to sculpt, to build masks, and to
split a model into Parts. This chapter covers creating face groups, the <kbd>Ctrl</kbd>+<kbd>Shift</kbd>
visibility gestures and the **Tool > Face Groups** and **Tool > Visibility** controls.

![Face Groups shown as colours, with the Face Groups sub-palette](images/face-groups.jpg)

## Show face groups

Click **Groups** in the right shelf to colour each face group of the active Part. The same toggle is
**Show face groups** in **Tool > Face Groups** and **Show Face Groups** in the **View** menu. The grouping
buttons turn the colours on for you, so you see the result straight away.

The number next to **Show face groups** is how many face groups are visible right now.

A mesh without face groups is one group. Face Groups come from:

- the grouping buttons below;
- OBJ files: each `g` group becomes a face group, and so does each `usemtl` material zone (a face that has
  its own `g` keeps that group; a file with a single material adds no group). SculptForge writes face groups as
  `g` groups when it exports OBJ;
- Bridge files and SculptForge projects, which keep face groups.

## Create face groups

Open **Tool > Face Groups**. Grouping works on the **visible** part of the Part only; hidden parts keep their
groups. So you can isolate one part and regroup just that part.

| Control | What it does | Command |
|---|---|---|
| **By normals** | A new group wherever the surface folds more than the angle between two neighbouring faces (1 to 90 degrees, default 30). Each flat side of a box becomes its own group; a smooth, curved surface such as a sphere or a rounded body stays one group however far it bends, and only a crease sharper than the angle starts a new one. | `facegroup_auto_by_normals` |
| **By pieces** | One group per disconnected piece, such as separate eyes or buttons in one mesh. | `facegroup_by_connectivity` |
| **From mask** | Masked triangles move into a new group. A quad goes in or out as a whole (by the average mask of its four corners), so the border never cuts a quad along its diagonal; the mesh itself is never changed. | `facegroup_from_mask` |
| **Group by UVs** | One group per UV island: triangles that touch without a UV seam between them share a group. Needs UVs (**Tool > Texture Image > Auto UV** or an imported model's). | `facegroup_uv` |
| **Merge visible** | Everything visible becomes one group. With part of the mesh hidden, the visible part gets a group of its own and the hidden faces keep theirs. | `facegroup_merge_visible` |
| **Clear groups** | Remove all face groups; the whole Part becomes one group again. | `facegroup_clear` |

Each button is one undo step.

<kbd>Ctrl</kbd>+<kbd>W</kbd> is **From mask** and clears the mask. Press it again (nothing masked, nothing else done
since) and the group it just made gets **another colour**, so you can press until it stands out from its neighbours;
each press is one undo step. Script: `facegroup_reroll group=N`.

<kbd>Ctrl</kbd>+<kbd>W</kbd> takes the same triangles **From mask** does (corners averaging above 50% masked). A mask that is
lighter than that everywhere (a heavily blurred edge, a faint stroke) makes no group and no merge: the status bar and a note
over the view say the mask is too light, and **Sharpen Mask** (or painting it again) fixes it. A mask only on hidden
triangles says the masked part is hidden: show it first.

### Smooth group borders

A border cut by **From mask**, **By normals** or the brush follows the mesh's triangles, so it can look jagged.
**Smooth group borders** (the button under the grouping buttons in **Tool > Face Groups**, also in **Tool > Reshape**)
relaxes every border into a clean curve in one click:

- **Strength** (1 to 100) is how far each pass moves a border point toward the middle of its two border neighbours;
  **Iterations** (1 to 100) is how many passes. A low Strength with many Iterations is gentle; a high one with few is quick.
- The border points slide **along the surface**, so the shape and size of the model stay (it doesn't shrink). Points where
  three groups meet, points inside a group and open edges stay where they are.
- The mask holds what it covers (partly masked points move partly), hidden faces stay, and points on a mirror plane of an
  **X**, **Y** or **Z** symmetry stay on it. One undo step.
- It is the brush's **Smooth face group borders only** option (**Sculpt > Brush**) applied to every border at once. Script:
  `smooth_group_borders strength=50 iterations=10` (add `masked=false` to ignore the mask, `symmetry=x` for a mirror plane).

### Group a region you painted

1. Paint a mask over the region with <kbd>Ctrl</kbd> (see [Masking](masking.md)).
2. Point at **From mask** in **Tool > Face Groups**: the faces it will take are outlined on the model (the mask is blended
   across each face, so this shows where the border falls). They clear when the pointer leaves.
3. Click **From mask**.
4. <kbd>Ctrl</kbd> + drag on the background to clear the mask.

## Paint face groups with a brush

The **Face Group** brush gives the triangles under the brush a face group, so you draw a region instead of building
it from a mask. Pick **Face Group** in the brush picker (<kbd>B</kbd>), in **Tool > Face Groups**, or on the bottom
shelf, then drag over the model. The face group colours turn on, and the brush card and the ring show the colour of
the group the next stroke makes.

| Gesture | What it does |
|---|---|
| Drag | A new group each stroke: the triangles under the brush join it (the default). |
| <kbd>Shift</kbd>+click a group, or <kbd>C</kbd> over it | Pick that group: strokes now paint with it, so you can add to a group or give an area back to it. **New group each stroke** in **Tool > Face Groups** starts new groups again. |
| <kbd>Alt</kbd>+drag | Take back the group you press on: its triangles under the brush go to the neighbouring group, so dragging along a border moves it. |
| <kbd>Esc</kbd>, or any other brush | Leave the brush; strokes sculpt again. |

The gestures work the same with the mouse, the pen and a touch. A press that starts just beside the model (with **Lock
camera** on, a drag that starts off it and reaches it) picks or paints a group the same way, and never sculpts.

A triangle joins when any part of it is inside the brush circle. The brush follows the mask (a triangle whose corners
average half masked or more stays as it was), hidden parts, symmetry (the mirror gets the same group) and **Front
faces only**. It works with **Dynamic** on (the new triangles of a later sculpt inherit the group) and on a micro
level (it groups the base triangles under the cursor). Each stroke is one undo step. **Size** sets the brush radius;
**Intensity** does not apply.

## Hide and show parts

Visibility is the main reason to have face groups: hide what is in the way, sculpt what's left, then show
everything again. Hidden parts can't be sculpted, painted or masked, so hiding also protects them.

All of the gestures use <kbd>Ctrl</kbd>+<kbd>Shift</kbd> in the viewport (<kbd>Cmd</kbd>+<kbd>Shift</kbd> on
macOS):

| Gesture | Effect |
|---|---|
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + click a face group, everything shown | Isolate it: show only that group. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + click a face group, something hidden | Hide that group. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + click the isolated group again | Invert the visibility: show everything else instead. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd> + click a face group | Hide that group. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + click the background | Show everything. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + drag a rectangle on the background, around nothing | Reverse the visibility. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + drag | Keep what's inside the rectangle (lasso or circle), hide the rest. The shape is drawn green. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd> + drag | Hide what's inside the rectangle (lasso or circle). The shape is drawn red. |

Whether a drag draws a rectangle, a lasso or a circle is set by **Select Rectangle**, **Select Lasso** and **Select Circle** at the top of
**Tool > Visibility** (Select Rectangle by default), or, with <kbd>Ctrl</kbd>+<kbd>Shift</kbd> held: the
left shelf then shows the selection brush, and clicking the brush tile (or pressing <kbd>B</kbd>) or the stroke tile
picks **Select Rectangle**, **Select Lasso** or **Select Circle**. With **Select Circle**, the press is the centre and the cursor sets the width and height (let go of <kbd>Shift</kbd> mid-drag for a perfect circle; **Draw from corner** and **Keep round** are under the buttons). With **Select Lasso**, the drag traces a free-hand outline that
closes back to where you started; drag around a part as if you were drawing round it with a pen. The drag can
start on the model or on the background.

All shapes work in screen space. With **Faces: Touching** (the default, under the shape buttons) a face counts as inside when any part of it is under the shape as you see it, so a small rectangle on one big low-poly face still takes that face; with **Centre inside** only a face whose centre is under the shape does (on a dense mesh the two look alike). The two triangles of a quad are judged together, so the border never cuts a quad along its diagonal. Both reach triangles on the far side of the model. A lasso that crosses itself leaves out the areas it
encloses twice. You can press or release <kbd>Alt</kbd> while dragging; what counts is whether it is held when
you let go.

With symmetry on (**X**, **Y**, **Z** on the top shelf), the mirror image of the shape counts as inside too, as with
the mask selections: keeping the left eye keeps the right one, and hiding one ear hides both
(`hide_rect` / `hide_lasso symmetry=x`).

SculptForge refuses a change that would hide everything. Every visibility change is one undo
step, so <kbd>Ctrl</kbd>+<kbd>Z</kbd> brings back what you just hid.

### The Visibility sub-palette

Open **Tool > Visibility**:

| Control | What it does | Command |
|---|---|---|
| **Select Rectangle** / **Select Lasso** / **Select Circle** | The shape <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + drag draws: a rectangle, a free-hand lasso or a circle (sent as a lasso). | `hide_rect` / `hide_lasso` |
| **Grow visible** / **Shrink visible** | Walk the shown part's outline one ring of faces at a time, whatever the face groups say: **Grow visible** (<kbd>Ctrl</kbd>+<kbd>]</kbd> or <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>X</kbd>) shows the hidden faces that touch what is shown, **Shrink visible** (<kbd>Ctrl</kbd>+<kbd>[</kbd>) hides the outermost ring of what is shown (refused when that would hide everything). Press again to keep walking: a cap shown on a cylinder grows down the wall ring by ring, then onto the sphere below. With symmetry on, the mirrored side follows, so both sides keep the same ring. Only the active Part's faces change, and each press is one undo step. Available when something is hidden. | `grow_visible` / `shrink_visible` |
| **Hide edge loop** / **Show edge loop** | Take one loop of faces at a time, anywhere on the model. Point at an edge and press <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>E</kbd>: the loop of quads running through that edge is hidden. To bring one back, point at an edge on the hidden part's border and press <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>E</kbd>. With a mouse, pen or finger: click the button, then click or tap edges (the loop is tinted under the pointer); click the button again or press <kbd>Esc</kbd> to stop. A loop ends where it meets triangles or an open border. With symmetry on, the mirrored loop goes too. Each is one undo step. | `hide_edge_loop` / `show_edge_loop` |
| **Grow by groups** / **Shrink by groups** | Step through the neighbouring face groups: isolate a group, then **Grow by groups** shows every whole group that touches what is shown, one ring a press; **Shrink by groups** hides the shown groups that touch the hidden part, taking back what Grow added (refused when that would hide everything). Each press is one undo step. Available when something is hidden. | `facegroup_grow_visible` / `facegroup_shrink_visible` |
| **Show all** | Show every hidden part again. Available when something is hidden. | `show_all` |
| **Invert visible** | Hide what is visible and show what is hidden. | `invert_visibility` |
| **Remove Hidden** | Permanently remove the hidden triangles from the mesh. Undoable. Also <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>H</kbd> (SculptForge key style) and a button in the right-click [Quick Menu](sculpting.md#the-quick-menu). | `delete_hidden` |
| **Delete masked** | Remove the masked triangles (their corners' average mask above 50%). Undoable. Available when something is masked. | `delete_masked` |

**Remove Hidden** and **Delete masked** keep every attribute of what remains (mask, vertex paint, face groups, UVs and sculpt layers).
Use it to cut away parts of a scan or a generated model, or to remove the inside of a mesh after you isolated
the outside.

## Typical workflows

### Work on one part of a character

1. Click **By pieces** (for a mesh made of separate parts) or **By normals**.
2. <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + click the part you want, for example the head.
3. Sculpt. The rest of the body is hidden and can't be touched.
4. <kbd>Ctrl</kbd>+<kbd>Shift</kbd> + click the background to show everything.

### Clean up a scan or a generated model

1. Turn the model so the unwanted piece is on screen.
2. <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd> + drag a rectangle over it to hide it. For an awkward shape,
   pick **Select Lasso** in **Tool > Visibility** first and draw around it.
3. Click **Remove Hidden** in **Tool > Visibility**.

### Split a model into Parts

Group the model, then click **Split groups** in **Tool > Parts**: each face group becomes its own Part.
**Split parts** does the same by disconnected piece. See [Parts](parts.md).

## Face Groups and other tools

- **Masking**: **By face group** in **Tool > Masking** masks one group (see [Masking](masking.md)).
- **Brushes and vertex paint** skip hidden faces.
- **Projects** save face groups and what's hidden; **Bridge** and **OBJ** carry face groups in and out.
- Each Part has its own face groups and visibility. To show and hide whole Parts, use the eye icons and
  **Solo** in **Tool > Parts**.

## Face Groups from a script

| Command | Options |
|---|---|
| `facegroup_auto_by_normals` | `angle` (1-180 degrees, default 30) |
| `facegroup_by_connectivity`, `facegroup_uv`, `facegroup_from_mask`, `facegroup_merge_visible`, `facegroup_clear` | |
| `isolate_facegroup`, `hide_facegroup` | `group` (required): the face group id |
| `show_all`, `invert_visibility`, `delete_hidden`, `facegroup_grow_visible`, `facegroup_shrink_visible` | |
| `hide_rect` | `x0 y0 x1 y1` (-1 to 1, y up), `inside`, `touching` (default true; false = centre inside only), optional `view_proj` matrix; without a view the rectangle spans the mesh seen from the front |
| `hide_lasso` | `points` (required): the outline as `"x0 y0 x1 y1 ..."`, at least 3 points in the same -1 to 1 space; `inside`, `touching`, `view_proj` as for `hide_rect` |

When you isolate or hide a group in the viewport, the console (<kbd>`</kbd>) shows the command with the group's
id, for example `isolate_facegroup group=3`, which you can reuse in scripts.

```sh
sculptforge-cli -c 'open path=robot.obj; face group_by_connectivity; part_split_groups; save_project path=robot.sfproj'
```

> **Not yet:** Group Front, face groups from Vertex Paint, and face group-based crease edges are not available yet.

## See also

- [Masking](masking.md): build masks from face groups and face groups from masks
- [Parts](parts.md): split by groups, show, hide and solo whole Parts
- [Keyboard and mouse reference](shortcuts.md)
