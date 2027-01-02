# Moving, rotating and posing (Gizmo)

![A figure posed with the Gizmo](images/wn-0120-pose.jpg)

> **In short:**
> - The Gizmo moves, rotates and scales a whole Part, or only its unmasked part.
> - Use it to place parts, fix proportions and pose a limb from its pivot.
> - Hold <kbd>Shift</kbd> while dragging to snap.

The Gizmo moves, rotates and scales a whole Part, or only the part of it you haven't masked. Use it to
place parts (an eye in its socket, a sword in a hand), to fix proportions, and to pose: mask the body, put the
pivot at the shoulder and swing the arm. It works, with the same keys.

![The Gizmo's Move, Scale and Rotate modes; the handle under the cursor turns yellow](images/gizmo-modes.jpg)

## The modes

Press a key, or click the button on the top shelf (they're also in **Sculpt > Symmetry & Gizmo**):

| Key | Mode | What you drag |
|---|---|---|
| <kbd>W</kbd> | **Move** | An **arrow** moves along that axis. A **square** moves in its plane. The **ring in the centre** moves freely in the view plane |
| <kbd>E</kbd> | **Scale** | A **ball** at the end of an axis stretches along it. The **ball in the centre** scales evenly: drag right or up to grow, left or down to shrink |
| <kbd>R</kbd> | **Rotate** | A **ring** turns about that axis. The **outer white ring** turns about the view direction |
| <kbd>Shift</kbd>+<kbd>W</kbd> | **All** | Every handle at once: see [All handles at once](#all-handles-at-once) |
| <kbd>Q</kbd> | **Draw** | Back to sculpting: brushes work again and the gizmo goes away |

In the Front, Side and Top views one axis points straight at you and has no direction on screen: its arrow (or ball) stands on a diagonal instead, and dragging along it moves (or stretches) along the view direction. Pressing the same key again also goes back to Draw. X is red, Y green and Z blue; the handle under the cursor
turns yellow. While the gizmo is on, dragging anywhere off its handles still turns, pans and zooms the view, and
<kbd>Ctrl</kbd> still paints the mask, so you can mask and move without leaving the gizmo.

While you drag, the amount shows beside the gizmo (the distance, the angle or the percentage), and a rotation
draws the swept angle as a slice. Each drag is **one undo step** (<kbd>Ctrl</kbd>+<kbd>Z</kbd>), and the gizmo
goes back with it.

### All handles at once

**All** (<kbd>Shift</kbd>+<kbd>W</kbd>, or **All** beside Rotate) puts move, rotate and scale on one gizmo, so you
can place, turn and size a part without switching modes:

- Each axis is a thin line with a **ball** part way out and an **arrow** at its end, well inside the rings. The
  arrow (and the line) moves along that axis; the ball stretches along it. An axis that points straight at you
  (one in every Front, Side and Top view) has no direction on screen, so its line, ball and arrow stand on a
  diagonal of their own, away from the other axes: drag along it to move or stretch along the view direction.
- The **squares** between the axes move in their plane, and the **ring in the centre** moves freely, as in Move. The
  four small **triangles** on the diagonals, inside the rings, also move freely in the view plane: the arrows move
  along their axes, the triangles move in space.
- The **rings** turn about each axis and the **white ring** around them turns in the view, as in Rotate. A ring
  seen edge-on (the red ring in the Front view) is a faint line, so the axis lines lying along it stay clear; it has
  a **dot** at each end of that line, between the arrow heads and the white ring: drag a dot along its line (up or down
  for the red ring in the Front view) to turn about that axis (the surface facing you follows the pointer). Rest the pointer beside a dot and the status bar says
  the ring is edge-on.
- The thin **white ring** on the very outside scales evenly about the pivot: it lights up and says **Scale all** under the
  pointer; drag it away from the centre to grow, toward the centre to shrink (the size follows how far the pointer is from
  the pivot, so where you grab it is 100%). <kbd>Shift</kbd> snaps to 10% steps; one undo step per drag.

![All mode: each axis a line with its scale ball and move arrow inside the rings (X lit up under the cursor), the squares between them, the white view ring, the thin white scale ring outermost](images/gizmo-all.jpg)

**Arrows outside** (in the Gizmo panel while All is on; off by default) moves the arrow heads out beyond the rings and
past the thin white outer ring too, at the end of each axis, with the edge-on rings' dots just past the heads. What you
grab follows what is drawn.

Where handles cross, the one you see on top is the one you get: the centre first, then the balls, an arrow on its line
(over the outer ring where it crosses it), the triangles, the outer ring, then a square over a ring. Snapping, the readout, posing with a mask, <kbd>Alt</kbd>+drag for the
pivot and one undo step per drag all work as in the single modes. Scripts switch modes with
`gizmo_mode mode=all` (or `move`, `scale`, `rotate`, `draw`); like every action, **All** can take another key in
**Edit > Preferences > Hotkeys**.

### The gizmo's look

**Sculpt > Draw & Tablet > Camera > Transform gizmo**, and **Look** in the Gizmo panel, set how the handles are drawn, live on the canvas:

- **Handle size** (70% to 160%): how big the arrows and rings are on screen, on top of the UI scale.
- **Line weight** (50% to 200%): how thick the lines are.
- **Opacity** (30% to 100%): how solid the gizmo is at rest.
- **Fade while dragging** (on by default) and **Opacity while dragging** (50% by default): while you hold a handle the whole
  gizmo fades, so the model under it shows; the readout stays clear. Off: it stays as drawn.
- **Reset gizmo look** puts all of them back (it is greyed out when nothing was changed). They are saved with your
  preferences. The corner axes keep their own **Gizmo size** (see Navigation).

### Snapping

Hold <kbd>Shift</kbd> while dragging to snap:

- **Rotate**: 15 degree steps.
- **Move**: whole steps of the grid, a round number about a twentieth of the model's size (0.1, 0.2, 0.5, 1...).
- **Scale**: 10% steps.

You can press and release <kbd>Shift</kbd> during the drag.

### What Ctrl, Alt and Shift change

Rest the pointer on a handle for a moment and a tooltip lists what it does, then one key per line:

| Handle | <kbd>Shift</kbd> | <kbd>Ctrl</kbd> | <kbd>Alt</kbd> |
|---|---|---|---|
| **Move** arrow | grid steps | copy, then move the copy ([below](#copying-a-piece-inside-the-part)) | **turn the gizmo toward the pointer** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>: 15 degree steps) |
| **Move** square, centre | grid steps | copy, then move the copy | move the gizmo only |
| **Rotate** (ring) | 15 degree steps | (just turns) | turn the gizmo's axes only |
| **Scale** ball on an axis | 10% steps | **clip** flat from this end (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>: from the far end) | the far side stays put |
| **Scale** evenly (centre, outer ring) | 10% steps | | |

- **Clip** (<kbd>Ctrl</kbd>+drag a scale ball): drag the ball toward the centre and a flat plane comes in from that end,
  across the axis; everything past it is pressed flat onto it (the base of a statue, a flat cut on a crate). Drag back
  out to clip less. Masked parts stay. <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+drag the ball flattens from the far end instead.
- **Inflate** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag any scale handle): everything that moves swells straight out along
  the surface (drag the other way to shrink it in), the mask holding what it covers.
- **From the opposite side** (<kbd>Alt</kbd>+drag a scale ball): the far end of what moves stays put and only the side
  you grab stretches or shrinks, like pulling a box's lid without moving its floor.

Each is one undo step. Clip and Inflate change the mesh's shape, so they are not for a Part in a linked copy group (use
**Make Unique** first).

### Turning the gizmo without moving the model

Hold <kbd>Alt</kbd> and drag one of the Move arrows: the whole gizmo swings so that arrow points where the pointer goes,
and the model does not move (it is not an undo step). Add <kbd>Ctrl</kbd> (or <kbd>Shift</kbd>) to turn in 15 degree steps.
Alt+drag a Rotate ring turns the axes about that ring the same way. While the axes are turned, **Reset gizmo orientation**
shows in the Gizmo panel (and in Search, <kbd>F3</kbd>) and puts them back to the world's, or the surface's with **Surface**;
the pivot stays where it is. To slide the pivot, <kbd>Alt</kbd>+drag a square or the centre, or <kbd>Alt</kbd>+click the model.

### Lining the gizmo up with the surface

<kbd>Alt</kbd>+click the model puts the pivot on that spot and turns the gizmo's axes to the surface there (or click
**To Surface** in the Gizmo panel, then click the model), so an arrow points straight out of the surface: move or scale
along the surface normal, or turn about it. **Reset** puts the pivot and axes back.

## Moving only part of a Part

The gizmo respects the [mask](masking.md): masked parts stay where they are, partly masked parts move partly,
and hidden parts never move. To move only the head of a figure, mask everything else (or paint the mask on the
head and invert it with <kbd>Ctrl</kbd>+click on the background), then drag.

Turn **Mask** off in the Gizmo panel to move the whole Part whatever the mask.

### Copying a piece inside the Part

<kbd>Ctrl</kbd>+drag a move handle (an arrow, a square or the centre) to copy before you move. The unmasked part (everything, when nothing is masked) is copied
inside the same Part as a loose shell in a **new face group**; the original stays where it was and is masked, and the
copy stays active, so the drag moves the copy. It is a good way to block out repeated pieces (a row of teeth, plates,
a second horn) without a Part for each. A click that moves nothing makes no copy, and each copy and move is its own undo
step. Turn on **Duplicate on drag** in the Gizmo panel to copy on every drag of a move handle instead, for a pen or a finger.
It works whichever stroke mode is picked (Dots, Lasso, Rect, Circle or Polyline). On a **Tube** Part the copy is a whole new
Part, curve points and all, and the drag moves the copy.

A Part with subdivision levels, paint layers, a Tube, Forge Spheres or a rig can't be copied this way (use **Duplicate**
in the Parts list); a Part in a linked copy group neither. Script: `duplicate_unmasked`.

## Posing a limb

1. Mask what should stay: for an arm, everything but the arm (<kbd>Ctrl</kbd>+paint, or **Lasso Mask**).
2. Press <kbd>R</kbd>. The gizmo jumps to the centre of the unmasked arm.
3. Put the pivot at the joint: hold <kbd>Alt</kbd> and click the model at the shoulder or elbow. (Or click
   **To Surface**, then click the model.)
4. Raise **Falloff** in the Gizmo panel, for example to 15%. The turn then eases in over that distance from
   the mask's edge, so the joint bends smoothly instead of creasing along the mask line.
5. Drag a ring. Release, then drag again to refine; each drag is its own undo step.

![Posing: upper arm masked, pivot at the elbow (left); the forearm turning with a 29% falloff (right)](images/gizmo-pose.jpg)

Falloff only ever eases in on the unmasked side: the masked part stays exactly where it was. It is measured
along the surface, as a share of the Part's size, so it bends the same way on a rough model and on one with
millions of polygons. It reaches at most half of each free area, so a small one (an eye, a strip of jaw) still
moves all the way in its middle.

### Symmetry

With **X**, **Y** or **Z** symmetry on (top shelf), a masked transform is mirrored: the unmasked part on the
other side of the symmetry plane takes the mirror image of the move, so both arms rise together. Points on the
plane only slide along it, so the middle never tears. With the pivot on the plane (both halves of a jaw free),
the side you drag toward, or the side of the ring you grab, leads and the other half mirrors it. This needs a
mask; a Part moved as a whole just moves.

### A left and a right Part that move together

Make the second one a [Mirror Copy](linked-duplicates.md#mirror-copy) of the first (a left and a right ear): it shares
the mesh and stands as its mirror image, so every Gizmo move, turn or scale of the first is mirrored on it as you drag.

## The pivot

The pivot is the point rotation and scaling turn about, and where the gizmo sits. It starts at the centre of what
will move (the Part, or its unmasked part) and follows it when you change the mask or pick another Part.
The gizmo travels with what you move: drag a Move handle and the pivot goes along with the Part during the drag and stays
there after it (turning and scaling happen about the pivot, which stays).

### Where the pivot sits

**Pivot at** in the Gizmo panel chooses where the pivot goes by itself (kept until you quit):

- **Unmasked centre** (the default): the middle of what moves, the Part or its unmasked part.
- **Centre of mass**: where the Part's surface balances (every triangle counted by its area), whatever the mask.
- **Masked centre**: the middle of the masked zone. With nothing masked, the pivot stays at the unmasked centre.
- **Mask border centre**: the middle of the ring where masked meets free, a joint to turn a limb about. With no border, the
  pivot stays at the unmasked centre.

Each is also a command in Search (<kbd>F3</kbd>). Alt+drag, Alt+click or typing still place the pivot by hand; **Reset**
returns it to the chosen centre.

| To | Do this |
|---|---|
| Move the gizmo without moving the model | <kbd>Alt</kbd>+drag a Move square or the centre |
| Turn the gizmo's axes without turning the model | <kbd>Alt</kbd>+drag a Move arrow (toward the pointer) or a Rotate ring (about it); **Reset gizmo orientation** undoes it |
| Put the pivot at the centre of mass, the masked zone or the mask border | **Pivot at** in the Gizmo panel ([below](#where-the-pivot-sits)) |
| Put the pivot on the surface | <kbd>Alt</kbd>+click the model, or **To Surface** then click the model |
| Type the pivot | The three numbers under the mode buttons in the Gizmo panel |
| Go back to the centre, with world axes | **Reset** |
| Put the Part's bounding-box centre on the world origin 0,0,0 | **Center on origin** (one undo step; with **All Parts** every visible Part moves together and keeps its place among the others) |
| Rest the Part on the floor (lowest point at Y = 0) | **Drop to floor** |

After a drag the gizmo moves (and with **Surface** axes, turns) with what it moved.

### World or Surface axes

**World** keeps the gizmo's arrows and rings on the world's X, Y and Z. **Surface** lines them up with the
surface where you put the pivot (Y along the surface normal) and turns them with your rotations, which is handy
for sliding a part along itself, or for twisting a forearm about its own length.

## Typing exact values

The **Gizmo** panel opens in the corner of the canvas while the gizmo is on. Under the options it has **Move** (X, Y,
Z), **Rotate** (degrees about X, then Y, then Z) and **Scale** (percent). Type the amounts and click **Apply**: the
model moves, turns and scales by them about the pivot, along the gizmo's axes, in one undo step.

**Clear** sets them back to 0 and 100%. The values stay after Apply, so clicking Apply again repeats the step (rotate
by 15 degrees, again, again).

## All Parts

Turn on **All Parts** in the panel to move every visible Part together, for
example to turn a whole character with its eyes, teeth and clothes. The pivot is the centre of all of them. Each
Part gets its own undo step: undo goes back in the active Part, and selecting another Part undoes its
part.

**Folder**, beside it, moves the visible Parts in the active Part's [folder](parts.md#folders) together, for
example both eyes. Right-click a folder's header in the Parts list > **Move with the gizmo** turns it on for you.

## What a transform keeps

A transform only changes where the vertices are. Face Groups, quads, UVs, vertex paint, textures, the mask and the
topology stay as they are. With **Base mesh** active, [sculpt layers](layers.md) move with the surface: the base and
every layer's offsets are transformed together, so a layer you sculpted on a forearm stays on it after posing, and
layer sliders keep working.

With a sculpt layer active, the transform goes into that layer, like a stroke: the base stays, and the layer's weight
dials the move in and out (a pose as a blend shape). A layer whose weight is 0 can't be transformed into. With
[subdivision levels](subdivision-levels.md) you can pose at a low level: the detail of the higher levels, sculpt
layers included, turns with it when you step back up.

Projects save the result, and the gizmo's pivot and options too.

## Scripting

Every gizmo drag appears in the console as the `transform` command that repeats it, so **Copy session as
script** replays your posing. You can also type it, or use it in scripts and `sculptforge-cli`:

```
transform translate=0,0.5,0
transform rotate=0,0,45 pivot=1.2,0.4,0 falloff=0.15
transform scale=2 all=true
```

| Parameter | Meaning |
|---|---|
| `translate` | Movement x,y,z in world units |
| `rotate` | Degrees about X, then Y, then Z (of `orient`) |
| `scale` | One number, or x,y,z along the axes of `orient` (above 0) |
| `pivot` | `center` (default: the centre of what moves), `origin`, or x,y,z |
| `orient` | `world` (default), or the axes as x,y,z Euler degrees |
| `masked` | `true` (default) leaves masked parts; `false` moves everything |
| `falloff` | Soft joint width as a share of the size, 0-1 (default 0) |
| `symmetry` | Mirror a masked transform across these planes, e.g. `x` |
| `all` | Every visible Part, moved, rotated and scaled together |

## Speed

The gizmo recomputes every frame from where the drag started, touching only the vertices that move, and sends
only the changed range to the graphics card. On a 1.3 million triangle model a drag frame takes about 2 ms to
transform plus about 7 ms to upload, and the release about 20 to 40 ms; undo is as fast.

## See also

- [Masking](masking.md)
- [Parts](parts.md)
- [Sculpt layers and blend shapes](layers.md)
- [Keyboard and mouse](shortcuts.md)
