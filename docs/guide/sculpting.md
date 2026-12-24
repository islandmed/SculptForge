# Sculpting and brushes

![Sculpting the lion head with X symmetry](images/sculpt-lion.jpg)

> **In short:**
> - Nineteen sculpting brushes plus the Paint brush, and custom brushes that ship with it.
> - <kbd>B</kbd> opens the brush picker under the mouse.
> - Covers size, strength, modifier keys, strokes, alphas, symmetry and pen pressure.

This chapter covers everything that happens when you drag a brush across a model: the built-in brushes and
the custom brushes that ship with SculptForge, brush size and strength, modifier keys, stroke types, alphas,
symmetry and pen pressure. To design your own brushes, see [Brush Lab and sharing brushes](brush-lab.md).

## Your first stroke

1. Pick a brush: click it on the **bottom shelf**, press its number key, or press <kbd>B</kbd> to open the
   brush picker.
2. Left-drag on the model. The brush works on the surface under the cursor.
3. Hold <kbd>Alt</kbd> while dragging to invert the brush (dig in instead of building up), or hold
   <kbd>Shift</kbd> to smooth.
4. Press <kbd>Ctrl</kbd>+<kbd>Z</kbd> to undo a stroke, <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> (or
   <kbd>Ctrl</kbd>+<kbd>Y</kbd>) to redo it. Each Part keeps its own history of up to about 1 GB; the
   oldest steps are dropped beyond that.

