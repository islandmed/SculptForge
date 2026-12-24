# Tube: draw in 3D space

![Tubes drawn in the air around a sculpture](images/wn-0120-tube.jpg)

> **In short:**
> - **Tube** draws clay tubes in the air, like a 3D pen.
> - Horns, vines, hair strands, cables or armature wire, drawn where you want them.
> - Points stay editable until you bake the tube into a mesh.

**Tube** draws clay tubes freely in the air, like a 3D pen: horns, vines, hair strands, tentacles, cables, piping
or the wire of an armature, drawn where you want them instead of pulled out of a surface. Each stroke becomes a
smooth curve with a tube swept along it, and its points stay editable until you bake it into a mesh to sculpt.

![Drawing a tube from the model out into the air, the Tube Part it makes, a point dragged up, and a strap merged into the model](images/tube-steps.jpg)

## Draw a tube

1. Open **Tool > Tube** and press **Draw Tube**.
2. Drag anywhere in the view: on the model, off it, or from one into the other. A trail shows the tube as you
   draw; let go and it is made.
3. <kbd>Ctrl</kbd>+<kbd>Z</kbd> takes the tube away again.

A click without dragging drops a ball as big as **Size**: a quick way to block in volumes (with **Merge**, straight
into the active Part). With the **Square** shape it is a rounded block.

While Draw Tube is on, <kbd>Alt</kbd>+drag still moves the view (and so do the right and middle buttons), so you can
draw, turn the model, and draw again from another side. The brush ring is replaced by a circle as thick as the tube
will be. Press **Draw Tube** again, <kbd>Esc</kbd>, any brush, or **Draw** / **Move** to stop drawing tubes.

![Tool > Tube with a Tube Part selected](images/tube-panel.jpg)

| Setting | What it does |
|---|---|
| **Draw** | **Freehand**: drag to draw a stroke. **Points**: click to place the points one by one (below) |
| **Size** | How thick new tubes are: their radius on screen at the depth you draw at |
| **Pressure** | How much a light touch of the pen thins the tube (0: the same thickness all along). A mouse draws at full size |
| **Smoothing** | How much of the stroke's wobble is smoothed out before the tube is made |
| **Point spacing** | How far apart the tube's points are, in tube radii. Higher: fewer points, easier to edit. Lower: the tube follows the stroke more closely |
| **Depth** | Where in depth the stroke lies (below) |
| **Snap to surfaces** | On by default: where the pen is over a surface, the tube lies on it, half sunk in, and off it the stroke carries on in the air from where it left the surface. Off: every point lies on the drawing plane |
| **Shape** | The cross-section and taper (below) |
| **Ends** | **Rounded** or **Flat** |
| **Result** | **New Part**: each stroke is a Tube Part you can edit. **Merge**: the stroke goes into the active Part. **Subtract**: the stroke is carved out of the active Part (below). **Curve**: each stroke is a Curve Part (below) |
| **Line** | **Smooth**: a smooth curve through the points. **Straight**: straight spans with sharp corners, a polyline. Switch at any time; the points stay |

**Symmetry** (<kbd>X</kbd>) draws the mirror copy across the X plane too, and keeps it as you edit the tube.

## Depth: where the stroke lies

A stroke on a flat screen needs a depth. The tube's points lie on a plane facing you:

- **Surface** (the default): through the surface under the pen where the stroke starts. A stroke that starts off
  the model uses the depth where your last stroke ended, or the pivot. So a stroke started on a head and pulled out
  sideways grows from that spot into the air.
- **Pivot**: through the view's pivot, the point the camera turns around.
- **Fixed**: at a set **Distance** from the camera. Orbit and draw again to build up a shape in 3D.

**Snap to surfaces** (on by default) makes a stroke follow the model: a strap round an arm, a seam, a vein; pulled
off the model, it carries on into the air from the edge. Turn it off to draw on the plane alone, for example to pass
in front of the model.

## Shape: cross-section and taper

**Shape** sets the cross-section: **Circle**, **Square** (sharp corners: beams, frames, planks), **Triangle**
(ridges, blades, spines) or **Ribbon** (a flat strip: straps, cloth strips, leaves, hair cards). A ribbon lies flat
towards you as you draw it; **Thickness** sets how flat it is. **Turn** turns a square, triangle or ribbon about the
curve.

**Taper start** and **Taper end** narrow the tube to a point over that much of its length (0: none, 1: all of it):
horns, claws, spikes, tails.

