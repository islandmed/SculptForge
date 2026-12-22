# Polygon mode: modelling with points, edges and faces

> **In short:**
> - In the **Tool** panel on the right (not the Library's **Tool** tab), **Polygon > Polygon mode** turns a Part into a cage you edit polygon by polygon.
> - Pick **Points**, **Edges** or **Faces**, select them on the model, and move them with the Gizmo.
> - **Extrude**, **Inset**, **Bevel**, **Edge loop**, **Span**, **Dissolve**, **Merge** and **Collapse** build on the selection, each as one undo step.

Sculpting shapes a surface; Polygon mode builds one. It is for low and medium-density meshes: a box, a cylinder, a
Quad Remesh result, an imported cage. It suits hard-surface blocking, where you want flat sides, clean edges and
openings in exact places, and then you sculpt the result like any other Part. You select a polygon's points, edges or
faces on the model, move them with the Transform gizmo, and run an operation on them. Everything is undoable, and
any brush takes you back to sculpting.

## Where to find it

Open the **Tool** panel on the right (not the Library's **Tool** tab, which holds starter meshes), then **Polygon**. The panel has, from the top:

- **Polygon mode**, the button that turns the mode on and off.
- **Points**, **Edges** and **Faces**: what a click selects.
- **All**, **None**, **Invert**, **Grow**, **Shrink**, **Loop**, **Ring** and **By Group**: selection helpers.
- A line that counts the selection (*12 faces selected of 600*), and **Show hidden selection**: the selected points, edges and faces on the far side of the model are drawn too, dimmer and thinner than the ones facing you, so a selection reads from the front without orbiting (on by default; unselected ones stay hidden).
- **Auto Face group**: every operation that makes new faces puts them in one new face group of its own (see *Operations*). Off by default; remembered in the preferences.
- **Operations**: one button per operation, each with its settings underneath.

## The Polygon menu

<kbd>Shift</kbd>+<kbd>Q</kbd> (or **Tool > Polygon > Polygon menu**, or Search) opens a small menu at the pointer and turns
Polygon mode on if it is off. In Polygon mode a right click on the view opens it too (where a right click opens the Quick Menu
in the other modes, as set in Preferences), and so does a finger or the pen held still on the view (<kbd>Space</kbd> still opens
the Quick Menu). It has **Points**, **Edges** and **Faces**, the selection
helpers, and the operations for what is picked; the operations use the settings in **Tool > Polygon**. An operation closes
the menu. Close it with its **X** button, <kbd>Esc</kbd> or a click outside.

**Shortest path**: select exactly two points, edges or faces (click one, <kbd>Shift</kbd>+click the other) and it selects
the shortest way between them, along the surface.

Every button is an action you can put on a key or a shelf (**Edit > Preferences > Input**).

## Turning it on

Click **Polygon mode** (the button again, <kbd>Esc</kbd> or any brush goes back to sculpting). While the mode is on,
the Part is drawn with its wireframe and with flat faces, so the polygons, hard edges and bevels read as built; both go
back to how they were when you leave (the Part's own shading setting is untouched).

Polygon mode works on a plain mesh. When a Part can't enter it, the status line says why and what to do:

| Part | What to do first |
| --- | --- |
| With subdivision levels | **Tool > Geometry > Remove Above**: the operations rebuild the cage the levels are made from |
| With a Micro level | Remove the Micro level (**Tool > Geometry > Micro Detail**) |
| A Forge Sphere or Tube Part | **Make Mesh** or **Bake** it first: Polygon mode needs a mesh |
| Over 2 million triangles | Quad Remesh it (**Tool > Remesh**) or Decimate it (**Tool > Geometry**) first |

## Symmetry

The symmetry toggles (**X**, **Y**, **Z**, **R** and **Local** in the top bar) work in Polygon mode. With one on, the
selection's mirror partners are drawn dimmer next to it, and these act on both sides as one undo step:

| Does | Under |
| --- | --- |
| **Extrude**, **Inset**, **Bevel**, **Delete**, **Flip** | X, Y, Z, Local and Radial |
| A **gizmo move, turn or scale** of the selection | X, Y, Z and Local (the far side makes the mirrored move; points on the plane stay on it) |

A partner is found by position (within 1/10,000 of the Part's size): a face's partner is the face on the mirrored
corners, an edge's the edge between them. On a mesh that isn't symmetric some elements have no partner; the operation
still runs on the rest and the status line starts with how many were not found. Radial symmetry mirrors the operations but a
gizmo move of the selection says it doesn't follow it yet: turn Radial off to move it. Operations that don't mirror yet
(**Edge loop**, **Span**, **Dissolve**, **Merge**, **Collapse**) are applied to the selection only, not its mirror image, and the status line starts with
"Not mirrored (selection only)"; they work as before.

## Selecting

**Points**, **Edges** and **Faces** pick what a click selects. A quad is one face; a quad's diagonal is no edge.

| On the model | Does |
| --- | --- |
| Click | Select the point, edge or face under the cursor (only that one). The one a click would take lights up as you move. |
| <kbd>Shift</kbd>+click | Add it. |
| <kbd>Ctrl</kbd>+click | Remove it (it lights up red). |
| Drag | Select everything inside the box that faces you. <kbd>Shift</kbd> adds the box, <kbd>Ctrl</kbd> removes it. |
| Drag from empty space | Turns the view, exactly as in sculpt mode (same speed, pivot and **Lock camera** rules). <kbd>Shift</kbd> or <kbd>Ctrl</kbd> held, **Lock camera** (<kbd>Shift</kbd>+<kbd>L</kbd>) on, or **Box select from empty space** (**Tool > Polygon**) on: it draws a selection box instead. |
| Double-click an edge | Select its edge loop: across the quads, on through every vertex with four edges, until it comes back round or meets a pole or a border. |
| Double-click a face | Select its whole face group. |
| Click the background | Deselect everything. |
| <kbd>Alt</kbd>, right-drag, middle-drag, <kbd>Space</kbd> | Navigate as usual (over the model too). |

Switching between Points, Edges and Faces converts the selection: a face's points, a face's edges, or the faces
whose points (or edges) are all selected.

- **All**, **None** and **Invert** do what they say.
- **Grow** adds every point, edge or face touching a selected one; **Shrink** takes the selection's border back
  (a closed edge loop keeps every edge).
- **Loop** extends each selected edge to its edge loop; **Ring** to its edge ring, the edges across the quads
  beside it (what an added edge loop would cut through).
- **By Group** extends the selection to the whole face groups the selected faces are in.

Selected faces are drawn in orange over the model, on the side facing you, edges as orange lines and points as orange
dots. The selection belongs to the active Part. Picking another Part, or changing the mesh's polygons (remeshing,
Dynamic topology, an operation that adds faces), drops it. It isn't part of undo, and it stays while you move it.

## Moving the selection

The [Transform gizmo](gizmo.md) works inside Polygon mode: <kbd>W</kbd> Move, <kbd>E</kbd> Scale and <kbd>R</kbd>
Rotate move **only the selection**, and the gizmo sits at its centre. Each drag is one undo step and the selection
stays selected, so you can push a face out, scale it down and push again. Off the handles a drag still box-selects.

**The axes follow the surface.** With points, edges or faces selected, the gizmo's axes point along the selection's
average normal (Y out of the surface), so Move, Scale and Rotate work along an angled or curved surface instead of the
world's X, Y and Z: push a face out along its own normal with the Y arrow, slide a loop along the side it sits on. In
**Tool > Transform > Pivot**, **World** puts the gizmo back on the world axes and **Surface** on the selection's normal
(the default in Polygon mode, saved with the project). **Reset** keeps whichever is on. Alt+click on the model still
places a surface frame of your own, which wins until you click **World** or **Surface**.
<kbd>Q</kbd> (Draw) is back to sculpting: it puts the gizmo away and leaves Polygon mode too.

## Operations

Every operation runs on the selection and is one undo step. **Delete** removes the selected faces (points and edges
delete the faces they fully cover). **Flip** turns the selected faces inside out. The modelling operations below each
have their settings under their button. Drag a slider and the result previews on the model as an outline; let go and
nothing has changed until you click the operation's button.

An operation that needs whole faces tells you so when only some of a face's points are selected: switch to Faces, or
select whole faces. One that needs something else (edges for **Edge loop**, two borders for **Span**) says so in the
status line and leaves the Part as it was.

**Auto Face group.** Extrude's side walls and Span's band always get a face group of their own; Inset's rim and Bevel's
faces have a checkbox for it (**Rim group**, **New face group**). Turn on **Auto Face group** at the top of the
operations and every operation does it, the same way: the new faces (walls, rim, bevel, band) share one new group, and
the faces you inset or extrude, which are the original ones moved, keep theirs. The checkboxes are then on and greyed out. It is one
setting for all of them, off by default, and saved with your preferences; a console or script call can pass
`auto_group=true` to `poly_op` for the same.

<!-- BEGIN op: extrude -->
### Extrude

**Extrude** pushes the selected faces out along their normals and joins them to the surface with new side walls
(quads, in a face group of their own, so one double-click selects them afterwards). The cap keeps its face group,
UVs and paint. With a negative **Distance** the faces sink in instead.

| Setting | Does |
| --- | --- |
| **Distance** | How far out (negative: in), as a fraction of the Part's size, so the same slider position means the same on a small and a big Part. 0 builds the walls flat, ready for the gizmo. |
| **Inset** | Narrows the cap first, so the walls slant inward (a boss, a tapered plate), by this fraction of the selected region's narrowest width: 0.1 on one cell of a grid takes a tenth of the cell off each side, whatever the Part's size. Too deep an inset is scaled back rather than folding the cap. |
| **Individual** | Each face on its own: every face gets its own walls, with a groove down to the surface between neighbours. Off: the connected selection moves as one region, with walls only on its border. |
| **Even thickness** | Where the selection bends (two sides of a box), every face still moves the full distance along its own normal. Off: the shared edge moves along the averaged normal and comes out less. |
| **Keep shape** | The whole region moves along one direction (its average normal) and keeps its shape, instead of inflating along each point's normal. |
| **Close bottom** | On by default. When the selection is a whole open patch (a plane, a sheet, a lid), the original faces stay behind the walls, facing outward, so the result is a closed solid instead of a hollow shell. A selection with a border on the surface (a side of a cube, cells in the middle of a plane) is unchanged; so is **Individual**. Untick it for the open shell. |
| **Edges along normals** | In **Edges**: the strip stands on the surface instead of extending it. |

In **Edges**, Extrude takes the selected open border edges (a plane's rim, the edge of a hole) and extends the surface
with a strip of quads; corners go out diagonally so the strip is as wide at a corner as along an edge.

**Tip:** the cap stays selected, so set **Distance** to 0, click Extrude, then drag the cap with the gizmo
(<kbd>W</kbd>): the shape follows your hand instead of a number, and the walls follow it.

**Limit:** edges with a face on both sides are left alone, so a closed mesh has no border to wall: select a whole closed
mesh and the surface just moves out (an exact offset). Extrude does not work on Points.
<!-- END op: extrude -->

<!-- BEGIN op: inset -->
### Inset

**Inset** shrinks the selected faces inward and fills the gap with a rim of quads: the way to cut a panel line, a
frame or a sunken button into a flat side.

| Setting | Does |
| --- | --- |
| **Thickness** | How far the border moves in, as a share from 0 to 1 of the most the selected faces can take (0.25 by default). At 1 the inner faces keep a fifth of their size, never thinner, so a face can't turn inside out. With **Each face**, each polygon's own share. |
| **Depth** | How far the inner faces move along their normal, as a fraction of the Part's size: negative sinks them into the surface, positive raises them. |
| **Each face** | Every selected face is inset by itself instead of the selection as one shape. |
| **Rim group** | The rim joins one new face group instead of its faces' groups, so a double-click selects the rim alone afterwards. |

The inner faces stay selected, so a second Inset, an Extrude or a gizmo move continues from them. The rim keeps the
face group of the face it came from, UVs stay continuous (a painted texture follows), and a crease or UV seam on the
old border stays on it.

**Tip:** select a side with a double-click, Inset with a Thickness of 0.1 to 0.25 and a negative Depth for a sunken panel, then
Inset again for a second frame inside the first.

**Limit:** a selection that is a whole closed Part has no border to inset from; turn on **Each face** there.
<!-- END op: inset -->

<!-- BEGIN op: bevel -->
### Bevel

**Bevel** rounds or chamfers the selected edges: each edge becomes a strip of faces across, and the faces on either side
are cut back. With Faces picked, the border of the selection is bevelled (select one side of a box and its outline
rounds, the faces inside stay as they are); if the whole Part is selected, its sharp edges (over 30 degrees) are bevelled.
With Points picked, the points are cut off instead (a corner of a box becomes a triangle, or a rounded cap).

| Setting | Does |
| --- | --- |
| **Width** | How far each face is cut back, as a fraction of the Part's size. |
| **Segments** | Faces across the strip. 1 is a flat chamfer; 3 or more reads as a rounded edge. |
| **Profile** | The strip's shape. 0.25 is flat whatever the segments, 0.5 is round (a quarter circle on a square edge), 1 is nearly square, below 0.25 bends inward. |
| **Limit width** | Holds the width back so no two cuts meet or cross on an edge. Leave it on unless you want cuts to overlap on purpose. |
| **New face group** | The bevel's faces get a face group of their own, so one double-click selects them again. |

Where bevelled edges meet, two join in a mitre and three or more in a rounded corner (a box corner becomes a piece of
a sphere). A bevel that ends in the middle of a surface keeps the vertex there; one that ends at a face cuts that
face's corner round. Faces keep their face groups, UVs, mask and paint, and the bevel's faces are selected afterwards.

**Tip:** bevel with 3 or more Segments for a rounded edge that still catches light when you sculpt on it, or with 1
Segment for a flat chamfer; drag **Width** with one edge selected to see the choice before you commit.

**Limit:** open (border) edges and edges shared by more than two faces are left alone, and the status line counts them.
<!-- END op: bevel -->

<!-- BEGIN op: edge-loop -->
### Edge loops

**Edge loop** adds new loops of edges across the ring of quads through the selected edge: the quickest way to put more
polygons where a model needs them (a knuckle, a neck, an edge about to be rounded). In **Edges**, click one edge
(**Ring** shows the ring it would cut through) and click **Edge loop**: every quad of the ring is split and the new
loop is selected, so a <kbd>W</kbd> drag moves it at once.

| Setting | Does |
| --- | --- |
| **Loops** | How many loops go into each quad of the ring, evenly spaced. |
| **Position** | Where across the quads they go: 0.5 is centred, towards 0 or 1 they move close to either side of the ring. |

Face groups, UVs, seams, creases, vertex paint and the mask carry over to the new polygons. Edges on several rings cut
every one of them in one step.

**Tip:** to tighten a hard edge, put loops close beside it (Loops 2, Position near 0 on a ring across the edge); the
new loops stay selected, so a <kbd>W</kbd> drag or a Scale (<kbd>E</kbd>) adjusts them at once.

**Limit:** the loop runs round the model, or stops where the ring ends: at an open border (that edge is split too), at a
triangle (it is split in two, so a cylinder's cap stays closed) or at a quad the ring already crossed. A Faces or Points
selection is refused with a pointer to Edges.
<!-- END op: edge-loop -->

<!-- BEGIN op: dissolve -->
### Dissolve

**Dissolve** takes the selected edges out and keeps the surface around them: the faces on both sides of each edge
become one face. Select a whole edge loop (double-click an edge in **Edges**, or **Loop**) and the strip of faces it ran
through merges; the points the loop leaves with only two edges go too, so a model made of quads comes out as quads. It
is how you take a ring of detail back out, or remove one edge that is in the way.

| Setting | Does |
| --- | --- |
| **Remove leftover points** | On: the points left with only two edges (the straight-through points of a loop) go. Off: they stay as extra corners of the merged faces. |

Faces here have three or four sides, so a merged face with more is cut into quads along the squarest chords (and one
triangle for an odd count); the status line says how many. Face groups, UVs, creases, paint and the mask carry over; a
merged face takes the face group of the first face it was made from.

**Tip:** to remove a loop and keep quads, select the whole loop. One edge between two regular quads leaves a six-sided
face that has no better cut than the edge just dissolved, so Dissolve says nothing would change and leaves the mesh alone.

**Limit:** left alone, and counted in the status line: open border edges and edges shared by more than two faces, UV
seams (dissolving them would stretch the texture: clear the seam first), edges between a hidden and a shown face, and
any group of edges that would merge faces into one with a hole in it (select fewer edges). Faces or points selected
instead of edges are refused with a pointer to Edges.
<!-- END op: dissolve -->

<!-- BEGIN op: merge -->
### Merge and Collapse

**Merge** welds all the selected points into one point at their centre: close a gap between two corners, or pull a
selected edge or face to a single point. **Collapse** does it per group: every connected group of selected points (each
selected edge, each run of selected faces) shrinks to one point at its own centre, and groups apart stay apart.
Both work on points, edges and faces. Faces left with fewer than three different corners go, so a quad beside a
collapsed edge becomes a triangle. The merged point takes the average mask and paint of the points it replaced, and
stays selected.

**Tip:** Collapse an edge to remove a short edge and its two points in one go; Collapse a selected face to turn it into
a single corner. To join two separate points, select both and use Merge.

**Limit:** a weld that would double an edge, or pinch a closed model in two where the points are not next to each other,
is refused and says so; select points that share an edge (or sit on a border) instead.
<!-- END op: merge -->

<!-- BEGIN op: span -->
### Span

**Span** joins two edge loops or two face selections with new faces. Select the border edges of two openings
(double-click an edge on each border; <kbd>Shift</kbd> for the second) and Span fills the gap between them with a
band of quads, wound with the surface on both sides. Select faces on two sides instead and Span removes them and joins
the two openings: a tunnel through a block, a handle between two shells. Select one whole border loop and Span closes
it across its width (a slot gets a grid, not a fan).

| Setting | Does |
| --- | --- |
| **Segments** | Rings of faces across the gap. |
| **Twist** | Turns which vertex pairs with which on two loops. |
| **Reverse** | Pairs the second border the other way round, for a piece that is wound inside out. |

Borders with different numbers of edges pair by distance along each border, and the odd triangles are spread evenly
round the band. The band is a face group of its own and stays selected afterwards, ready to move or smooth.

**Tip:** if the preview shows a crossed or pinched band, drag **Twist** until it runs straight, or turn on **Reverse**.

**Undo:** one Undo takes the band away and selects the borders again, as they were before Span (Redo selects the band).

**Limit:** Span needs exactly two borders (or one closed one): with a different number the status line says so and
nothing changes.
<!-- END op: span -->

## Block out, then sculpt

1. Start from a simple Part: **Tool > Parts > Append** a cube or a cylinder, or Quad Remesh a rough form so it is
   made of quads.
2. Turn on **Polygon mode** and block out in big moves: Extrude a side, drag it with the gizmo, Inset a panel, Span two
   faces into a handle.
3. Add polygons only where you need them with **Edge loop**, and round the hard edges with **Bevel**.
4. Leave the mode (<kbd>Esc</kbd>) and sculpt: add subdivision levels (**Add Level**, <kbd>Ctrl</kbd>+<kbd>D</kbd>) or
   remesh, then use the brushes as usual.

Polygon mode needs a Part without subdivision levels, so model first, sculpt after. To come back to the cage later,
remove the levels above it (**Remove Above**); the detail sculpted on them goes with them.

## Undo

Each operation, and each gizmo drag, is one undo step, and <kbd>Ctrl</kbd>+<kbd>Z</kbd> puts the Part back exactly. The
selection itself is not part of undo.

## Scripting

Polygon mode is driven by three commands (the console shows every click as one of them):

| Command | Does |
| --- | --- |
| `poly_mode` | whether the active Part can enter Polygon mode and its counts; `element=points` / `edges` / `faces` picks what is selected |
| `poly_select` | `op=point` / `edge` / `face` with `index=N`; `loop` / `ring` with an edge's index; `group` with `group=N`; `rect` with `x0 y0 x1 y1`; `grow`, `shrink`, `all`, `none`, `invert`, `info`; `add` / `remove` instead of replacing |
| `poly_op` | `op=list` names the operations and their parameters; `symmetry=x` (and `radial=6 radial_axis=y`, `local=true`) also runs it on the mirror image; `op=delete`, `op=flip`, `op=extrude distance=0.1`, `op=inset thickness=0.1 depth=-0.05`, `op=bevel width=0.02 segments=3`, `op=edge_loop count=2 position=0.3`, `op=span segments=2`; parameters as `name=value` |
| `transform` | `selection=true` moves only the selection (what a gizmo drag runs); with `symmetry=x` its mirror image moves the mirrored way |