Dragging on the background never sculpts: it rotates the view (see [Navigation](navigation.md)). The brush only
works on the active Part, and only on parts that are visible and not masked. A stroke that started on the model
keeps sculpting when it slides past the edge of a form seen in profile, as long as the brush circle still covers
the model: the brush holds on to the silhouette (#84).

## Built-in brushes

SculptForge has nineteen sculpting brushes plus the Paint brush. The first ten have number keys; all of them
are on the bottom shelf by default and in the brush picker.

| Brush | Key | What it does | With <kbd>Alt</kbd> |
|---|---|---|---|
| **Standard** | <kbd>1</kbd> | Raises the surface along the stroke, the all-purpose brush. | Digs in |
| **Clay** | <kbd>2</kbd> | Builds up clay that fills the hollows first, with a slightly flat top. Intensity and pen pressure set how fast it builds. | Carves away |
| **Smooth** | <kbd>3</kbd> | Relaxes the surface, evening out bumps. The same brush <kbd>Shift</kbd> gives you. | No change |
| **Move** | <kbd>4</kbd> | Grabs the surface under the cursor and pulls it along, parallel to the screen. | No change |
| **Bend** | | Press where a finger, horn or neck should hinge and drag: the piece beyond swings over (see [Bend](#bend)). | Bends about the surface under the press |
| **Rigid Carry** | | Moves what is under the brush in one piece, unstretched (see [Rigid Carry](#rigid-carry)). | Along the normal |
| **Inflate** | <kbd>5</kbd> | Swells the surface outward along its normals. | Deflates |
| **Crease** | <kbd>6</kbd> | Cuts a sharp crease and pinches its sides in. | Raises a ridge |
| **Flatten** | <kbd>7</kbd> | Presses the surface toward a plane through the brush area. | Pushes away from the plane |
| **Pinch** | <kbd>8</kbd> | Pulls the surface toward the stroke to tighten edges. | Spreads it apart |
| **Sharp Crease** | <kbd>9</kbd> | A narrow, deep V-shaped crease with the sides pinched in. | A sharp ridge |
| **Clay Block** | <kbd>0</kbd> | Square, flat-topped clay strokes for blocking in forms. | Carves flat-bottomed |
| **Tendril** | | Pulls the surface out into horns and tendrils that taper as you drag. For long pulls, turn on **Dynamic** on the top shelf ([dynamic topology](dynamic-topology.md)) so the surface adds detail as it stretches; the horns then stay round tubes, never thinner than about two triangle edges. | No change |
| **Trim** | | Trim: shaves away everything above a plane for hard surfaces. | Fills up to the plane |
| **Layer** | | Raises the surface to one fixed height per stroke; overlapping passes never stack. | Lowers to a fixed depth |
| **Nudge** | | Slides the surface sideways along the stroke without lifting it. | No change |
| **VDM** | | Stamps a vector displacement map, overhangs and all (see [below](#vector-displacement-brushes)). | Digs the shape in |
| **KelvinGrab** | | Elastic move: drags the surface like real clay, with no falloff edge (see [Kelvinlet brushes](#kelvinlet-brushes)). | No change |
| **KelvinTwist** | | Press and drag right to turn the surface clockwise around that point, left to turn it back. | Turns the other way |
| **KelvinScale** | | Press and drag left to pinch the surface toward that point, right to swell it. | The other way |
| **Elastic Tendril** | | An elastic Tendril: smooth horns and tendrils that taper as they stretch. | No change |
| **DetailClone** | | Paints copies of a captured detail (the VDM brush's map) along the stroke, each turned to follow it. | Digs them in |
| **Morph** | | Pulls the surface back toward the morph target, a selection set with its shape ([Selection sets](selection-sets.md#morph-targets)). Does nothing until you pick one. | Pushes away from it |
| **Cloth** | | Moves the surface like fabric: drag it and it folds where it bunches up (see [Cloth brush](#cloth-brush)). | Push mode: pulls out |
| **Smooth Peaks** | | Smooths only the high points: lowers what sticks out above the surrounding surface and leaves the hollows alone. <kbd>Shift</kbd> still gives the plain Smooth. | No change |
| **Paint** | <kbd>P</kbd> | Paints colour without sculpting. See [Vertex Paint and materials](vertex-paint.md). | Paints back to white |

Notes on particular brushes:

- **Move**, **Bend**, **Rigid Carry**, **Tendril** and the Kelvinlet brushes (except Detail Clone) move the surface with the cursor
  instead of placing dabs, so stroke types (Dots, Spray and so on) don't apply to them.
- **Layer** sets its height from the brush size and **Intensity**. Pen pressure lowers the height when
  **Pressure > Strength** is on, so you can feather the edge of a layer.
- **Trim** gives crisp planes on cylinders and edges. Use it with **Front** on when you work on thin shapes. **Intensity** sets how much of what sticks out above the plane each dab takes: all of it at the brush's middle from 50 up, proportionally less below 50, so Intensity 1 is a light touch. With a pen, a light press is lighter too (Intensity and pressure scale all the way down); to get a heavier cut from a light press, pick the **Soft** preset on Trim's pressure curve in **Brush Lab** or **Edit > Preferences > Tablet**.

### Bend

**Bend** turns part of the model about a hinge. Press where it should bend and drag the way it should go: the press is
the hinge, and the axis lies across both your drag and the view. Dragging one brush radius is a 90 degree bend (150 at
most). Where you press on a finger, horn or nose that stands clear, everything beyond the press swings over, whatever
the brush size. It keeps its length, and with **Keep thickness** its cross-section too, so a finger doesn't flatten at
the knuckle. **Spread** sets how widely the bend is spread along the part. Where nothing stands clear (a ball, a flat
stretch, low between fingers) Bend only leans the surface a little. **Bend the pressed piece only** leaves whatever
isn't joined to the pressed surface where it is. Hold <kbd>Alt</kbd> as you press to turn about the surface under the
press instead: an open edge or flap swings sideways, and a smooth patch twists.

### Rigid Carry

**Rigid Carry** moves what is under the brush as one piece: a nose, an ear or a button keeps its shape and size. Everything inside the ring comes along; for a nose without the lip, make the ring smaller.
**Solid core** is the share of the brush that stays rigid; the soft band round it keeps it joined. A long drag
widens the band, a little past the ring and into the core, so it doesn't fold. **Turn with drag** also turns the piece a little (up to 45 degrees) the way the drag sweeps.

### Edge reach

With **Move**, **Rigid Carry** and **KelvinGrab** you can press just outside the outline of the model and still take
hold of the nearest edge: a faint ring shows the reach and a dot the point a press would take. **Edge reach** is how far
outside, in brush radii; 0 turns it off, and each brush keeps its own.

### Drift

**Drift** (**Sculpt > Brush**, on **Standard**, **Clay**, **Inflate**, **Sharp Crease**, **Move**, **Bend** and **Rigid
Carry**) lets what the brush moves also slide a little one way, over the surface: drips, sagging flesh,
hanging folds. Point it **Down**, **Screen down** or **Along stroke**, or drag the arrow in the ball to aim it. It is 0
(off) until you raise it. On Move, Bend and Rigid Carry, full Drift slides a little under half as far as you drag.

## Custom brushes that ship with SculptForge

Besides the built-in brushes, SculptForge ships seven custom brushes. They are *recipes*: data that you can
open and change in [Brush Lab](brush-lab.md). They appear in the **Custom** section of the brush picker and
in **Sculpt > Brush > Custom brushes**.

| Brush | What it does |
|---|---|
| **Wrinkle** | Fine, sharp creases for skin folds and fabric wrinkles. |
| **Palette Knife** | Flattens and drags clay sideways like a sculptor's knife. |
| **Dragon Scales** | Stamps rounded overlapping scales along the stroke. |
| **Stone Carve** | Scrapes hard planes and breaks them up with cracks for rocks and ruins. |
| **Skin Pores** | Sprinkles tiny pores for close-up skin detail. |
| **Clay Slab** | Builds up flat-topped strokes of clay for blocking in forms. |
| **Edge Wear** | Chips and softens only the sharp edges and ridges, for weathered props. |

Custom brushes respond to <kbd>Alt</kbd>, <kbd>Shift</kbd>, the mask, symmetry and the stroke settings just
like built-in ones. Their thumbnails carry a small sparkle when you put them on the bottom shelf.

## Pick a brush

You can choose a brush in several places:

- **Bottom shelf**: click a tile. The active brush is outlined in the accent colour and the number key is shown in the
  corner of each tile.
- **Number keys**: <kbd>1</kbd> to <kbd>9</kbd> and <kbd>0</kbd> pick the first ten built-in brushes (see the
  table above); <kbd>P</kbd> toggles the Paint brush.
- **Brush tile** at the top of the left shelf: click it to open the brush picker beside it.
- **Sculpt > Brush**: the same grid of thumbnails, with a filter field, plus your custom brush list.
- **Command palette** (<kbd>F3</kbd>): type the brush name and press <kbd>Enter</kbd>.

### The brush picker

Press <kbd>B</kbd> to open the brush picker under the mouse. It shows a **Recent** row (once you have picked
brushes), then **Built-in**, **Custom** and **Library** sections. The Library section lists `.sfbrush` files in
the `Brushes` folder of your Library library that aren't loaded yet; picking one loads it.

![The brush picker after pressing B, with letter badges](images/brush-picker.jpg)

The picker works, by typing letters:

1. Press <kbd>B</kbd>.
2. Type the first letter of the brush. Only brushes starting with that letter stay, and each shows a highlighted
   key badge: the next letter that tells it apart from the others.
3. Press the letter on the badge to pick that brush. For example <kbd>B</kbd>, <kbd>S</kbd>, <kbd>T</kbd>
   picks Standard, and with the brushes that ship, <kbd>B</kbd>, <kbd>C</kbd>, <kbd>L</kbd>
   picks Clay.

If no brush name starts with what you typed, the picker falls back to names that *contain* it.
<kbd>Backspace</kbd> removes the last letter, <kbd>Enter</kbd> picks the first match, and <kbd>Esc</kbd> or a
click outside closes the picker. The letter chips along the top (A 2, C 4 ...) show how many brushes start
with each letter; click one to filter by it.

Hover a tile for a large preview and the brush's description. Right-click a tile for **Add to bottom shelf**,
and on custom brushes also **Copy brush code**, **Rename...**, **Save as .sfbrush...**, **Delete...** and
**Reveal in folder** (see [Brush Lab and sharing brushes](brush-lab.md)).

## Size, Intensity, Colour intensity and Falloff

These values control every brush. Size and Intensity are on the top shelf;
all four are in **Sculpt > Draw & Tablet** and the [Quick Menu](#the-quick-menu).

| Setting | Range | Default | How to change it |
|---|---|---|---|
| **Size** | 2 to 800 | 60 | Brush radius in screen pixels. <kbd>[</kbd> and <kbd>]</kbd> make it 10% smaller or larger (hold to repeat). <kbd>S</kbd> opens a slider at the cursor. |
| **Intensity** | 1 to 100 | 50 | How strongly each dab changes the surface. <kbd>U</kbd> opens a slider at the cursor. |
| **Colour intensity** | 1 to 100 | 100 | How strongly painting colours the surface (the Paint brush, and sculpting with Rgb on). <kbd>I</kbd> opens a slider at the cursor. |
| **Falloff** | -100 to 100 | 0 | The brush falloff. Below 0 the full-strength centre widens into a broad, hard tip; above 0 it narrows to a soft point. <kbd>O</kbd> opens a slider at the cursor. |

Because **Size** is measured on screen, the brush covers less of the model as you zoom in, which is what
you want for detail work.

The brush cursor shows two rings: the outer one is the Size, the inner one is Falloff
(where the brush works at half strength). Masking, painting, Move and Tendril follow Falloff too. Custom
brushes made in Brush Lab and Clay Block's square tip keep their own tip shape at 0 and shift it like the others.

With an [alpha](#alphas), Falloff works: the alpha is multiplied by the round falloff. At -100
the whole alpha shows, hard to its edges (a Square alpha stamps the full square); at 0 the falloff softens it and
rounds a square's corners; at +100 only a soft point in the middle is left.

Over the model, the rings lie on the surface: true circles in the plane of the surface under the pointer, at the
brush's real size there, with a short line pointing out of the surface. The plane follows the form averaged over the
whole brush, so the rings stay round and steady over fine bumps and detail. With symmetry on (mirror or radial), a dot
shows where each copy of the brush lands.

Off the model the rings are flat circles. **Edit > Preferences > Cursor**: **Cursor follows surface** (on by default)
switches back to flat rings everywhere, **Hide ring while stroking** (off by default) shows only the dot while a
stroke runs, and **Show brush normal line** (on by default; also in the right-click Quick Menu) turns the short line
out of the ring's centre off, keeping the ring and the dot. The crosshair pointer stays while you turn the view.

The <kbd>S</kbd>, <kbd>U</kbd>, <kbd>I</kbd> and <kbd>O</kbd> pop-ups take the mouse or the keyboard: drag the
slider and release to close it, or type a number and press <kbd>Enter</kbd> (a minus first for a negative Falloff). <kbd>Esc</kbd> closes the pop-up without typing anything new.

### Each brush keeps its own settings

Every brush remembers its own **Size**, **Intensity**, **Falloff**, **Colour intensity**, [stroke](#strokes) and
[alpha](#alphas). That includes custom and Community brushes.

Set up a small, sharp crease brush and a big Clay brush, and each one comes back the way you left it when you switch
between them. A brush you haven't used yet in the session starts from the values you have now, so nothing jumps.

- **Sculpt > Brush > Save Brush Settings** keeps the current brush's values for every new session (in
  `brush-settings.json`, in SculptForge's user data folder).
- **Sculpt > Brush > Reset Brush to Default** puts the current brush back to the values SculptForge ships with and
  forgets what you saved for it.
- **Edit > Preferences > Input > Share size and intensity across brushes** (off by default) keeps Size and
  Intensity the same for every brush, as before 0.10.8. Falloff, Colour intensity, the stroke and the alpha still
  follow each brush.

### Smooth's own Intensity

Smooth keeps an Intensity of its own, so a gentle Standard stroke at 10 still smooths at full
speed. Hold <kbd>Shift</kbd> (or pick the Smooth brush) and the Intensity slider shows **Smooth Intensity**:
change it there, or hold <kbd>Shift</kbd> and press <kbd>U</kbd>. It starts at 50.

### Smooth that keeps the volume

The plain smooth evens out bumps by pulling each point towards its neighbours, so with every pass the form
shrinks a little too: a cheek flattens, a sphere gets smaller. The other smooth keeps the volume: it removes the
bumps but leaves the form where it is (a Taubin smooth, one step in and a slightly larger one back out).

- **Alternate smooth**: start a stroke with <kbd>Shift</kbd> held, then let go of <kbd>Shift</kbd>
  while still pressing. The rest of the stroke uses the other smooth, and the status line says which.
- **Smooth keeps volume** in **Sculpt > Brush** makes the volume-keeping smooth the one <kbd>Shift</kbd> and
  the Smooth brush use; letting go of <kbd>Shift</kbd> mid-stroke then switches to the plain one. Saved with the
  project.

### Smooth face group borders

**Smooth face group borders only** in **Sculpt > Brush** turns Smooth (and <kbd>Shift</kbd>) into a border
straightener: only the points on a border between [face groups](face-groups.md) move, each along the surface toward
its neighbours on the border, so a jagged edge (a cuff, a collar, the hem of a shirt, a panel line) becomes a clean
line while the rest of the model stays where it is. Corners where three or more groups meet stay put.

Group the clothing first (for example **Group from Mask** after masking it), then brush over the edge. Saved with the
project (#81).

On a micro level (see [Micro levels](micro-levels.md)) Smooth is always the plain one for now. On a quad mesh
(after Quad Remesh, or an imported quad model) Smooth follows the quads' own edges, never their diagonals, so the
quads keep their shape (#69).

![Sculpt > Draw & Tablet](images/draw-palette.jpg)

## Sculpt, Paint, Add, Sub, Rgb and Front

These toggles sit on the top shelf and in **Sculpt > Draw & Tablet**:

| Control | What it does |
|---|---|
| **Sculpt** / **Paint** | **Sculpt** makes brushes change the shape. **Paint** (<kbd>P</kbd>) paints colour only. |
| **Add** / **Sub** | **Add** makes brushes add (the default), **Sub** makes them subtract. <kbd>Alt</kbd> flips the current choice for one stroke. |
| **Rgb** | Sculpt brushes also paint the current colour as they sculpt. |
| **Front** | Front faces only: brushes leave the far side of thin parts alone, such as the back of an ear or a cape. With Move it also keeps still any surface that faces away from you, such as the wall of a slit, and eases the surface round it in, so a grab beside such a wall can follow the pen only partly. The status line says so the first time a Move press lands there (once per brush a session), and again when a long pull (more than about a brush radius) stretches the held surface into a lip: turn **Front faces only** off to pull that surface fully into a clean spike. |

**Sculpt > Brush** has the same Front and invert settings as the checkboxes **Front faces only** and
**Invert (Alt)**.

### Falloff options

Two more checkboxes in **Sculpt > Brush** change what a brush reaches, as Blender's proportional editing
does (from the discussions). Both work with every sculpt brush, recipes, VDM stamps, masking and vertex paint, and
are saved with the preferences and the project (custom brushes can turn them on for themselves in the Brush Lab):

| Option | What it does |
|---|---|
| **Connected only** | The brush only moves the surface joined to the point under the cursor, within the brush size. Inflate a finger and the next finger stays as it is; Move one leg and the other doesn't follow, however close they are. Move and Elastic Grab both keep to the piece under the cursor. |
| **Contact facing** | The surface under the cursor decides what moves. The falloff is measured along the surface, so what the brush only reaches round a fold stays put: brush along the edge of a narrow slot and the opposite wall stays where it is, while the rim under the cursor follows smoothly. Surface turned away from the one under the cursor fades as well: **Facing angle** (180 at first) keeps full strength up to half of it and none past it, so at 180 only surface turned back toward the cursor's (the back of a thin part) fades; lower it to also keep walls and floors at right angles. Smooth forms move exactly as without it, and so do shallow folds that face the way the surface under the cursor does, such as the lids round an eye or the lips: Clay over an eye still smooths over it, with no seam. The cut is for folds deeper than about the brush size, and for surface turned across or against the cursor's. On Micro levels the surface distance is measured on the base mesh, so a slot carved into the micro detail only, shallower than the brush, still needs a lower Facing angle. Move and Grab still reach everything: **Surface distance** is the option for those. In the Classic layout this row shows with **Edit > Preferences > Interface > Show newer menu rows**. |
| **Surface distance** | For **Move** and **Elastic Grab**: the falloff is measured along the surface from the point you grab, not through space. Grab the lower lip and the upper lip, which lies inside the brush circle but a long way round along the surface, stays where it is; the cheek under the nose follows while the lip below stays. It works on one connected mesh, where Connected only cannot tell the two lips apart. Where the surface turns sharply away from the point you grab (round a lip's rim onto the wall behind it, a tight fold) the turn counts as distance too, along the wall (so the pull eases down over it, without pinching the rim), and the wall further in stays; forms no tighter than the brush measure as before. The grab starts from the triangle under the cursor, so where two lips touch it takes the one you pressed on, from any angle. The reach is fixed when you press, so a long drag keeps to the patch it took hold of. Off at first: the falloff is measured in space. In the Classic layout this row shows with **Edit > Preferences > Interface > Show newer menu rows**. |
| **Visible surface only** | The brush moves only the surface you can see. What the model covers along the view stays put: stroke across an eye or the mouth and the inside of the opening, behind the lid or the lips, is left as it is. **Front faces only** can't do this, because the inside of an eye socket faces you too. Off at first, so brushes reach everything inside the brush as before. It works with the sculpt brushes, Brush Lab recipes, Move and Grab, and with Symmetry (the mirrored stroke sees from the mirrored side); Micro levels, VDM stamps and paint don't use it yet. The Mask brush takes it too: a mask stroke from the top view leaves what the model covers. Each dab only moves surface you can see at that moment: what a stroke uncovers as it goes (a lid pushed aside), the dabs after it can reach. It costs more on dense meshes with a big brush. It looks along the view, so it is for the model in front of you, not for other Parts. In the Classic layout this row shows with **Edit > Preferences > Interface > Show newer menu rows**. |
| **View falloff** | The falloff is measured on screen, across the view, as a cylinder along the view: Move and the grab brushes reach everything inside the brush circle, through the model and out the back. Add **Front faces only** to keep Move to the near side of one piece (a head's back is connected to its front), or **Connected only** to keep it to the piece under the cursor when the model is in separate pieces. The brushes that pull to a plane (Clay, Clay Block, Flatten, Trim) take the plane of the surface under the cursor and reach as deep behind it as the brush is wide: through an ear or a horn, not out the back of a head. The brushes that build or cut along the surface (Standard, Inflate, Crease, Pinch, Sharp Crease, Layer, Nudge) stop about 1.5 to 3 brush radii behind the surface under the cursor, so the far side of the model stays as it is. With **Back faces** ticked, the Mask brush and the sculpt brushes also skip what the model covers along the view (the chest under the chin, seen from the top), as **Visible surface only** does; without it they reach through. | **Tendril** leaves what lies more than about 1.5 radii behind the tip alone, so a pull does not drag front and back together.

Kelvinlet brushes keep their own elastic falloff, and the Gizmo's falloff eases in from the mask's edge rather
than from a brush centre, so these options don't apply to them. On a 10-million-vertex Part a dab that moves half
a million vertices takes about 10 ms, and about 16 ms with Connected only.

### Blend across Parts

**Sculpt > Brush > Blend across Parts** (off at first) lets a Part you appended melt into the one it overlaps: add a
sphere where an ear goes, then smooth over the join until it reads as one form.

- **With Dynamic on**, a stroke that starts where another shown Part crosses the active one first merges the two into
  one Part, named after the active one. Dynamic then remeshes across the join, so Smooth (or any brush Dynamic works
  with) closes the seam. The originals stay in the Parts list, hidden; one Undo after the stroke takes the merge back
  and shows them again. Parts that only touch, or one inside the other, are not merged, and neither is a Part with a
  mask, layers, hidden faces or micro detail, which the merge would lose (the status line says why).
- **With Dynamic off**, Smooth keeps the Parts apart and rounds the active Part into the other along the seam: the
  crease becomes a curved fillet about half the brush size wide that meets the other Part's surface at a much gentler
  angle. Within one stroke, going over it again settles on the same fillet; each new stroke rounds it a little further.
  Along a sharp edge or corner of the other Part (a box's edges) the fillet eases off, so the surface never tears there.
  Only the active Part moves, so sculpt from the Part you want to grow into the other.

In the Classic layout the switch shows with **Show newer menu rows**, or once it is on. It is saved with the
preferences and the project.
### Auto-masking

**Sculpt > Brush > Auto-masking** holds back part of the surface for the brush you are using, dab by dab, without
painting a mask. Each brush keeps its own (as its size and alpha), so Clay can keep to cavities while Move ignores
them; **Save Brush Settings** keeps them for the next start. Tick a kind to turn it on:

| Kind | What the brush moves |
|---|---|
| **Back faces** | Only surface that faces you: the far side of a thin part or the inside of a shell stays put. |
| **Cavity** | Only the cavities: creases, folds, pits. **Invert** turns it round: only ridges and peaks, for wear on edges. |
| **Face group** | Only the face group where the stroke begins: one panel of a garment, one armour plate, even when the stroke runs over its border. |
| **Connected surface** | Only the surface joined to the point under the cursor within the brush: the next finger or a separate piece inside the brush stays put. |
| **View angle** | Full strength where the surface faces you, fading out as it turns away, none from **Limit angle** on. |

Each kind that is on has a **Strength** (100 holds back everything it masks, 50 half of it) and a **Curve**:
above 1 only what the kind fully lets through moves much (Face group's border holds still, Cavity keeps to the
deepest), below 1 what it partly lets through moves more. Kinds combine: Back faces and Cavity together work the
cavities you can see. A painted mask still applies on top. Back faces, View angle and Cavity read the surface as the
stroke first reaches it, so what the stroke itself builds or carves doesn't change what it lets through until the next
stroke; Cavity's reading is softened over a couple of edges around each vertex, so a stroke over sharp creases stays smooth.

Auto-masking works with the sculpt brushes, custom brushes, Move and the Mask brush: with **View angle** on, a mask stroke from the top view stays on what faces you instead of wrapping onto the steep sides of a head. It does not apply on Micro levels, to the
VDM stamp, the Kelvinlet brushes or Paint yet. With a kind on, a stroke takes the exact path a masked stroke takes,
so a very big brush can be a little slower. Cavity with **Invert** raises the ridges beside creases and so deepens them: on a light mesh the crease walls show their
triangles as a fine sawtooth. Divide the Part once or twice first for clean edges.

### Accumulate

**Sculpt > Brush > Accumulate** is each brush's own switch for what a stroke does where it crosses itself or turns
back. On, the default and how every brush has always worked, the stroke piles up: go over a spot twice and it is raised
(or cut) about twice as much. Off, a point moves within one stroke at most as far as the strongest single dab moves
it, so a loop, a crossing or a pass back over the same spot leaves what one dab would. Even a single
pass is shallower, since its own dabs overlap, so raise **Intensity** to make up for it. Lift the pen and the next
stroke starts over, so a second stroke still builds on the first.

It is there for the brushes that build on the surface: **Draw**, **Clay**, **Inflate**, **Crease**, **Pinch** and
**Sharp Crease**. The others have no such switch (the grab brushes follow the stroke, **Smooth** settles
by itself, **Layer** already stops at one height, **Clay Block** builds its flat slab whole), and neither do custom brushes. The setting belongs to the brush: it
is remembered per brush and **Save Brush Settings** keeps it. With dynamic topology or on a micro level the brush
accumulates as before.

## Modifier keys while sculpting

| Hold | Effect |
|---|---|
| <kbd>Alt</kbd> | Inverts the brush for this stroke (see the table of brushes). For Move, Tendril, Elastic Tendril and KelvinGrab, which have nothing to invert, it moves the surface along the normal instead (below). |
| <kbd>Shift</kbd> (before the stroke) | Smooths with the Smooth brush, whatever brush is active, at Smooth's own Intensity (or uses your [Shift brush](#shift-and-ctrl-brushes)). With the Paint brush active, <kbd>Shift</kbd> still smooths the shape. |
| <kbd>Shift</kbd> (after the stroke started) | Draws a straight line from where you pressed <kbd>Shift</kbd>, snapped to 45 degree steps on screen. Let go of <kbd>Shift</kbd> to carry on freehand. |
| <kbd>Ctrl</kbd> | Paints a mask instead of sculpting; <kbd>Ctrl</kbd>+<kbd>Alt</kbd> erases it. A <kbd>Ctrl</kbd>+click without dragging blurs the mask (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+click sharpens it). The stroke masks only the side facing you (**Tool > Masking > Front faces only**, on by default). See [Masking](masking.md). With a [Ctrl brush](#shift-and-ctrl-brushes) set, <kbd>Ctrl</kbd> on the model sculpts with it instead. |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd> | Visibility gestures: isolate, hide and show face groups. See [Face Groups and visibility](face-groups.md). |

### Shift and Ctrl brushes

Holding <kbd>Shift</kbd> smooths and holding <kbd>Ctrl</kbd> masks, but either key can hold another brush, so you
can switch between two or three brushes without leaving the one you are working with:

- **Shift+click** a brush on the bottom shelf (or in the brush picker) and holding <kbd>Shift</kbd> sculpts with it,
  for example Trim or Flatten. The status line says **Shift brush: Trim** and the tile gets a small **Shift** badge.
  Your main brush stays as it was.
- **Ctrl+click** a brush on the bottom shelf and holding <kbd>Ctrl</kbd> on the model sculpts with it instead of
  masking (badge **Ctrl**). <kbd>Ctrl</kbd>+<kbd>Alt</kbd> still erases the mask, <kbd>Ctrl</kbd> beside the model
  still draws the mask rectangle, and <kbd>Ctrl</kbd>+<kbd>Shift</kbd> keeps the visibility gestures.
- Each key's brush keeps its own Intensity, as Smooth does: hold the key and the Intensity slider (or
  <kbd>U</kbd>) shows and sets it, for example **Trim Intensity (Shift)**.
- **Going back**: Shift+click Smooth, or **Reset Shift brush (Smooth)** in the command palette. For Ctrl, pick a
  mask brush with <kbd>Ctrl</kbd> held (the left shelf's brush tile or <kbd>Ctrl</kbd>+<kbd>B</kbd>), or **Reset Ctrl
  brush (Mask)**. Smooth on <kbd>Shift</kbd> works exactly as before, alternate smooth included.
- The Paint brush keeps <kbd>Shift</kbd>'s smooth and <kbd>Ctrl</kbd>'s mask, and a pen button or eraser set to
  Smooth still smooths. Only built-in brushes can be bound for now (not custom brushes).
- The choice is kept in the preferences. Scripts: `set_modifier_brush shift=trim ctrl=flatten` (`default` goes back).

### Along the normal

Move, Rigid Carry, Tendril, Elastic Tendril and KelvinGrab normally move the surface across the screen. Hold <kbd>Alt</kbd> as you
start the stroke (<kbd>Ctrl</kbd> in the Blender and Maya styles, where that key inverts) and the surface moves along
the average normal under the brush where you pressed instead (from the discussions): drag out and it pulls straight
out of the surface, drag back and it pushes straight in, however the view is turned.

When the normal points right at you, drag up to pull it out. **Edit > Preferences > Input > Along the normal** can
make it **Always** (no key needed, handy with a pen) or **Never**.

## The Quick Menu

Press <kbd>Space</kbd> for the Quick Menu under the cursor: the Brush, Stroke, Alpha and Material tiles,
Size, Falloff, Intensity and Colour intensity, Add / Sub, Sculpt / Paint and Rgb, and (in the Classic
and the SculptForge layout alike) a last row with **Quick Remesh**, **Quad Remesh** and **Remove Hidden**, so a remesh
mid-sculpt is one right click away (see [Quick Remesh](geometry.md#quick-remesh)). The **Quick Remesh** button works even
where the Quick Remesh keys are off (the Classic default). Hold
<kbd>Space</kbd> and let go to close it again (it stays while the pointer is on it), or tap <kbd>Space</kbd> to
keep it open until you click elsewhere or press <kbd>Esc</kbd>. Clicking a tile opens its picker.

Under the tiles a row of three view switches: **X-Ray** (see through the other Parts to the active one, as in
[Parts](parts.md)), **Cursor** (the brush ring lies on the model under the pointer, turned to the surface; off, it is a
flat circle on the screen: the same as **Edit > Preferences > Cursor > Cursor follows surface**) and **PBR** (the PBR view, as
**Render > Materials > Viewport Shading**; off is the Lit Sphere shading). A lit button is on; click it again to switch off.
The **See-through** slider under them is X-Ray's amount, the same one as in [Parts](parts.md); it is grey while X-Ray is off.
Below it the symmetry switches **X**, **Y**, **Z** and **R** (radial): the same switches as the toolbar's, so turning
X symmetry off for a stroke is one right click and one click, and the keys shown in their tooltips are the same.

A right click on the canvas opens it too: press the right button and let go without moving, beside
the model or on it, and the Quick Menu stays open at the cursor. A right drag still turns the view (and pans or
zooms with <kbd>Alt</kbd> or <kbd>Ctrl</kbd>), and a pen button set to **Right click** (Edit > Preferences > Tablet)
works the same way. Turn it off with **Edit > Preferences > Input > Right click opens the Quick Menu**.

## Radial menus

Radial (pie) menus put the tools you use most around the cursor. Hold a menu's key, flick the pointer toward an item
and let go: it runs. Let go in the middle and nothing happens.

Tap the key instead and the pie stays open: click an item, or click in the middle or press <kbd>Esc</kbd> to close it.
Three menus are built in:

| Key | Menu | Items |
|---|---|---|
| <kbd>T</kbd> | **Brushes** | Standard, Clay Block, Move, Sharp Crease, Inflate, Pinch, Flatten, Tendril |
| <kbd>Y</kbd> | **Masking** | Invert Mask, Lasso Mask, Clear Mask, Rectangle Mask, Mask All, Mask Pen, View Mask, Group from Mask |
| <kbd>J</kbd> | **Strokes** | Dots, Drag Stamp, Slide Stamp, Spray, Lazy Stroke (see [Strokes](#strokes)) |

All three keys are free in every input style. Installs that stored their radial menus before 0.10.9 get the
Strokes menu from **Restore default menus** in Edit > Preferences > Input > Radial Menus.

Make your own in **Edit > Preferences > Input > Radial Menus** (up to 8 menus of 8 items each):

- **+** adds a menu and opens a search for its first item. An item can be anything the command palette
  (<kbd>F3</kbd>) finds: a brush, a tool, a command or a toggle.
- Click an item to give it your own **label** and **icon**, or **Change action**. The arrows reorder items (the
  first points up, the rest go clockwise); the cross removes one.
- **Key** sets the key that opens the menu (it is an ordinary shortcut, so **Edit > Preferences > Hotkeys** lists it
  too). The button next to it can also open the menu while held: the middle, right, back or forward mouse button,
  or one of the pen's side buttons. That button then stops doing what it did before (a pen button's
  Edit > Preferences > Tablet mapping, the middle button's pan, the right button's turn). A mouse button opens the menu
  only with no modifier key held (#74): <kbd>Alt</kbd>+middle still pans, <kbd>Alt</kbd>+right still zooms in the
  Maya style, and <kbd>Shift</kbd>+right-drag still turns the view, so a menu on the right button never leaves you
  without a way to turn it (the panel says how).
- **Export...** saves the menu as a small `.json` file to share; **Import...** loads one. A menu file holds only
  action names, never anything that runs: names this version doesn't know are left out.
- **Restore default menus** brings back Brushes and Masking.

A game controller's button can open a pie menu too: bind it to **Radial menu 1** (or any menu) in
**Edit > Preferences > Hotkeys** (see [Controller buttons](shortcuts.md#controller-buttons)). Hold the button, point with
the pen or mouse, let go. It works in Clean view.

Your menus save themselves.

## Whole-Part deformations

**Tool > Reshape** reads top to bottom: **Size**, then the **Stack**, the one place for every whole-Part operation
(**Mirror** is in **Tool > Geometry > Symmetry**). Four of its steps (the **Surface** group) work on the surface
itself (from the discussions). The mask holds what it covers (partly masked areas move partly), hidden faces and
open borders stay where they are:

| Operation | What it does |
|---|---|
| **Smooth** | Smooths everything; with the step's **Keep volume** it doesn't shrink the form. |
| **Relax** | Evens out the spacing of the vertices along the surface without changing its shape, for areas a big Move or Tendril stretched. |
| **Polish** | Flattens fine noise and small bumps while flat areas and sharp edges stay sharp: a scan's grain, or the ripples a voxel remesh leaves on a hard-surface piece. |
| **Balloon** | Fills the form out toward a rounder volume, like blowing into it. A negative amount lets the air out. |

Add one with **Add step > Surface** and set its amount on the step. They are commands too: `deform_smooth amount=30
keep_volume=true`, `deform_relax`, `deform_polish amount=60`, `deform_balloon amount=-20` (add `masked=false` to
ignore the mask); from a menu, a key or the command palette, **Smooth**, **Relax**, **Polish** and **Balloon** run
once at amount 50. On a 10-million-vertex Part at amount 50,
Smooth takes about 0.5 s, Balloon 0.7 s, Relax 0.9 s and Polish 2 s (Apple M1 Pro).

**Smooth group borders** (**Tool > Reshape**, also in **Tool > Face Groups**) is a Surface operation for the borders
between face groups: it relaxes all of them into clean curves in one click, sliding the border points along the surface so
the shape stays. See [Smooth group borders](face-groups.md#smooth-group-borders).

### Size

**Tool > Reshape > Size** shows the active Part's width (**X**), height (**Y**) and depth (**Z**) in scene units
(requested by foirgairwolf on Discord). Drag one, or double-click it and type an exact value: the Part resizes about
its centre as one undo step. With **Uniform** on (the default) the other sides follow in proportion; off, only that
side changes.

The mask holds what it covers. Command: `deform_size x=2.5` (any of `x`, `y`, `z`), or `deform_size uniform=10` for
the largest side.

### Deformation stack

**Tool > Reshape > Stack** shapes the whole Part with a list of steps (requested by foirgairwolf on Discord). **Add step**
picks one; click a step to set its amount, its axes (**X Y Z**, any mix) and, where it applies, **Direction** and
**Soft**. With **Preview** on, the Part follows each change (on very heavy Parts, when you let go of the slider).

| Group | Step | What it does along the chosen axis |
|---|---|---|
| Transform | **Move** | Moves the Part by a percent of its half-size. |
| | **Turn** | Turns it by degrees about the axis (several axes: X, then Y, then Z). |
| | **Scale** | 100 doubles it, -100 halves it, on the chosen axes only. |
| | **Squash** | Shorter along the axis and wider across it, keeping the volume (negative: taller and thinner). |
| Bend & Twist | **Bend** | Curves it end to end by degrees toward **Direction** (0 = toward +Y, +X for the Y axis). |
| | **Twist** | Turns one end against the other by degrees. |
| | **Taper** | The + end wider and the - end narrower (negative: the other way). |
| | **Shear** | Leans it toward **Direction**; 100 is 45 degrees. |
| Shape | **Round** | Toward a sphere; with one axis left out, toward a cylinder about it. |
| | **Box** | Toward a cube (or a square bar). |
| | **Flatten** | Cuts the + side flat by a percent of the depth (negative: the - side). |
| | **Sag** | Parts far from the axis droop down it, like a weight on outstretched arms (negative lifts). |
| | **Depth** | A perspective: the + end wider, the - end narrower, more toward the ends. |
| Surface | **Polish**, **Relax**, **Smooth** (**Keep volume**), **Balloon** | See [Whole-Part deformations](#whole-part-deformations). |

**Soft** eases Bend, Twist, Taper and Shear toward the ends (a bend that curves most in the middle) and rounds
Flatten's cut. Steps work about the Part's centre, or about the gizmo's pivot when you placed it.

The buttons stay in one place at the top of the Stack (greyed until there is a step to act on), and the list of steps
scrolls below them, so they never move as you add steps. The checkbox beside a step switches it off without losing it;
**Repeat** adds the selected step again; **Remove** takes it out. **Apply** keeps the result (one undo step) and starts
a new stack, **Apply Selected** keeps only the selected step, and **Reset** takes the preview back off.

The mask holds what it covers and hidden faces stay. For scripts and the AI: `deform_stack ops="bend 45 y soft; twist
90 y; taper -30 y"`, or one step at a time with `deform_bend amount=45 axes=y soft=true direction=90`.

### Noise

**Tool > Reshape > Noise > Make Noise** opens the **Noise** window: noise over the whole active Part, set while you
watch it on the model. Nothing changes until **Apply**: the preview is not an undo step and is never saved or exported.

| Type | What it makes |
|---|---|
| **Bumps** | Soft rolling bumps. |
| **Ridges** | Sharp creases between soft hollows: wrinkles, veins, cracked earth. |
| **Cells** | Rounded cells: pebbles, scales, hammered metal (a negative **Strength** turns them into dents). |
| **Alpha** | An alpha tiled over the surface from three sides, so no side stretches: a built-in pattern, or **The brush's alpha** (load an image as the brush's alpha to use your own). The list starts with the alphas that repeat on every side, by family, with a search box; the older **Stamps** below show their edges as a grid when tiled. |

**Through UVs** (Alpha only, on a Part with UVs) tiles the alpha along the Part's UVs instead of from three sides, so
the pattern follows your layout. Island borders are joined by the edges they share: near a cut the two sides are
blended and meet with the same values, so no seam shows. A pattern that has to keep every line sharp next to a cut is
better with the cuts out of sight.

**Scale** is how many features fit across the Part (higher is finer), **Strength** the largest offset in percent of
the Part's size (below 0 bumps become dents), and **Detail** adds layers of finer noise on top. **Seed** picks
another pattern with the same settings, and **Symmetric** makes both sides of X = 0 the same.

The **Curve** shapes the noise: its value (left to right) becomes the height (bottom to top), and the middle line is
no change. Flatten the top for plateaus, or the bottom to keep only the pits. Drag a point, double-click to add one
(up to 5), right-click a point to remove it; **Straight** sets it back.

**Mask Magnify** says what the mask does: at 0 masked areas stay as they are (as with brushes), at 1 the mask is
ignored, above 1 the noise is that many times stronger where it is masked, so you can paint where the noise goes
deeper. **Mask by noise** masks the Part by the noise (high is masked, added to the mask it has) and **Unmask by
noise** takes mask away where the noise is high: mask by **Cells**, for example, then sculpt between the cells.

**Apply** adds the noise as one undo step. On a Part with a micro level the noise goes onto the micro level, at full
micro resolution, and **Mask by noise** sets the micro level's own mask. The preview follows each change as you drag
while it is quick, and when you let go of the slider on heavy Parts; on very dense Parts (over 8 million vertices, or
a streamed micro level) there is no preview: Apply, then undo to compare.

**Presets** has starting points (**Fine Pores**, **Wrinkles**, **Rough Stone**, **Pebbles**, **Hammered**) and the
presets you saved: type a name and **Save preset**, and it is kept in the Library's **Noise** folder as a `.sfnoise`
file. For scripts and the AI: `noise_apply type=ridges scale=60 strength=0.25 detail=3`, and `mask_by_noise` with the
same settings (`unmask=true` to unmask); `curve="0,0;0.5,0.8;1,1"` sets the curve.

### Displacement maps

**Tool > Reshape > Apply Displacement Map...** moves the active Part along its normals by a height map read through the
Part's UVs, as one undo step. The Part needs UVs (**UV Editor > Unwrap**) and no micro level. Choose the map
(PNG, OpenEXR or TIFF; JPG, BMP and TGA as 8-bit), then set:

| Setting | What it does |
|---|---|
| **Strength** | How far a white texel moves the surface from the midlevel, in scene units (default 2 % of the Part's size; below 0 it goes inside out). |
| **Midlevel** | The texel value that does not move the surface: 0.5 (default), or 0 for a 0 to 1 map that only rises. |

The height is (texel - midlevel) x strength. 8- and 16-bit PNG and TIFF, and half or full float EXR and TIFF, are read
at their own bit depth, so a 16-bit map doesn't step and a float map keeps its own range. A vertex that lies on a UV seam
takes the average of what its corners read, so a seam doesn't open. The mask holds (a masked vertex stays put, a half
masked one moves half as far) and hidden faces stay.

**UDIM sets:** put `<UDIM>` in the file name (`rock.<UDIM>.exr`), or give one tile's file (`rock.1001.exr`) when the Part's
UVs span more than one tile: each tile reads its own map, one at a time. A tile whose file can't be read stays flat and
the message says so.

**Big maps:** 16K (16384) and 32K (32768) maps are held at their own bit depth in tiles, never as a float copy: a 16K
16-bit map takes 512 MB and a 16K float map 1 GB of memory, a 32K one four times that. A map that doesn't fit the free
memory is refused before it is read, with the size it needs; 32K maps want a computer with 16 GB of memory or more. An
EXR is decoded with all its channels at once, so save a big height map as a one-channel EXR (or a 16-bit PNG or TIFF).
TIFF may be uncompressed or LZW, Deflate or PackBits compressed, in strips or tiles, with 8, 16 or 32 bits a sample
(BigTIFF too); a colour TIFF is read as its brightness.

**A mesh too coarse for the map:** a vertex shows one texel, so a map needs about two triangles per texel to show all of
its detail. When the Part has far fewer, the message says how many it would need and how many **Subdivide** levels get
closer (a window button, **Subdivide first**, undoes the displacement and subdivides once). The map is still applied.

From a script or the AI: `displace_map path=rock.png strength=0.3 midlevel=0.5`, with `udim=true` to force a UDIM set.

## Strokes

The stroke type decides how cursor movement becomes brush dabs. Choose it from the **Stroke** tile on the left
shelf, which opens the stroke picker, or from **Sculpt > Stroke**.

![The stroke picker](images/stroke-picker.jpg)

| Stroke | What it does | Setting |
|---|---|---|
| **Dots** | Even dabs along the path: the classic brush stroke (default). | None; spacing comes from the brush. |
| **Drag Stamp** | Click and drag one stamp: the drag length sets its size and its direction the rotation. Great with alphas. | None |
| **Slide Stamp** | Click and drag one stamp of the brush's Size: it slides over the surface under the cursor and lands where you let go. Great for VDMs. | None |
| **Spray** | Scattered dabs of random size, strength and rotation, for organic texture. | **Scatter** (0 to 2, default 1): how far dabs land from the cursor, as a fraction of the brush size. |
| **Lazy Stroke** | Dots with **Steady Stroke** on: the brush trails the cursor on a string, for smooth, steady lines. | **Steady radius** (1 to 300 px, default 40): longer is steadier. |

**Scatter** appears under the stroke tiles when **Spray** is selected. **Steady Stroke** works with every stroke
type; see [Precision work](#precision-work).

**Continuous**, under the stroke tiles in the stroke picker and in **Sculpt > Stroke**, keeps the brush working
while you hold it still on the model (30 dabs a second), with any stroke type.

**Roll stroke**, beside it (also under **More** on the 2027 bar), lays the brush's alpha along the stroke like a wheel or a tape: one
whole alpha per tile, its top pointing along the path and bending with it, each tile starting where the last one
ended. Seams, stitches, chains, zips and treads come out as one continuous strip instead of stamped dabs. A tile
appears once the pen has gone its length (the alpha is as long as the brush is wide), and on release the strip ends
within half a tile of the pen; a click lays one. Pen pressure sets the depth, and **Roll stroke width follows pressure**
(under Roll when it is on) lays a narrower strip for a lighter press while each tile keeps its full length. Roll
works with the **Dots** and **Lazy Stroke** types, symmetry and Local symmetry, Dynamic topology and micro levels. Pick
an alpha that repeats from top to bottom (**Stitch Strip**, or the **Roll Stitch** brush in Cloth & Folds, which
starts with it); with no alpha Roll lays a flat band. Roll turns off Falloff, Follow stroke direction, the jitters and
the alpha pool for that stroke, **Angle** still turns the pattern. On a surface turned well away from the view the tiles
are laid at the view's spacing, so roll a seam where it faces you. Each brush keeps its own Roll. The same switch is
under **Tube > Brush along curve**, where one tile goes on each stamp and **Whole stamps** shares the curve out equally.

Notes:

- With **Drag Stamp**, the stamp is placed where you first click. While you drag, it is redrawn at the new size
  and angle, and it is committed when you release.
- With **Slide Stamp**, the stamp appears under the cursor at once and follows it while you drag; the mesh under it
  goes back to how it was as it moves on. Hold <kbd>Shift</kbd> after the drag has begun and the stamp stays put while
  its alpha turns toward the cursor; let go and it slides on with that turn. The turn belongs to that stroke and
  leaves the brush's **Angle** alone. Held at the press, <kbd>Shift</kbd> still smooths. The key is
  **Edit > Preferences > Input > Slide Stamp rotates with** (Shift, Ctrl, Alt or Off).
- Mask strokes (<kbd>Ctrl</kbd>) always use dots, even when Drag Stamp or Slide Stamp is selected.
- Custom brushes set their own dab spacing and can add jitter (see [Brush Lab](brush-lab.md)).

### The stroke popup

Press <kbd>G</kbd> (<kbd>Z</kbd> in the Blender style) for a grid under the cursor, or click the grid button under
the **Stroke** tile on the left shelf. The top row holds the stroke types, then come the modifiers and the shapes:

| Modifier | What it does | Instead of holding |
|---|---|---|
| **Add** / **Sub** | Brushes add to or subtract from the surface (the same switch as Add / Sub on the top shelf). | <kbd>Alt</kbd> (<kbd>Ctrl</kbd> in the Blender and Maya styles) |
| **Smooth** | Strokes smooth. | <kbd>Shift</kbd> |
| **Mask** | Strokes paint the mask on the side facing you (<kbd>Alt</kbd> or <kbd>Ctrl</kbd> unmasks). | <kbd>Ctrl</kbd> (<kbd>Alt</kbd> in the Blender style, <kbd>Ctrl</kbd>+<kbd>Alt</kbd> in Maya) |
| **Select** | Strokes draw the selection (hide) shape. | <kbd>Ctrl</kbd>+<kbd>Shift</kbd> |

The keys are the ones your input style (**Edit > Preferences > Input > Style**) uses; each tile's corner shows them.

**Shapes** pick how Mask and Select draw: **Mask Pen**, **Lasso Mask**, **Rectangle Mask**, **Circle Mask** and **Polyline Mask** turn Mask on with that
shape, **Cut Line**, **Cut Lasso**, **Cut Rect**, **Cut Circle** and **Cut Polyline** turn Select on with that Cut shape. A plain drag
then masks or cuts with it, no keys held (with a mask shape, <kbd>Ctrl</kbd>+drag unmasks; **Tool > Cut** still sets
Away, In, Add, Clip or Split).

The label next to the brush cursor names the shape. Pick it again to go back to sculpting.

- **Hold and let go**: hold <kbd>G</kbd>, move over an item and let go. It opens with your current stroke under the
  pointer, so letting go without moving changes nothing. A pen hovering over the tablet works the same.
- **Tap and click**: tap <kbd>G</kbd> and the grid stays open. Click a stroke to pick it (the grid closes); click a
  modifier to switch it (the grid stays open, so you can set a stroke too). <kbd>Esc</kbd> or a click beside the
  grid closes it. The click never touches the model.
- **Smooth, Mask and Select stay on** until you pick the same one again or pick another brush. A small label next
  to the brush cursor shows which one is on. Dragging beside the model still turns the view.
- The **Strokes** radial menu (<kbd>J</kbd>, see [Radial menus](#radial-menus)) picks a stroke type too; the popup
  adds the modifiers and shows every choice at once.
- Change the key in **Edit > Preferences > Hotkeys** (*Stroke popup*), or hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> and click the shelf button, then press the new key.

## Precision work

Pores, wrinkles, jewellery and hard-surface trims need a brush that goes exactly where you mean, at exactly the
size you mean. These tools work with every brush and every stroke type.

**Steady Stroke** (<kbd>L</kbd>, or the checkbox in the stroke picker). The brush trails the cursor on a string and
only moves once the string is taut, so hand shake never reaches the surface. It works with Dots, Drag Stamp, Slide
Stamp and Spray.

The viewport draws the string and a faint circle of its length. **Steady radius** sets the length (longer is
steadier). **Catch up on release** (on by default) finishes the line to where the cursor is when you let go; turn it
off to end the line a string's length behind.

**World Size** (**Sculpt > Draw & Tablet**). Size is normally in screen pixels, so the brush gets smaller on the model
as you zoom in.

With World Size on, the size is kept in model units instead: a 0.4 mm pore brush stays 0.4 mm whether you are looking
at the whole head or one eyelid. Every Size slider then shows both numbers, for example
**Size 12 px, 0.40 mm**; the mm figure is the brush radius on the surface under the cursor (a model unit is a metre, as
when exporting for 3D printing).

The mm is optional with World Size off: the Size sliders read **Size 12 px** until you turn on **Edit > Preferences >
Interface > Show brush size in mm**, or right-click a Size slider and choose **Show brush size in mm**. The unit
(mm, cm, m or in) is the one picked under **Units** in the same place. Hovering Size always says what the radius is on
the model.

**Finer size control.**

| Do this | Change |
|---|---|
| <kbd>[</kbd> / <kbd>]</kbd> | 10% smaller / larger |
| <kbd>Shift</kbd>+<kbd>[</kbd> / <kbd>Shift</kbd>+<kbd>]</kbd> | 1 px smaller / larger (0.5 px below 2 px) |
| <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+right-drag | Scrub the size finely: 100 px to the right is about 1.5 times larger |

Size goes down to 0.5 px. Small brushes space their dabs closer together, so a 1 px stroke is still one
continuous line, and the cursor adds a small cross so you can see where a tiny brush is. The size, in px and mm,
shows next to the cursor for a moment after it changes (all the time with World Size on).

**Precision drag** (<kbd>Shift</kbd>+<kbd>Alt</kbd>, held while drawing). Start the stroke, then hold
<kbd>Shift</kbd>+<kbd>Alt</kbd>: the brush moves at a quarter of the pen's speed, drawn as a blue ring with a line
back to the pen, and works at **Precision Intensity** (stroke picker, default 10). Let go and the brush glides back
under the pen as you keep moving; it never jumps.

Hold the keys after the stroke has started: at the press, <kbd>Shift</kbd>+<kbd>Alt</kbd> still selects and frames a
Part, and in the Blender style <kbd>Alt</kbd>+click still navigates. The same works in every input style.

**A pressure curve for each brush.** Every brush keeps its own pen pressure curve, applied after the tablet's curve.
Edit it in **Brush Lab** (under the recipe sliders) or in **Edit > Preferences > Tablet** (under the tablet's curve);
both edit the brush you are holding. Drag a point, double-click the curve to add one (up to 5), right-click a point to
remove it.

The presets are **Soft**, **Linear**, **Firm** and **Fine detail**: Fine detail keeps light pressure very light and
tops out below full strength, for pores and fine lines. Curves are saved as you change them.

**Accuracy.** The brush centre sits exactly under the cursor at any zoom and on HiDPI screens (to a fraction of a
pixel), and the surface point under the brush is lightly filtered, so strokes on very dense meshes don't wobble
with every tiny bump. A real step in the surface is followed at once.

## Alphas

An alpha is a grayscale stamp that shapes the brush tip: white is full effect, black is none. It affects every brush,
built-in or custom. Choose one from the **Alpha** tile on the left shelf (the alpha picker) or the **Sculpt > Alpha**,
which also shows a large preview of the current alpha.

[Falloff](#size-intensity-colour-intensity-and-falloff) fades it: set it to -100 to stamp the whole alpha (a crisp
square, or a pattern out to its edges), 0 for a soft round fade, +100 for a soft point. Alphas work on [micro
levels](micro-levels.md) too, with every stroke type including Drag Stamp.

![The alpha picker](images/alpha-picker.jpg)

| Alpha | What it does |
|---|---|
| **Round** (**No alpha** in the picker) | The plain round falloff (no alpha). The default. |
| **Square** | A square stamp with soft edges. |
| **Noise** | A noisy stamp for rough, organic texture. |
| **Pores** | Scattered skin pores of mixed sizes (use with Sub to press them in). |
| **Cracks** | A web of thin cracks, as in dry earth, old paint or stone. |
| **Scales** | Overlapping rounded scales in offset rows, for reptiles and fish. |
| **Rivets** | A three by three grid of round rivet heads, for armour and machines. |
| **Stitches** | A seam with cross stitches along it (drag along the seam with Drag Stamp or a stroke). |
| **Stitch Strip** | A seam with slanted stitches that repeats edge to edge along its length: use it with **Roll** (Stroke settings) for one unbroken seam. |
| **Fabric Weave** | Threads woven over and under, for cloth and canvas. |
| **Bark** | Rough vertical ridges and furrows, as on tree bark. |
| **Rock Strata** | Stepped layers of rock, wavy and broken, for cliffs and stone. |
| **Wrinkles** | Fine parallel wrinkle lines, for skin around eyes, knuckles and necks. |
| **Skin Folds** | Soft, broad folds of skin, for bellies, elbows and heavy brows. |
| **Hair Strands** | Long flowing strands, for hair, fur and feathers (drag along the flow). |
| **Dot Grid** | An even grid of soft dots, for studs, textures and patterns. |

All of them are made by SculptForge itself the first time they're needed (no image files are downloaded or
shipped). They show in the alpha picker and in the Library's **Alpha** tab (`brush_set_alpha name=cracks`).

### The alpha library

After the basics above come 249 more, drawn by SculptForge at 1024 x 1024 with full 16-bit-grade smoothness. The
picker and the Library's **Alpha** tab group them under family headings:

| Family | What is in it |
|---|---|
| **Basics** | Round falloffs from soft to hard, flat discs, domes, polygons, rings, bars and crescents. |
| **Skin** | Fine and coarse pores, bumps, wrinkles, crow's feet, folds and scars. |
| **Scales** | Lizard, snake, fish and dragon scales, plates, spikes and shells. |
| **Fabric & Leather** | Weaves, denim, knits, cables, mesh, quilting, ribbing and leather grain. |
| **Hard Surface** | Panels, rivets, bolts, screws, vents, grilles, hex and honeycomb, tread plate and tyre tread, knurling, circuits. |
| **Nature** | Bark, wood grain, rock and cracks, sand ripples, pebbles, moss, leaves, feathers, fur and coral. |
| **Ornament** | Rope, chain, braids, interlaced knots, scrolls, filigree, rosettes and bead work. |
| **Noise** | Smooth, ridged and cell noises, craters, speckle, erosion and terraces. |
| **Symbols** | Simple shapes, digits and letters to stamp. |
| **Roll Tiles** | Strips that repeat end to end for the **Roll** option: zip, stitches, weld bead, rope, chain and borders. |

- **Search:** type a name ("denim") or a family ("scales") in **Filter alphas**.
- **Favourites:** right-click an alpha and choose **Add to favourites**. They move to a **Favourites** group at the top.
- Skin, scale, fabric and most pattern alphas repeat without a seam, so **Tile** makes them finer with no join.
- Each one is made the first time you pick it, in the background; nothing is downloaded.

### Creature Skin alphas

Sixteen high-resolution alphas (2048 x 2048) for close-up creature and skin detail on [micro levels](micro-levels.md).
Each repeats without a seam, so **Tile** makes the pattern finer without a visible join. They have their own section
when the alpha picker is sorted by pack, and each has a ready brush in the **Creature Skin** [brush pack](brush-packs.md).

| Alpha | What it does |
|---|---|
| **Elephant Hide** | Thick hide cut by a deep net of creases with finer ones between, for elephants and old skin. |
| **Hide Folds** | Rings of heavy folds with short cross creases, for trunks, necks and leg joints. |
| **Dinosaur Hide** | Pebbled hide with bigger feature scales and deep, wandering folds, for dinosaurs and beasts. |
| **Snake Scales** | Overlapping keeled diamond scales in offset rows (Follow stroke, draw head to tail). |
| **Overlap Scales** | Rounded overlapping scales with fine growth rings, for fish and dragons (Follow stroke). |
| **Pebble Scales** | Small domed scales packed together with larger rosettes, for lizards and geckos. |
| **Scute Plates** | Rows of square keeled plates with pitted tops, for crocodiles and armoured backs. |
| **Pores Fine** | Dense, tiny pores over fine skin texture, for cheeks and close-ups. |
| **Pores Clustered** | Pores of two sizes gathered in patches, for natural, uneven skin. |
| **Pores Stretched** | Pores drawn out sideways with faint stretch lines, for foreheads, necks and tight skin. |
| **Nose Pores Open** | Large, deep, steep-walled pores with small ones between, for the nose and chin. |
| **Nose Pores Dense** | Close-packed round pores, for the tip and wings of the nose. |
| **Nose Pores Furrowed** | Pores joined by fine furrows, for weathered noses and cheeks. |
| **Skin Crosshatch** | Fine furrows crossing in a diamond net, for the backs of hands and aged skin. |
| **Skin Fine Lines** | Fine, near-parallel wrinkle lines that break and merge, for eye corners and knuckles. |
| **Skin Micro Grain** | A soft stipple of tiny bumps, the last pass of skin texture. |

Each is made once, the first time a brush uses it (a fraction of a second), and kept until you quit.

To use your own image:

1. Click **Load image...** in the alpha picker or **Sculpt > Alpha**.
2. Choose a PNG, OpenEXR, TIFF, JPG, BMP, TGA, PSD or GIF. Colour images are converted to grayscale. 16-bit PNGs and EXRs
   (half or full float) keep their full precision, so smooth height maps don't step; an EXR whose values run outside
   0 to 1 is stretched to its own lowest and highest values. Images up to 32768 pixels a side load: the brush reads the picture at its full size and bit depth (a greyscale
   16-bit image takes 2 bytes a pixel in memory, 16K is 512 MB; one that doesn't fit the free memory is refused with the size
   it needs), while the picker's preview and the GPU use a smaller copy. Over 2048 pixels the first channel is used, so save it
   as greyscale. TIFF files load too.
3. Turn on **Invert loaded image** *before* loading if your image is white where it should have no effect.

Images you keep in the `Alphas` folder of your Library library (Documents/SculptForge/Alphas by default)
appear in the picker's **Images** section, so you can switch between them with one click. The alpha's top edge
points up the screen; with **Drag Stamp** it follows the drag direction instead.

An image you load with **Load image...** stays in the same **Images** section after you pick another alpha, and
after a restart. Right-click it and choose **Remove from list** to take it off (the image file is not touched).

A picture you pick as the alpha is also kept for that brush: the next start (or update) begins with it, without
**Save Brush Settings** (only the alpha is kept; Size and the rest still need it). Pick another alpha to replace it, or
**Reset Brush to Default** to forget it. If the image file has moved, the status line says the saved picture could not be loaded.

From a script: `brush_set_alpha name=square`, or `brush_set_alpha path=bark.png invert=true`.

### Alpha options

Under the preview in **Sculpt > Alpha**:

| Option | What it does |
|---|---|
| **Follow stroke direction** | The alpha turns with the stroke, its top pointing the way you draw: scales, stitches and hair line up along the stroke. Small wobbles are smoothed out, as with Blender's Rake: the direction is taken again each time the cursor has gone 20 pixels. |
| **Angle** | Turns the alpha by a fixed angle (-180 to 180 degrees, counter-clockwise), on its own or on top of the stroke's direction. |
| **Angle jitter** | Turns each dab by a random angle, up to this many degrees either way, to break up repeats. |
| **Scale jitter** | Makes each dab bigger or smaller by a random amount, up to this many percent either way (0 to 90). |
| **Position jitter** | Moves each dab off the cursor by a random amount, up to this many percent of the brush radius (0 to 100), along the surface. |
| **Tile across** / **Tile down** | Repeats the alpha 1 to 8 times across and down inside the brush; the preview shows the result. |

They work with every brush, custom and Community brushes included, and each brush keeps its own (see [Each brush keeps
its own settings](#each-brush-keeps-its-own-settings)). **Save Brush Settings** on a custom brush also writes Follow
stroke direction, Angle and Angle jitter into its brush file, so a brush you share (a brush code, a .sfpack) turns its
alpha the same way for everyone. Vector displacement stamps have the same options: see [Stamp
rotation](#stamp-rotation).

From a script: `brush_alpha_options follow_stroke=true angle=30 angle_jitter=10 scale_jitter=20 position_jitter=30
tile_x=2 tile_y=2`. Scale and Position jitter are for the dots strokes; a Drag Stamp keeps the size and place you give
it.

### Alpha pool

An **alpha pool** makes each dab draw with a different alpha, picked at random from a set: planks, pores or chips
that never repeat. Together with Angle, Scale and Position jitter, a long stroke looks like many separate stamps.

1. Put your images in a sub-folder of the Library's `Alphas` folder (for example `Alphas/Planks`); any PNG, JPG, BMP or
   TGA works, and the **Alpha** tab shows the sub-folder as its own tile.
2. In **Library > Alpha**, right-click the folder and choose **Use folder as alpha pool** (up to 32 images, taken
   A-Z). Or right-click single alphas, in the Library or the alpha list, and choose **Add to alpha pool**.
3. **Sculpt > Alpha** shows *Alpha pool: N* with a **Clear** button. Stroke as usual; a **Drag Stamp** takes one alpha
   per stamp.

A stroke repeats the same way when it is played back, and each new stroke picks a different order. The pool is kept
until you quit and is not part of a brush or a project; Tile does not apply to pool alphas.

Images are used at up to 512 px. From a script: `brush_alpha_pool folder=...`, `brush_alpha_pool name=...`,
`brush_alpha_pool path=...`, `brush_alpha_pool clear=true`.

**Procedural wood grains.** Three alphas made in code come with the app: **Procedural Wood Straight**, **Procedural
Wood Cathedral** and **Procedural Wood Weathered**. They are not scans and say so; they stand in until you have real
scans of your own planks (scan or photograph boards you own, or use images you have the licence to use).

### Stencil

A **Stencil** is an image laid over the view that you sculpt and paint *through*: wherever it covers the model, a
stroke takes its detail (the sculpt brushes its brightness, white = full effect, as an alpha; Vertex Paint its
colours). Off the image a stroke works as if there were no Stencil (**Outside the image**, below). It stays put on the screen while the model turns under it, so you place it,
stroke over it, turn the model or move the stencil, and stroke again.

![A Cobblestone stencil over a sphere, turned and placed with Adjust](images/wn-stencil-overlay.jpg)

1. In **Sculpt > Alpha**, under **Stencil**, click **Load image...** (any PNG, JPG, BMP, TGA, PSD or GIF), or
   **Use alpha** to make the brush's alpha (a built-in pattern or one from your Library) the stencil.
2. Turn on **Adjust**: drag inside the stencil to move it, a corner to scale it, the round handle above it to turn it
   (<kbd>Shift</kbd>: 15 degree steps). The arrow keys move it, <kbd>-</kbd> and <kbd>=</kbd> scale it,
   <kbd>,</kbd> and <kbd>.</kbd> turn it (<kbd>Shift</kbd>: finely). <kbd>Enter</kbd> or <kbd>Esc</kbd> goes back to
   sculpting.
3. Stroke over it with any brush that takes an alpha: the built-in sculpt brushes, custom and Community brushes and
   the Paint brush. The brush's own falloff, Intensity, mask and alpha still apply on top.

![The same sphere with the stencil hidden: four Standard strokes left its stones](images/wn-stencil.jpg)

| Option | What it does |
|---|---|
| **Show** | Hidden, the stencil is off and brushes work as if it weren't there. |
| **Invert** | Uses the image's negative: black works, white leaves the surface alone. |
| **Tile** | Repeats the image across the whole view, for skin, fabric and other patterns. |
| **Outside the image** | **Sculpt** (the default): a stroke past the image's edge works as if there were no Stencil (fading in over a short distance, so the edge leaves no wall). **Block**: it does nothing there, so the image's edge is a wall. A tiled image covers the whole view. |
| **Paint its colours** | Vertex Paint lays the image's own colours; off, its brightness masks the paint colour. |
| **Hide while navigating** | Fades the stencil while the view turns, moves or zooms, so you see the model under it. |
| **Opacity** | How strongly the overlay shows. The brushes always take the whole image (use Intensity to go lighter). |
| **Size** / **Angle** | Its height in percent of the view's, and its turn; **Reset placement** centres it again. |

With symmetry on, the mirrored side gets the stencil mirrored, as the stroke is. Stencils work on [micro
levels](micro-levels.md) too. Move, the Kelvinlet brushes, vector displacement stamps and the mask brush don't use it.

Texture painting doesn't take it yet (Vertex Paint does). The stencil isn't saved with the project. From a script:
`stencil_load path=skin.png`, `stencil_set x=0.5 y=0.5 size=0.8 angle=30 tile=true outside=block`, `stencil_clear`.

## Vector displacement brushes

A vector displacement brush stamps a whole 3D shape in one
click: a horn, an ear, a cluster of scales, a nostril. An alpha can only push the surface up or down; a vector
displacement map (VDM) moves every point of the stamp in any direction, so the shape can lean over, curl and
overhang, as nothing made with a height ever can.

![Horns, an ear curl, scales and two nostrils, one stamp each, and Sculpt > Brush > Vector Displacement](images/vdm-brushes.jpg)

### Stamp a VDM

1. Open **Sculpt > Brush** and its **Vector Displacement** section, and click a map: **Horn**, **Ear Curl**,
   **Scales**, **Nostril**, **Rivet** (a domed head whose rim overhangs), **Stitches** (thread bars across a seam,
   drawing it together), **Skin Fold** (a roll of skin hanging over a crease), **Wrinkle Line** (a fine pinched
   crease), **Crack** (a jagged split whose sides part) or **Rock Ledge** (a stepped shelf jutting out over the
   layer below). They're also in the Library's **Brush** tab. The **VDM** brush becomes the brush and the stroke becomes **Drag Stamp**. (While the
   VDM brush is the brush, the Alpha tile on the left shelf shows its map, and the alpha picker lists the maps
   first. The VDM brush is also in the brush picker: <kbd>B</kbd> <kbd>V</kbd> <kbd>D</kbd>.)
2. Click on the model where the stamp should sit and drag: the drag's length sets the size and its direction
   points the top of the map, so a horn leans the way you drag. Let go to keep it.

- **Slide Stamp** stamps at the brush size instead and slides the stamp under the cursor until you let go.
- **Intensity 50** (the default) presses the map at its own shape; 100 doubles it, lower values flatten it.
- **Alt** digs the shape in: the sideways motion stays and the height flips (a horn becomes a curved hole, a
  nostril a bump). Blender's VDM brushes invert the same way.
- **Symmetry** mirrors the stamp exactly (the mirrored horn leans the mirrored way), the **mask** holds it back,
  and each stamp is one undo step. Sculpt layers record it like any stroke.
- The **Dots** stroke works too: each dab adds the shape again, for rows of studs or scales.

### Stamp rotation

While the VDM brush is the brush, **Stamp rotation** sits under the map's preview, with the same three options as
[Alpha options](#alpha-options):

| Option | What it does |
|---|---|
| **Follow stroke direction** | On (the default): Drag Stamp turns the stamp with the drag, and a Dots stroke turns it along the stroke. Off: the drag only sets the size, and every stamp keeps Angle's turn (horns that all stand the same way however you drag). |
| **Angle** | A fixed turn, -180 to 180 degrees counter-clockwise, on its own or on top of the drag's direction. Slide Stamp takes it too (it slides the stamp without turning it). |
| **Angle jitter** | Each stamp turns by a random angle, up to this many degrees either way: scattered horns, rivets or scales that don't all face the same way. |

The VDM brush keeps its own, separate from the alpha brushes'; **Save Brush Settings** keeps them for next time,
and a custom brush saves them in its brush file, so they travel in brush codes and [packs](packs-and-macros.md). From a
script: `brush_alpha_options follow_stroke=false angle=45 angle_jitter=20`.

> **Tip:** a VDM moves points sideways, so it needs points to move: on a coarse mesh the shape breaks up into
> spikes. Add levels first (the model above has 330 000 triangles), and stamp at the highest
> [subdivision level](subdivision-levels.md); stepping down and back up keeps the stamp. Use Front faces only
> on thin parts so the stamp doesn't reach through to the other side.

### Make your own VDM

1. In **Sculpt > Brush > Vector Displacement**, click **New VDM Plane**. A flat 2 x 2 grid appears as a new Part,
   seen from the top, with its border masked (so the stamp blends into any surface); the other Parts are
   hidden. **Plane Res** sets how many quads it has (256 by default).
2. Sculpt the shape with any brush: overhangs are welcome (Move, Tendril, Inflate). Add levels to the plane for finer
   detail. Keep the border flat.
3. Type a name, choose the **Map Size** (256 pixels holds most shapes, 512 fine detail) and click **Create VDM**.
   The new map is saved in your brush library, shows in the list and becomes the VDM brush's map.
4. Show your model again in the [Part](parts.md) palette (its eye) and stamp away.

The top of the screen when you look at the plane from the top is the top of the map: the side a Drag Stamp drag
points to. The plane's UVs record where each point started, so what Create VDM captures is how far each point
moved, sideways and up.

### Load and export maps

**Load VDM...** reads an OpenEXR (16- or 32-bit, any compression) or a `.sfvdm`; dropping an `.exr` on the window does
the same. A loaded EXR is kept in your brush library as a `.sfvdm`, so it's there next time.

**Export EXR...** writes the brush's map as a 32-bit float EXR. Right-click a map you made or loaded to delete it.

Maps use the convention of Blender's **VDM Brush Baker** and its Draw brush with *Vector Displacement*:

| Channel | Means |
|---|---|
| R | X: toward the stamp's right |
| G | Y: toward the stamp's top (the image's top row; the drag direction of Drag Stamp) |
| B | Z: out of the surface |
| Units | brush radii: (0, 0, 0.5) lifts the surface by half the radius; the map covers the brush's square |

So maps from Blender's VDM Brush Baker load as they are, and exported maps work in Blender: add an image texture
with the EXR (Color Space: Non-Color) to a Draw brush, set the texture's **Mapping** to **Area Plane**, turn on
**Vector Displacement** in the brush's Texture panel, and use the **Anchored** stroke at Strength 1 (see
[Working with Blender](blender.md#vector-displacement-maps)). Blender's brush touches only the round area of the
brush, so the corners of a map are cut off there; in SculptForge the whole square stamps.

Maps made in other applications may use other axes. If a map stamps lying on its side, load it again with **Swap Y/Z**; if it is mirrored or leans
the wrong way, with **Flip X** or **Flip Y** (**Flip Z** for a map that digs in where it should rise). **Scale**
multiplies a map made in other units.

From a script: `vdm_set name=horn` or `vdm_set path=ear.exr swap_yz=true`, `vdm_stamp point=0,0.5,0 radius=0.3
angle=30`, `vdm_new_plane`, `vdm_capture name="My horn" exr=horn.exr`, `vdm_export path=horn.exr`, `vdm_list`,
`vdm_delete name="My horn"`.

## Kelvinlet brushes

**KelvinGrab**, **KelvinTwist**, **KelvinScale** and **Elastic Tendril** move the surface the way an elastic solid
moves when you push, twist or squeeze it. Each is the exact solution of the equations of elasticity for a
softened point load (the "regularized Kelvinlets" of de Goes and James, SIGGRAPH 2017), so the surface follows
your hand like clay: there is no falloff edge to see, the deformation fades smoothly over about twice the brush
radius, and the material around it reacts the way real material does.

![KelvinGrab pulls with symmetry and Squash at 100, and a KelvinTwist in the middle: no falloff edge anywhere](images/kelvinlet-brushes.jpg)

- **KelvinGrab** works like Move: press on the model and drag; the point under the cursor goes where the cursor
  goes and the surface around it follows elastically.
- **KelvinTwist** turns the surface around where you pressed, about the view direction. Drag right to turn
  clockwise, left to turn back; the turn is strongest at the centre and fades out, and every ring keeps its
  shape (a true rotation), so twisted shapes keep their volume. Good for twisting horns, tentacles, folds of cloth
  and spiral shells.
- **KelvinScale** pinches (drag left) or swells (drag right) the surface toward or away from where you pressed.
  It never folds the surface through the centre, however hard you pinch.
- **Elastic Tendril** pulls horns, tentacles and spikes out along the stroke like Tendril, but its pull narrows as it
  travels, so shapes taper to a tip by themselves.

Their settings are in **Sculpt > Brush > Kelvinlet & Capture**:

- **Squash** (0-100) is how the material keeps its volume (its Poisson's ratio). At 0 it's rubbery: pulling it
  just stretches it. At 100 it's incompressible clay: pressing in makes the surface bulge up around your thumb and
  pulling out draws the sides in, as clay does. 50 is the default.
- **Sharpness** gives the brush a tighter, more pointed peak at its centre while keeping its soft reach, for
  pulling out points and tips.

**Intensity** sets how strongly the surface follows (50 and above: the grabbed point follows the cursor
exactly), pen pressure scales it, and like every brush they respect symmetry, the mask, hidden parts and sculpt
layers, and each stroke is one undo step. They don't remesh with dynamic topology on (like Move).

> **How it stays fast:** a Kelvinlet's influence never quite reaches zero, so each move works out how far its
> effect is still more than 4% of its largest (about twice the brush radius) and only touches the points inside
> that distance, fading the last part smoothly to nothing. A fast drag between two frames is worked out in small
> pieces in one pass. Because it reaches further than Move, it costs more: on models of 20 million triangles and
> up, keep the brush small or step down a subdivision level for big elastic moves (see
> [Performance](performance.md)).

## Cloth brush

The **Cloth** brush treats the surface near the stroke as fabric. Drag across a sleeve or a sheet and the
cloth follows the brush, bunching into folds on the side you push toward; the folds keep the fabric's length
instead of stretching it like rubber. Only the surface within a few brush radii of the stroke moves, and masked
areas hold still like pins, so mask a seam or a cuff to keep it in place.

Set it up in **Sculpt > Brush > Cloth**, or in **Tool > Cloth**, which shows these settings together with
[Drape](#drape) in one place (**Cloth settings...** under the Cloth brush's settings and under Drape opens it):

- **Mode**: **Drag** (the cloth follows the stroke), **Push** (presses it in along the surface; <kbd>Alt</kbd>
  pulls it out, and the cloth around follows), **Settle** (only gravity: the cloth under the brush sags and drapes
  over what's below), **Grab** (the cloth where the stroke starts is held and follows the brush; the cloth around it
  trails and folds), **Expand** and **Pinch** (spread the cloth out from the brush centre or gather it in;
  <kbd>Alt</kbd> swaps them), **Inflate** (adds fabric under the brush, so it balloons out and wrinkles where it
  can't; <kbd>Alt</kbd> takes fabric away).
- **Fabric**: **Silk** makes many fine folds, **Cotton** medium ones, **Denim** broad ones, **Leather** a few wide,
  stiff ones.
- **Gravity**: pulls the cloth down while you drag, so folds hang (0 keeps it in place).
- **Reach**: how far around the brush the cloth is simulated, in brush radii. More lets folds travel further.
- **Steps**: simulation steps per dab. More is softer and settles further, but slower.
- **Soft body**: 0 leaves the cloth where the brush puts it. Higher values make it spring back toward its shape
  at the start of the stroke, like a stuffed or elastic surface.
- **Self-collision** (on by default): folds push against each other instead of passing through.
- **Collide with other Parts**: the cloth rests on the other visible Parts instead of passing through them, so a
  shirt Part settles onto the body Part under it.

The Cloth brush works with symmetry and sculpt layers, and one stroke is one undo step. It doesn't apply to micro
levels.

## Drape

**Drape** drops a whole Part as cloth: it falls under gravity onto the other visible Parts and settles there, the
way a sheet settles over a chair or a shirt over a body. Make the cloth Part (a plane, an extracted shell, a
garment you sculpted roughly), place it above the body, and with it active open **Tool > Drape** (or **Tool > Cloth**,
which also holds the Cloth brush's settings):

- **Fabric**: **Silk** flows into many fine folds, **Cotton** medium ones, **Denim** holds broad folds,
  **Leather** barely folds.
- **Wind**: how hard the air blows, in metres per second (3 is a breeze, 8 makes flags fly, 15 is hard to walk
  in). Above 0 you also get where it blows **Toward** (a heading in degrees; **From view** points it from the camera
  into the scene), its **Lift** up or down from level, and **Gusts**: how much it varies from place to place and
  moment to moment. Wind pushes on the cloth's face and skims along its edge, so a sheet side-on to it barely moves.
  You can change all of it while the simulation runs. In gusts the cloth ripples and never quite settles: press
  **Keep** at the frame you like (it stops by itself after a minute). A steady wind holds a pose, though its folds
  may keep fluttering, as a flag's do; the simulation then stops at its frame cap and keeps the pose.
- **Units per metre**: how big the sculpt is in real life. Cloth falls by real size, so a sculpt modelled at real
  size (a SculptForge unit is a metre) uses 1; a body 2 units tall that should be a 1.8 m person uses 1.11.
- **Pins from mask**: masked areas hold still, like pins: mask a waistband or a collar to hang the cloth from it.
- **Collide with other Parts**: the cloth rests on the other visible Parts (hide a Part to let the cloth fall
  through it).

**Simulate** shows the cloth moving live. When it comes to rest the result is kept as one undo step; **Pause** /
**Resume** stop and continue, **Keep** stops and keeps where it got to, **Reset** puts the Part back. Sculpting or
running a command while it moves keeps where it got to first.

The result is a normal Part: sculpt it, or give it thickness with Extract. From a script: `cloth_drape fabric=denim`,
with wind `cloth_drape fabric=silk wind=6 heading=90 lift=10 gusts=0.5 frames=600`.

## Fold guides

**Fold guides** are curves you draw on a cloth Part to say where its folds go: the **Cloth** brush and **Drape** then
buckle the fabric along each curve, so the folds run parallel to it, the way a pleat or a crease line would. Open
**Tool > Cloth > Fold guides** with the cloth Part active:

- **Fold Guides** (the brush button): drag on the cloth to draw a curve (teal, to tell it from the amber Quad Remesh
  guides). A curve that ends where it started becomes a loop. Symmetry mirrors it; <kbd>Alt</kbd>+click a curve deletes
  it; pick any brush, or press <kbd>Esc</kbd>, to sculpt again. **Delete Last** and **Clear** remove curves.
- **Fold strength**: how firmly the cloth folds along the curves. 0 ignores them; 100 pre-creases the fabric there.
  Stiff fabric (Leather) needs more than Silk.
- **Fold width**: how far from a curve the pull reaches, as a share of the Part's size. A narrow band makes one
  crisp fold, a wide one a bundle of folds.

Masks decide where folds can form: masked areas stay pinned, so they never fold. The curves are kept with the Part and
saved in the project; Quad Remesh ignores them. In the Classic layout **Tool > Cloth** is a newer row: turn on
**Edit > Preferences > Interface > Show newer menu rows** to see it. From a script: `fold_guide points="x,y,z x,y,z ..." symmetry=x`, then
`cloth_drape fold_strength=0.8 fold_width=0.05`.

## Tool > Cloth

Everything cloth in one place: **Tool > Cloth** shows the [Cloth brush](#cloth-brush)'s settings (mode, fabric,
gravity, reach, steps, soft body, collisions), the [Fold guides](#fold-guides) and [Drape](#drape) (fabric, wind, units
per metre, pins, Simulate) one under the other, with a line on what each part does. They are the same controls as in **Sculpt > Brush > Cloth**
and **Tool > Drape**, not copies: a fabric picked here is the fabric there. **Cloth settings...** under the Cloth
brush's settings and under Drape opens it. In the Classic layout it is a row added after 0.13.0: turn on
**Edit > Preferences > Interface > Show newer menu rows** to see it (the SculptForge layout shows it always).

## Capture an alpha or a VDM from the model

Any detail you have sculpted can become a brush in two seconds: **Capture from view**
(<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>C</kbd>, or the button in **Sculpt > Brush > Kelvinlet & Capture**).

![A horn captured from the sphere (the window: its height alpha and VDM) and cloned along a stroke below it](images/capture-from-view.jpg)

1. Press <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>C</kbd> and drag a square over the detail, corner to corner (hold
   <kbd>Shift</kbd> as you press to drag a circle from its centre instead). <kbd>Esc</kbd> cancels.
2. The **Capture from view** window shows two results, side by side:
   - a **height alpha**: the surface's height toward you, measured from a plane fitted to the surface and
     scaled to black-to-white;
   - a **vector displacement map**: the true 3D offset of every point from a smooth base surface, in that base's
     own frame, so overhangs and sideways leans come along.
3. Adjust if needed: **Base Smoothing** decides what counts as detail (0 measures from a flat plane, the whole
   shape; higher takes more of the broad form away, so a wrinkle captured on a curved forehead stamps flat),
   **Edge Fade** blends the border out, **Resolution** sets the pixels, **Fit plane** and **Invert** apply to the
   alpha. Changes capture again from the same square.
4. Use it: **Use as Alpha** (it shapes every brush), **Use as VDM** (the VDM brush stamps it with Drag Stamp),
   **Detail Clone** (paint copies along strokes) or **Save to Library**: the alpha goes to your Library
   **Alphas** folder as a PNG and the VDM to your brush library, both with thumbnails (the VDM also shows in the
   Library **Brush** tab, the alpha picker and Sculpt > Brush > Vector Displacement).

The square is captured along your view, so look at the detail straight on. The capture takes about a tenth of a
second for a small detail and a second or so for a large patch of a 20-million-triangle model.

### Detail Clone

**DetailClone** stamps the VDM brush's map (a captured one or any other) along your stroke, one copy every stamp
width, each turned so its top points the way the stroke goes: rows of scales, rivets, stitches or warts that follow a
curve. **Clone Spacing** sets the distance between copies (1 = edge to edge) and **Clone follows stroke** can keep
every copy upright instead.

Size sets their size and Intensity their depth; a click without moving stamps one. Each copy is shaped to the surface
under it.

## Symmetry

Symmetry mirrors every stroke, including mask and paint strokes.

- **X** mirrors left and right. It is **on by default**; press <kbd>X</kbd> to toggle it.
- **Y** mirrors top and bottom, and **Z** mirrors front and back. They have no default key (you can assign one;
  see [The interface](interface.md)).

The **X**, **Y** and **Z** buttons are on the top shelf and in **Sculpt > Symmetry & Gizmo**. You can combine them:
X and Z together give four-way symmetry.

Symmetry mirrors across the scene's axes through the origin. Models that are centred on the origin, such as
SculptForge's primitives and most character exports, mirror correctly. If a stroke lands in the wrong place on
the other side, the model is off-centre: turn on **Local** (below).

To see where the strokes mirror, turn on **View > Show symmetry line** (also under the buttons in **Sculpt > Symmetry &
Gizmo**): a thin line, in the axis's colour, where each mirror plane cuts the active Part (a plane seen from the side is a
line; from a corner it shows as a square). It is off by default and kept in your preferences; scripts use
`symmetry_line on=true|false`.

### Radial symmetry

Radial symmetry repeats every stroke around an axis, for wheels, flowers, columns, crowns and other round
ornaments. Turn it on with **R** on the top shelf or in **Sculpt > Symmetry & Gizmo > Symmetry**, then set:

- **Radial Copies**: how many copies, evenly spaced around the axis (2 to 64; 8 to start with).
- **X axis**, **Y axis** or **Z axis**: the axis the copies turn around (Y, up, by default).

Radial symmetry works with the mirror axes: with **X** on as well, each copy is also mirrored, so 8 radial copies
make 16. It applies wherever symmetry does: every brush and stroke type, mask and smooth strokes, vertex paint and
texture painting, Rectangle Mask / Lasso Mask and Select Rectangle / Select Lasso, Dynamic Topology (new triangles
appear on every copy) and Insert on the model. The brush cursor shows on every copy, so you can see where each
one lands.

### Local symmetry

**Local** (next to **R** in **Sculpt > Symmetry & Gizmo > Symmetry**) puts the mirror planes and the radial axis through the
middle of the active Part (the centre of its bounding box) instead of the world origin. Use it for a Part that
isn't centred on the origin, such as a button on a jacket or a wheel on a car. The centre follows the Part: it is
worked out again when you switch Parts or after an edit. Local also follows the Part's turn: when you rotate the
whole Part (the Gizmo or `transform`, nothing masked), its mirror planes and radial axis turn with it, so a turned head
still mirrors onto the right feature. **Reset local axes** (under **Local**) puts the planes back on the world's X, Y and
Z, as one undo step. Projects save the turn with each Part. For a head that is already turned when it reaches you (imported,
or saved by an older version), set the planes yourself: in the Gizmo panel leave the orientation on **World**, Alt+drag a rotate ring
until the gizmo's axes line up with the head (the gizmo turns, the model stays; add Shift to snap to 15 degrees, the quick
exact way for a head turned by a round number), then click **Set local axes from gizmo** (under **Local**). It is one undo
step too. Don't use Alt+click on the curved skull for this: it tilts the gizmo to that spot's surface, not to the head.

Local works with every brush and stroke type (Draw, Clay, Inflate, Crease, Pinch, Smooth, Move, masks, paint and
Insert alike), not only Insert. For a mirrored second Part that follows the first, see [Mirror Copy](linked-duplicates.md#mirror-copy).
The planes are worked out in the Part's own mesh, so they hold when the Part is a linked or Mirror Copy that has been moved or
turned on its own (a Mirror Copy with **Follow** unticked): stroke on either ear and it mirrors about that ear's own centre and axes.

**R** and **Local** have no default key; you can assign one (see [The interface](interface.md)). Projects save
the symmetry settings, radial and local included. Scripts and `sculptforge-cli` use the same settings: commands
that take `symmetry` (`stroke`, `vdm_stamp`, `mask_rect`, `mask_lasso`, `hide_rect`, `hide_lasso`,
`insert_primitive`, `insert_mesh`) also take `radial` (the count), `radial_axis` (`x`, `y` or `z`) and `local`
(`true` for the Part's centre), for example `stroke points=... symmetry=x radial=8 radial_axis=y`.

## Pen pressure and tablets

SculptForge reads pen pressure from graphics tablets and pen displays through the operating system. When it
receives pen input, **Sculpt > Draw & Tablet** shows **Pen pressure** with the current value; before that it says
**No pen detected**.

Two toggles decide what pressure does. They are on the top shelf and in **Sculpt > Draw & Tablet > Tablet**:

| Toggle | Default | Effect |
|---|---|---|
| **Pressure > Strength** | On | Pen pressure scales the brush strength. |
| **Pressure > Size** | Off | Pen pressure scales the brush size (down to 5% at the lightest touch). Move, KelvinGrab, KelvinTwist and KelvinScale always grab with the full size. |

**Each brush can override them.** **Sculpt > Brush > Pen pressure** (and the same switches in [Brush
Lab](brush-lab.md) and **Edit > Preferences > Tablet**) sets **Size** and **Strength** for the brush you are holding
to **Use global**, **On** or **Off**. **Use global** follows the toggles above; **On** and **Off** apply to that brush
whatever the toggles say, so you can keep Pressure > Size on for Clay and off for Standard. Grab brushes (Move,
KelvinGrab, KelvinTwist, KelvinScale, Tendril and Elastic Tendril) start with **Size: Off**, every other brush with
**Use global**.

The switches are kept per brush like its size and alpha: **Sculpt > Brush > Save Brush Settings** keeps them for the
next start, **Reset Brush to Default** puts back the brush's default, and a custom brush also keeps them in its
`.sfbrush` file. Brush settings saved before 0.11.1 load as **Use global** (grab brushes: **Size: Off**).

Pressure applies only to strokes made with the pen; mouse strokes always use full pressure. Custom brushes
also have a **Pressure curve** setting that makes them respond to a light or a firm touch (see
[Brush Lab](brush-lab.md)). If the pen moves the cursor but pressure does nothing, see
[Troubleshooting](troubleshooting.md).

**Edit > Preferences > Tablet** checks and tunes the pen:

- a pressure meter and a draw-test area, to see what the tablet reports at a light touch and a full press;
- a pressure curve for all brushes (Soft, Linear or Firm, or set **Curve**, **Minimum**, **Maximum**, **Threshold**
  and **Full pressure at** yourself), applied before each brush's own curve;
- the eraser end (default **Invert**, like holding <kbd>Alt</kbd>) and the side buttons (default:
  lower button right-click to rotate the view, upper button **Invert**, third button **Pan view**). A side button
  can open a [radial menu](#radial-menus) instead (Edit > Preferences > Input > Radial Menus).
- **Mouse mode (relative)**: the pen moves the cursor by how far it moves, like a mouse, and putting it down
  elsewhere on the tablet leaves the cursor where it was, with the driver in pen mode or in its own mouse mode.
  While the pen is in range the arrow is drawn at the brush (the system's is hidden), so brush, arrow and clicks
  always agree (#72).

These settings save themselves. Setup notes for Windows
Ink, macOS and Linux are in
[docs/tablet.md](https://github.com/islandmed/SculptForge/blob/main/docs/tablet.md).

## Customize the bottom shelf

The bottom shelf holds your most-used brushes. By default it shows Standard, Clay, Clay Block, Sharp Crease,
Move, Smooth, Inflate, Pinch, Flatten, Crease, Trim, Tendril, Layer, Nudge and Paint.

![The bottom shelf](images/bottom-shelf.jpg)

- **Add a brush**: click the **+** tile at the end of the shelf and pick a brush, built-in or custom. Or
  right-click any tile in the brush picker and choose **Add to bottom shelf**.
- **Remove a brush**: right-click its tile and choose **Remove from shelf**.
- **Reorder**: turn on **Edit > Preferences > Saving & Layouts > Customize Shelves**, then <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+drag a
  tile to a new place.
- **Change a brush's key**: <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+click its tile, then press the new key.

Shelf changes save themselves. **Edit > Preferences > Saving & Layouts > Save my layout** marks the layout that
**Restore my saved layout** returns to. See [The interface](interface.md) for more on customizing.

## Sculpt from a script

The `stroke` command applies a brush along a path on the active Part, as one undo step. It is useful for
scripted detailing and for AI agents:

```sh
sculptforge-cli -c 'new_sphere subdivisions=6; stroke brush=Crease points="-0.6,0.2,0 0,0.4,0 0.6,0.2,0" symmetry=x; export_glb path=out.glb'
```

Points are projected onto the surface along `view` (default `0,0,-1`, the front view). `radius` (world units),
`strength`, `pressure`, `invert`, `spacing`, `curve` and `seed` work as in the viewport. See
[Scripting and automation](scripting.md).

## See also

- [Brush Lab and sharing brushes](brush-lab.md): design brushes with AI, the brush library and brush codes
- [Masking](masking.md): protect areas from every brush
- [Vertex Paint and materials](vertex-paint.md): Paint brush, Rgb and colour
- [Sculpt layers and blend shapes](layers.md): sculpt into a layer you can dial in and out
- [Dynamic topology](dynamic-topology.md): brushes that add triangles where they need them (dynamic topology)
- [Keyboard and mouse reference](shortcuts.md)