These set new tubes and the selected Tube Part, so you can change the shape after drawing. A slider shows the
change on the tube as you drag it, and letting go is one undo step.

## Profiles and modifiers

Beside **Circle**, **Square**, **Triangle** and **Ribbon**, four profiles build more than a plain outline:

- **Rope**: three round strands wound round the curve (rope, cable, twine).
- **Braid**: a flat plait, the strands crossing over and under each other (braided cord, braids, hair); three to
  begin with. Braids saved before this keep their round wound strands until you pick **Braid** again.
- **Sleeve**: a hollow tube with open ends (sleeves, pipes, bracelets, hoses).
- **Star**: a star-shaped cross-section (fluted columns, spikes, trim). **Star points** sets how many, 3 to 12 (5 to begin
  with); one point faces the way a square's flat side does, and the star turns with the curve like every profile.

**Corner** (with Square) rounds the square's corners: 0 keeps them sharp, 1 makes the section a circle. Ribbon's
**Thickness** sets how flat it is, down to a thin strap.

For any profile but Circle, tick **Spiral** to see **Twist**, **Spin** and **Spread** together (unticking it takes the
twist and spin off again). **Twist** turns the cross-section a set number of degrees from the start to the end, and
**Spin** turns it steadily, so many degrees per tube radius of length (a screw thread). **Spread** sets a rope's
strands (0.5: touching) and a braid's weave (0: a tight plait; 1: a wider band with the strands apart, no thinner),
and for a sleeve how thick the wall is. **Strands** sets how many strands a rope or braid has, 1 to
8 (3 to begin with).

**Along the tube** says where those three take their values:

- **Whole tube**: one value for all of it.
- **Start and end**: a value for each end (**Twist at start**, **Twist at end** and so on), blending evenly between.
  A braid can start tight and open out, or a ribbon can turn one way at the start and another at the end.
- **Each point**: select one or more points and set **Point twist**, **Point spin** and **Point spread** for them; the
  tube blends from each point to the next.

Changing between them keeps the tube looking as it did. Scripts: `along=whole|ends|points`, `twist_end`, `spin_end`,
`spread_end` on `tube_set`, and `twist`, `spin`, `spread` on `tube_set_point`.

**Subdivide** (0 to 3) makes the tube denser while its points are still editable, each step halving the edges, so
**Bake** gives a finer mesh to sculpt. Scripts: `subdiv` on `tube_set`.

A braid's strands cross over and under each other, so more strands make a wider band. A rope of one strand is
a **spring**: **Spread** opens the coils, and **Spin** changes how tightly it winds. **Taper** narrows strands and
walls with the tube.

Each one is a live slider on the selected Tube Part and one undo step.

## Repeat a Part along a curve

**Repeat along curve** lays copies of another Part along the active Tube or Curve Part: chain links, beads, scales,
studs, stitches, rivets, fence posts. Add the Part you want repeated first (a single link, say), select the curve, and in
**Tool > Tube** pick the Part, set the sliders and press **Repeat along curve**.

- **Spacing** is how far apart the copies are, in lengths of the Part: 1 puts them end to end, 0.8 overlaps them like
  chain links. It is adjusted a little so whole copies fill the curve.
- **Turn** turns each copy that many degrees more than the one before, about the curve: 90 makes the links of a chain
  alternate, and 30 on 12 copies comes round once. **Twist along** is the total over the whole curve instead, however
  many copies there are: 360 winds a row of fins one full turn from the start to the end, like a screw. A positive
  number turns the copies clockwise looking along the curve (from its start towards its end); a negative one turns them the
  other way. Example: on 4 copies, Turn 30 turns them 0, 30, 60 and 90 degrees, and Twist along 120 turns them 15, 45,
  75 and 105 (each at the middle of its stretch); with 8 copies Twist along 120 still ends near 120, while Turn 30 would
  reach 210. Both add up when set together. A cube looks the same every 90 degrees, so use a flat or lopsided Part to see them.
- **Rotate X**, **Rotate Y** and **Rotate Z** turn every copy about its own axes by that many degrees: X is along the
  curve (the same turn for every copy, where Turn adds up copy by copy), Y and Z are across it (tilt a piece up, swing it
  sideways). Tick **Vary along curve** and each gets an end value too: the copies ramp smoothly from the start angle to the
  end angle along the curve, for example a row of feathers that fan out from 0 to 60 degrees. Scripts: `rot_x`, `rot_y`,
  `rot_z`, `vary`, `rot_end_x`, `rot_end_y`, `rot_end_z` on `tube_repeat` and `tube_repeat_set`.
- **Size** scales the copies and **Size at the end** tapers them (or grows them) towards the end of the curve; spacing
  follows their size, so a taper packs the small ones closer. **Follow thickness** also sizes them with the curve's point
  radii: Ctrl-drag a dot to set its radius and the copies there grow or shrink with it.
- **Stand on surface** leans the thinnest side of each copy towards the surface under it (1 is all the way). A flat
  stitch or a zipper tooth then lies on a curved surface, and a rivet stands out of it. Snap the curve's points to the
  surface first (**Snap points to surface**); copies follow the surface as it is when they are laid.

With **Symmetry X** on for the curve (a Tube or Curve Part with its mirror copy), the copies are laid along the mirror curve
too, each the mirror image of its twin; a curve on the plane has no mirror copy and gets one row.

Three Parts take part: the curve, the source and the result. In **Tool > Tube**, **Edit the source Part** (on the curve)
selects the Part being repeated; on the result or the source the panel names all three and **Edit the curve**,
**Edit the source** and **Select the result** jump between them. Edit the curve or the source, never the result: it follows
both, and sculpting it ends the link.

The Part's longest side lies along the curve. The copies become one new Part named "<Part> Repeat" (the curve and the
original are untouched, and undo removes it), which you can sculpt, move or merge. **While you edit the curve the copies
follow it**: drag a point, change its radius, insert or delete one, undo, and the chain is laid again at once. With the
curve selected and the same Part picked, the sliders retune the copies the same way. **Stop following** keeps them as
they are; so does sculpting the copies, or deleting the curve or the Part. A saved project keeps the copies as a plain Part.
A repeat is capped at 5000 copies and 4 million triangles; raise the spacing or use a lighter Part when it says so.

## Bridge two curves

**Bridge curves** joins two curves with a strip of quads: a ribbon between two edge lines, a panel between two rails, a
skin over the gap between two lips. Draw or make two Curve Parts (or use Tube Parts), select one, and in **Tool > Tube**,
under **Bridge to another curve**, pick the other curve and press **Bridge curves**. The strip becomes a new Part named
"Bridge" and the curve you were editing stays selected.

- **Rows** is how many quads lie across the strip, from one curve to the other (1 to 32 here, 64 with the command).
  The quads along it are set for you so they come out about square; the `segments` argument of the command sets them.
- **Thickness** is 0 for an open sheet. Above 0 the strip becomes a closed, watertight solid that thick (a fraction of
  the strip's width), ready to boolean, 3D print or sculpt.
- **Follow surface** puts the rows between the curves on the nearest surface of the other Parts. Use it for curves you
  drew on a model (Snap to surfaces); without it the rows run straight across, which suits curves in the air.

The same fraction of each curve is joined, walked by length, so the strip follows the shape of both. If the curves were
drawn in opposite directions they are matched start to start for you.

The strip is **live**: while you move, add, delete or resize points of either curve (drag a dot, use the Gizmo, undo,
redo, change Resample), it is rebuilt on the spot. Each curve in **Tool > Tube** lists its strips with their own Rows,
Thickness and Follow surface settings, **Flip strip** (turns the front over) and **Bake strip**, which keeps the strip as
it is as a plain Part you can sculpt. Sculpting the strip itself also lets it go, and so does deleting one of its curves
(it stays as a plain Part). **Select strip** makes it the active Part, so Undo steps through its own settings. The curves are
never changed by a bridge.

Scripts and AI tools use `curve_bridge` (with `curve_a`, `curve_b`, `rows`, `segments`, `thickness`, `flip`,
`follow_surface`), `curve_bridge_set` and `curve_bridge_bake`.

## Brush along curve: sculpt along a line

**Brush along curve** sculpts with the current brush along a curve on the model: a crease down a seam, a groove
round a wrist, an inflated vein, a scar, a fold line. Draw the curve on the model first (**Result > Curve**, below,
or a curve from edges), then select the model again: **Tool > Tube** shows **Brush along curve** whenever the
selected Part is a mesh and the scene has a Curve or Tube Part.

1. Pick the curve to follow (the newest one is picked to begin with) and a brush, as you would to sculpt: Crease,
   Inflate, Clay, Smooth, a custom brush.
2. Press **Apply ... along curve**. Each dab lands on the surface where the curve lies, pressed straight into the
   surface, so the stroke follows the line exactly from any side and whatever the view.

| Setting | What it does |
|---|---|
| **Width** | How wide the brush is, in thicknesses of the curve. A point made thicker or thinner (<kbd>Ctrl</kbd>+drag its dot, or its **Radius**) widens or narrows the stroke there |
| **Spacing** | How far apart the stamps are, in brush radii. Left at the start, the brush's own spacing is used. **2** puts one stamp after another, edge to edge (see below) |
| **Whole stamps** | Rounds the spacing so a whole number of stamps covers the curve end to end (see below) |
| **Follow thickness** | The brush presses as hard as the curve is thick there, so a curve that thins out fades the stroke |
| **Invert** | Carve instead of build, as holding <kbd>Alt</kbd> does while sculpting |

**A repeating pattern from an alpha.** Pick the alpha first (the **Alpha** menu); each dab stamps it, lying on the surface. **Width** sets the size of a stamp (the curve's thickness times Width), and **Spacing** how far apart the stamps are: the brush's own spacing overlaps them into one blurred band, **Spacing 2** lays them edge to edge, so a stitch, rivet or scale alpha repeats along the line. Tick **Whole stamps** and the spacing is rounded to the nearest that fits a whole number of stamps over the curve, so the pattern starts and ends clean at both ends. The alpha's **Tile** option repeats it inside each stamp.

The alpha's own turn applies too, as it does in a stroke on the model: with **Follow stroke direction** on, each stamp's top points along the curve; with it off the stamps keep one direction (up, laid on the surface). **Angle** turns them by a fixed amount either way, and **Angle jitter** by a random amount per stamp (the same each time you press Apply, so a stroke that follows its curve is the one it replaces).

**Roll stroke.** Tick **Roll stroke** (the same switch as in **Sculpt > Stroke**) and the alpha is laid along the curve as one continuous strip: each stamp is one whole alpha, its top along the curve, edge to edge with the next (Spacing is not used, and Follow stroke direction and the jitters do not apply). The first stamp begins at the curve's end; with **Whole stamps** the stamps share the curve out equally, so a seam, zip or tread starts and ends clean. Use an alpha that repeats from top to bottom, such as **Stitch Strip**. A tight bend (a curve that turns more than about 30 degrees in one stamp's length) shows a small wedge between stamps: use a narrower **Width**.

The brush's own **Intensity** sets the strength, and **Symmetry** strokes the mirror side too (a curve drawn with
symmetry does that by itself).

**Change the line, the stroke follows.** With **Stroke follows curve** on (it is, to begin with), select the curve,
drag one of its dots (or move several with the Transform gizmo) and let go: a moment later the last stroke from that
curve is put back and made again along the new line, with the same brush and settings, on the Part it was made on.
The move and the new stroke are one undo step: <kbd>Ctrl</kbd>+<kbd>Z</kbd> brings back the dot and the old stroke
together, and the stroke still follows when you move a dot after that. Pressing **Apply ... again** with the model
selected does the same after any change to the curve (points added or deleted, a new **Width**). This works for every
brush, and as often as you like. It only happens while the surface is still exactly as that stroke left it: once you
sculpt over it, remesh, or use dynamic topology, sculpt layers or a micro level there, the earlier stroke stays (the
status line says so; **Apply** then adds the new one on top). The link is kept until SculptForge closes; it isn't saved
in the project. Turn **Stroke follows curve** off to move a curve without touching its stroke.

**See the stroke, not the curve.** With **Hide curve after apply** on (to begin with), a curve whose stroke is still
on the surface isn't drawn up close, where its tube would sit on the stroke and hide it; zoomed far out, where it is a
hairline, it shows again to say where the stroke runs. Selected, its dots and line still show, so you can keep moving
it. Turn it off to see the curve all the time, or hide it yourself with its eye in **Parts**.

From a script: `curve_stroke curve="Curve" brush=Crease width=1.5 strength=0.6` (`follow_thickness=true`,
`invert=true`, `radius=` for a fixed size in scene units, `spacing=2` for stamps edge to edge, `fit=true` for a whole number of stamps, `alpha_follow=false`, `alpha_angle=` and `alpha_jitter=` (degrees) for the alpha's turn, `reapply=false` to add a stroke without putting the last
one back). After moving points with `tube_set_point`, `curve_reapply curve="Curve" join=true` makes the last stroke
again along the new line, as one undo step with the move.

### Push along curve: move the whole line at once

**Push along curve** (under Brush along curve) lifts a brow ridge, presses in a seam or pulls a fold out evenly, with
no brush: press it, then **drag on the model**. The surface along the whole curve moves together, up to pull it out,
down to push it in, and you see it while you drag; let go to keep it (one undo step), <kbd>Esc</kbd> while dragging to
drop it. **Done pushing** or <kbd>Esc</kbd> ends the mode.

| Setting | What it does |
|---|---|
| **Surface normal / Screen plane** | Out from and into the surface under the curve, or the way you drag across the screen |
| **Width** | How far the push reaches to each side, in thicknesses of the curve. Push has its own value on this slider and starts at 4: widen it for a long push, or the ridge gets thin and ragged |
| **Taper ends** | Eases the push to nothing towards both ends (not on a closed loop) |

The mask and hidden faces hold still, symmetry mirrors it, and **Stroke follows curve** makes the push again when you
move the curve's points. Pen pressure does not change the distance: the drag sets it. From a script:
`curve_push curve="Curve" distance=0.05 width=2 taper=0.5`.

## Curves: draw first, tube later

Set **Result > Curve** and each stroke becomes a **Curve Part**: a thin guide line you draw on or over the surface
(Snap to surfaces and Depth work as for tubes). Its points move, resize and delete like a tube's.

- **Resample** sets the number of points exactly, evenly spaced along the curve (the ends stay): drag the slider or
  type the number beside it. A **Smooth** curve keeps its shape: where fewer points would cut its bends, the new points
  get [handles](#handles-shape-the-bend-at-a-point) along the old line. With enough points the shape is kept; very few
  (4 or 5 on a curve with several bends) cannot hold it.
- **Tube from curve** turns it into a tube with the Shape, Ends, Taper and the modifiers above. Undo brings the
  curve back; **Size** sets the tube's thickness when you draw, and the point **Radius** changes it per point.

### Point by point: polylines

Set **Draw** to **Points** and, with **Draw Tube** on, each click adds a point to the curve (or tube) being built: a
line from its last point follows the pointer to show the span the next click adds. Clicks on the model land on it
when **Snap to surfaces** is on; clicks beside it use the Depth rule, like a stroke. <kbd>Enter</kbd>, **Next line**,
<kbd>Esc</kbd> or Draw Tube off ends the line, and the next click starts a new one. Each click is one undo step.

A click places a point and **a drag turns the view**, so you can go round the model, even behind it, while you place the
points of one curve. Switch on **Lock view** for the other way: a drag places the point where you let go and the view
stays still.

**Line** sets what passes through the points: **Straight** keeps every corner (a polyline: frames, chain runs,
piping, fence lines), **Smooth** curves through the same points. Switch whenever you like, for the curve you have
selected or the next one you draw: the points never move, only the line between them, so a polyline sketched with a
few clicks becomes a flowing curve, and back. Resample, Tube from curve and Repeat along curve follow whichever line
the curve has.

**Sharp corner** makes single points corners on an otherwise smooth curve: select the points and press it (or
<kbd>Shift</kbd>+<kbd>K</kbd>, or right-click a dot > **Sharp corner**). The curve is smooth up to a Sharp point and
leaves it in a new direction, and the tube is mitred there, a clean bend that keeps its width, with no pinch or twist.
Press it again to make the points Smooth, so the curve bends round them. Sharp points show as square dots, smooth ones
as round dots; each toggle is one undo step and the corners are saved with the project. The two ends of a curve have no
corner. Simplify, Fit Smooth and Resample keep the Sharp points. `tube_corner` does the same from a script.

### Handles: shape the bend at a point

Select a point of a **Smooth** curve or tube (click or drag its dot) and two diamonds show on short lines: the
direction the curve arrives in and leaves in. **Drag a diamond** to bend the curve; a longer line holds that
direction further. The other handle stays in line with it, except at a **Sharp corner**, where each side moves on its
own. **Auto handles** (the Tube palette, or right-click a dot) gives the selected points the curve's own handles again.
A **Straight** line has no handles; switching back to Smooth brings them back. Each drag is one undo step, handles
are saved with the project, and Tube from curve, Repeat along curve, bridges and Brush along curve all follow them.

### Select points, move them with the gizmo

<kbd>Shift</kbd>+click a dot to select it (orange), and more dots to select several; <kbd>Shift</kbd>+click again to
let one go. **Move**, **Scale** and **Rotate** (<kbd>W</kbd>, <kbd>E</kbd>, <kbd>R</kbd>) then work on the selected
points instead of the whole mesh: the gizmo sits on their centre, an arrow drag moves them along an axis, a ring
turns them about the centre, a ball scales their spread and their thickness. One selected point: Move places it
exactly, Scale sets its thickness. No selection: the gizmo moves the whole curve. The tube follows live, each drag
is one undo step, and the points stay editable afterwards (the Transform panel's numbers work the same way).

**Thickness** scales the selected points' radii by one factor (all of them with none selected), so the differences
between them stay. **Set radius** gives them one exact radius instead: drag the field, or double-click it and type a
value. It works on a selection of several points (the field shows their average), and one undo step brings the old radii
back. From a script: `tube_set_point indices="1 2 3" radius=0.05`.

**Snap points to surface** puts the selected points (or all of them) on the nearest surface of the other Parts: a curve lies
on it, a tube half sunk in, so a line drawn in the air drops onto the model. With **Snap to surfaces** on, a curve's
dot you drag over another Part lands on it too. **Delete Point** removes every selected point.

*Requested by Hameron and GABO.*

### A curve from edges of the model

A curve can come from the model itself: open **Tool > Geometry > Edges**, turn on **Edges mode**, double-click an
edge to take its loop (or pick edges one by one), and press **Curve from Edges**. A Curve Part follows the selected
edges, one point on each vertex, and becomes the active Part. An edge loop that goes all the way round stays a closed
loop, smooth where it meets itself: the line round a wrist, a neck or an eye socket. Separate lines of edges, or
lines that branch, make one curve each, all in one undo step (the model stays the active Part then; pick a curve in
**Parts** to edit it). Double-click needs quads to follow a loop round; on a triangle mesh pick the edges one by one.

The curve is as thick as half an edge is long. It then works as any curve: **Resample** for an even point count,
**Fit Smooth** for fewer points, **Tube from curve** for a band, a seam or piping that sits exactly on the form.

### Fit Smooth: fewer points, a smooth line

**Fit Smooth** (Tool > Tube, with a Tube or Curve Part selected) keeps the fewest points whose smooth curve stays
within half a radius of the line the curve has now, and makes the line **Smooth**. A polyline of many points, from
edges or from clicks, becomes a flowing curve with a handful of points that is easy to move and reshape. Undo brings
the points back. Unlike **Simplify**, which takes out a third of the points per press, Fit Smooth goes straight to
as few as the shape needs.

## Edit the points

A Tube Part's control points show as dots joined by a thin line. With Draw Tube on, the dots of every visible Tube
Part show, but a plain drag always draws a new tube, even over a dot: hold <kbd>Shift</kbd> (or <kbd>Ctrl</kbd>,
<kbd>Alt</kbd>) to edit a dot instead, which also selects its Part.

- **Drag** a dot to move it across the screen (<kbd>Shift</kbd>+drag while Draw Tube is on); the tube follows as you drag.
  A curve's dot dragged over another Part lands on its surface while Snap to surfaces is on.
- <kbd>Shift</kbd>+click dots to select several, then move, turn or scale them with the gizmo (above).
  <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag a loop round dots selects the ones inside it. **Select all** takes every point,
  **Grow** adds the point on each side of the selection and **Shrink** takes the outer ones off.
- **Thickness** scales the radius of the selected points by one factor (every point when none is selected), so the
  differences between them stay. It shows the new shape while you hold the slider, as one undo step.
- **Keep on surface** (off at first) keeps a curve's points on the other Parts while you move them with the gizmo or a
  dragged dot; **Snap points to surface** puts them there once.
- A Curve Part shows the tube it will make, as a pale shape along the line, while you move its points or hold Thickness.
- <kbd>Ctrl</kbd>+drag a dot up or right to make the tube thicker there, down or left to make it thinner.
- <kbd>Alt</kbd>+click a dot to delete it.
- The dot you last dragged is selected (orange): **Radius** sets its thickness exactly, **Insert Point** adds a
  point halfway to the next one, **Delete Point** removes it.
- **Right-click** a dot for its menu: **Sharp corner** (ticked when the selected points are all corners), **Insert Point**
  and **Delete Point**.
- **Rounded** and **Flat** change the ends of the selected tube.
- **Simplify** takes out about a third of the points, the ones the curve needs least (the ends stay). Press it
  again for fewer still.

### Ring round the model

With **Draw Tube** on, hold <kbd>Shift</kbd> and drag a line across the model (or press **Ring round model**, then a plain drag does it).
A plane through that line and your view direction slices the model, and the closed section it makes (over the back, all the way round)
becomes the curve or tube, lying just outside the skin. Release to make it; <kbd>Esc</kbd> or a drag shorter than a click makes nothing.
It follows **Size**, **Point spacing**, the Shape settings and **Result > Curve** like a drawn stroke, and it is one undo step. Only what
the drawn line crosses is ringed (a thin arm too); crossing several things, the one nearest the middle of the line. A line that crosses
nothing makes nothing, and a section with a hole in the model is refused. The
`tube_ring` command does the same from a plane (`plane_point`, `plane_normal`). With **X** symmetry, a ring round one side (an arm) is
mirrored to the other; a ring that crosses the middle stays a single ring.

Each drag and button is one undo step. A Tube Part isn't sculpted while its points are editable: brushes leave it
alone until you bake it. If you move, mirror or otherwise change the Part's mesh, its points no longer fit it and
editing them is refused (undo the change, or bake it as it is).

## Bake and Merge

**Bake** turns the active Tube Part into a plain mesh to sculpt, in quads, with one face group for the body and one
for each end. Tick **Even edges** first to bake it in triangles of one size instead, ready for
[dynamic topology](dynamic-topology.md). Undo brings the points back.

### Keep curve: change a baked tube later

**Keep curve** (on by default, next to Bake and **Tube from curve**) leaves the curve behind as a hidden Curve Part in a **Curves** folder in
the Parts list, with every Shape and Ends setting it had. Select the tube and press **Edit curve** at the top of Tool > Tube: the curve shows
and is selected, and while you move, add or resize its points, change **Shape**, **Ends**, **Taper** or the modifiers, or **Edge**
(the resolution), the tube is swept again from it (undo and redo follow too). **Back to the tube** hides the curve again. Moving, turning
or scaling the whole tube takes its curve along, so it stays where you put it (a mirrored tube moved off its mirror line can't; undo
the move to edit its curve). A copy of the tube that you move gets a curve of its own when you press **Edit curve** on it. A tube follows its
curve until you sculpt or paint it; after that it is yours and stays as it is, and **Edit curve** on it sweeps it again on purpose (the
sculpting is replaced; select the tube and undo to get it back). A tube baked with **Even edges** is swept again in even triangles. Untick
**Keep curve** to bake as before. Projects save the link; delete the kept curve and the tube becomes a plain Part. Commands: `tube_bake` and
`tube_from_curve` take `keep_curve`, `tube_edit_curve` and `tube_edit_curve_done`.

**Bake low-poly quads** (under **Rings** and **Segments**) makes a coarse mesh of pure quads you choose the size of:
**Rings** bands along the curve, each of **Segments** quads round it, so 6 rings of 8 segments is exactly 48 quads. The
rings are evenly spaced along the curve and follow its cross-section, Turn, Twist and taper; every band is its own
Face group (the first at the start of the curve), so you can select one section and move it with the gizmo. The ends are
left open (fill them afterwards if you need a closed model); a closed loop wraps round and has no ends. Undo brings the tube back. From a
script: `tube_bake low_poly=true rings=6 segments=8`. A low-poly bake keeps no curve.

**Result > Merge** skips the Tube Part: each stroke goes straight into the active Part as one undo step, with even
edges close to that Part's own edge length, so dynamic topology carries on smoothly across it. A Part with
subdivision levels or a micro level can't take a merged tube; draw a new Part and merge it with the
[Parts](parts.md) list.

> **Tip:** for clay-like strands, draw with Merge into a Part with dynamic topology on, then smooth and blend the
> joins with the brushes.

## Subtract: carve a groove

**Result > Subtract** cuts instead of adding: each stroke is subtracted from the active Part with the same exact
Boolean the [Parts](parts.md) list uses. A tube lying on the surface cuts a groove as deep as its radius (with Snap to
surfaces on, Subtract puts the tube's axis on the surface, so the depth is the radius you see in the cursor); one that
runs through the Part cuts a channel. The view shows the cut while you draw (on a Part of up to 100,000 triangles; a denser one shows the pen's
trail and cuts when you let go), and one undo step takes it back. The faces the cut leaves get a face group of their
own, so you can select, mask or smooth just the groove.

The result is a plain mesh: the Part's mask, hidden faces and creases don't carry over, and a Part with subdivision
levels, a micro level or sculpt layers, or more than 600,000 triangles, can't be carved (draw a new Part and use
the Parts list's Subtract instead). The cut is exact, so the Part must be closed and the stroke must not cross itself; otherwise nothing changes and the status line says why (close the
Part's holes first, or draw the tube as a new Part).

## Cut with tube: a cutter you can keep editing

**Subtract** above cuts once and leaves a plain mesh. To keep reshaping the cut instead, draw the tube as a new Part
(**Result > New Part**) and click **Cut with tube** in the Edit points section. The tube becomes a Boolean **Subtract**
cutter of the Part it lies on (the Part takes part as the base, **Add**, unless it already has a Boolean), and the view
shows that Part with the tube carved out. The tube stays a Tube Part: drag its points, make it thicker or thinner with
Ctrl+drag, change its Shape or Profile, or move it with the gizmo, and the groove or channel follows. Click **Cut with
tube** again to stop cutting; **Make Boolean Mesh** (Parts list) keeps the result as a new Part, and **Bake** is not needed.

The tube goes right below the Part it cuts in the list, and it cuts everything above it that takes part in the [Boolean](parts.md#booleans).
A curve is only a guide line (make it a tube first). A **Sleeve** cuts a ring. As with every Boolean, the
view says **Voxel** when a Part isn't closed, and the cut is then approximate. A tube is made solid by itself where its sweep folds
over itself at a tight bend, so the cut stays exact; if a fold is too tight for that (a thick tube bent back on itself), the row says **Voxel**
and the cut loses detail: move the points apart or make the tube thinner there.

## From a script

The `tube_*` commands do the same from the Console, scripts and AI assistants:

```
tube_new points="0,0,0 0.5,0.4,0,0.08 1,0.2,0.3" radius=0.05 caps=round symmetry=x
tube_list
tube_set_point index=1 position="0.5,0.6,0" radius=0.1
tube_insert_point index=0
tube_delete_point index=2
tube_set caps=flat radius_scale=1.5
tube_set profile=ribbon thickness=0.2 turn=30 taper_end=0.5
tube_simplify keep=0.5
tube_new points="0,0,0 1,0.5,0 2,0,0.4" curve=true
tube_resample count=24
tube_from_curve radius=0.08 profile=rope twist=180 spread=0.6
tube_bake uniform=true
tube_new points="-1.6,1,0 1.6,1,0" radius=0.15 subtract=true
tube_cut target=Sphere
tube_new points="0,0,0" radius=0.05 curve=true straight=true
tube_add_point position="1,0,0"
tube_add_point position="1,1,0" snap=true
tube_set straight=false
tube_delete_point indices="1 3"
tube_snap_points indices="0 2" sink=0.5
tube_fit tolerance=0.5
tube_handle index=1 side=out position="0.6,0.9,0"
tube_handle auto=true
curve_stroke curve="Curve" brush=Crease width=1.5
curve_reapply curve="Curve" join=true
edge_select op=loop edge=120
curve_from_edges radius=0.02
```

`profile` is `round`, `square`, `triangle`, `ribbon`, `rope`, `braid` or `sleeve` (with `twist`, `spin`, `spread`); `up="x,y,z"` sets which way the cross-section's first flat
side faces.

Each point is `x,y,z` or `x,y,z,radius`. With `smooth=0.5` the points are treated as raw pen samples: smoothed and
simplified into control points, as a drawn stroke is (`spacing=` sets how far apart, in radii). `merge=true` puts the tube into the active Part.
`tube_cut` makes the active Tube Part a Subtract cutter of `target` (a Part's name or index; default: the shown Part the tube reaches most), the same as the button.
`straight=true` makes a polyline (`tube_set straight=false` smooths it, the points stay); `tube_corner indices="1 3"` makes points sharp corners (`sharp=false` smooths them, no `sharp` toggles; `tube_list` marks them); `tube_add_point` adds a point
at the end (or after `index`; `snap=true` puts it on the nearest other Part); `tube_delete_point indices=` removes
several; `tube_snap_points` lays the points on the other Parts' surfaces (`sink` radii below it). `tube_fit` keeps the
fewest points whose smooth curve stays within `tolerance` radii of the line now (default 0.5). `curve_from_edges`
makes a Curve Part from the active Part's selected edges (`edge_select` picks them; `straight=true` keeps the edges
exactly, `radius` defaults to half their average length).
