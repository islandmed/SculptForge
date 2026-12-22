# Forge Spheres

![A posed figure sculpted in SculptForge](images/wn-0120-pose.jpg)

> **In short:**
> - Block out a base mesh from connected spheres: torso, head, limbs, tail.
> - **Preview** (<kbd>A</kbd>) shows the skin over the spheres.
> - **Make Mesh** turns the skin into a new Part you sculpt as usual.
> - Ready-made posable figures: [Mannequins](mannequins.md).

Forge Spheres (experienced sculptors: Forge Spheres) block out an organic base mesh from connected spheres: start from one root sphere, grow a torso, a head,
limbs, fingers, a tail or branches from it, set the proportions, look at the skin over them, then turn it into a
mesh you sculpt as usual. It is the quickest way to get the structure of a character or creature before any detail.

## Make a Forge Sphere Part

**Tool > Forge Spheres > New Forge Sphere** adds a Forge Sphere Part holding one root sphere at the centre and makes it active.
It sits in the Parts list like any other Part, so you can block out a creature next to a model you already
have.

While a Forge Sphere Part is active, dragging on it edits the spheres instead of sculpting. Dragging the background
still navigates. The brush ring is hidden; the sphere under the cursor gets an outline instead.

## Edit the spheres

**Draw** (the default) does all three without switching modes (#167):

- **Click** a sphere to grow a new one from it, half its size, on the surface where you clicked.
- **Drag** a sphere's middle to move it.
- **Drag its very edge** (a thin rim inside the outline, which thickens when the pointer is on it) to resize it:
  the edge follows the cursor. A sphere drawn small on screen has no rim, so all of it moves; zoom in or use
  **Scale** to resize it.

The cursor and a small tag beside it (*drag: move*, *drag: resize*) show what a drag will do before you press.
The **Move**, **Scale** and **Rotate** modes are in **Tool > Forge Spheres** for when you want one action only:

| Mode | On a sphere | On a link |
|---|---|---|
| **Draw** | Click to grow a new sphere; drag the middle to move it, the edge to resize it | Click to add a joint halfway along the link, and drag to place it |
| **Move** | Drag to move it across the screen at its depth. The links stretch to follow | Moves the sphere at the end of the link |
| **Scale** | Drag up or right to make it bigger, down or left to make it smaller | Scales the sphere at the end of the link |
| **Rotate** | Drag to turn it about the sphere it grows from, with everything growing from it; <kbd>Shift</kbd>+drag twists it | Turns the sphere at the end of the link |

In every mode, <kbd>Alt</kbd>+click a sphere to delete it together with everything that grows from it. The root
sphere (orange) always stays.

**Symmetry** (<kbd>X</kbd>) mirrors every edit: grow an arm on the right and the left one grows with it, move a
leg and its twin moves too. A sphere on the centre line stays on it, and a new sphere placed closer to the centre
line than its own radius snaps onto it as one sphere instead of two overlapping twins.

## Moving spheres

A dragged sphere stays under the pointer at its depth in the view (it doesn't drift nearer or farther as it
crosses the screen), and follows the pointer as smoothly on a long tail or many fingers as on a few spheres. Three
ways to control where it goes, in Draw and Move alike:

- Hold <kbd>Shift</kbd> while you drag to swing the sphere around the sphere it grows from: its link keeps its
  length, so you can aim a limb or bend a tail joint without changing its proportions. Press or let go of Shift
  in the middle of a drag; the sphere goes on from where it is.
- **Snap to Surface** (Tool > Forge Spheres): a moved sphere's centre lands on the surface of the sphere under the
  pointer, half sunk in, as a new sphere is. Use it to seat a head or a limb on the body. Off every other sphere, it
  moves at its depth as usual.
- **Whole Branch** (Tool > Forge Spheres): everything that grows from the moved sphere comes along and keeps its
  shape: drag a leg and its foot follows, drag the body and the whole figure moves.

## Scaling and rotating a whole branch

- **Whole Branch** works with **Scale** too (and with a rim drag in Draw): the sphere and everything growing from it
  grow or shrink together, about the joint it grows from, which stays put. Scale a palm and the fingers scale with it.
- **Rotate** turns a sphere and everything growing from it about the sphere it grows from, such as bending a finger at
  the knuckle. It always takes the whole branch; <kbd>Shift</kbd>+drag twists it.

With Symmetry on, the twin follows every move live.

Every drag is one step of the Part's undo history, so <kbd>Ctrl</kbd>+<kbd>Z</kbd> takes back the last sphere
you added, moved or scaled.

> **Tip:** build the structure first with few spheres (one per joint), drag them into place and size in Draw,
> and add joints on links only where a limb needs to bend or swell.

## Pointer only

Everything also works with the pointer alone, without a key held (#8):

- **Drag places child**: with it on, a Draw drag on a sphere makes a new sphere and moves it away from its parent as
  you drag (instead of moving the sphere), so one drag places the next joint of a limb; faint circles along the
  link show the in-between spheres, their sizes blending from the parent's to the new sphere's. With it off, hold
  <kbd>Ctrl</kbd> while you drag for the same.
- **Child size** (Tool > Forge Spheres): how big a new sphere is, in its parent's radii (0.50, half its size, as
  before). A Draw click and Drag places child both start from it; resize any sphere afterwards by dragging its rim.
- **The selected sphere**: the sphere you last clicked or added is outlined in orange. **Delete Selected** deletes
  it and everything growing from it, **Insert Between** adds a joint halfway to the sphere it grows from, and **Set
  as Root** makes it the root: the armature keeps its shape and links and grows from there, so the skin doesn't
  change.
- **Right click** a sphere (a click, not a drag: a right drag still turns the view) for a menu with **Delete
  Sphere**, **Insert Between** and **Set as Root**.

Each is one undo step, and Symmetry mirrors Delete and Insert. From a script: `forgesphere_set_root index=3`.

## Preview the skin

**Preview** (<kbd>A</kbd>) shows the skin over the spheres instead of the spheres themselves, so you can judge the
volumes. The skin is a smooth union of the spheres and the cones between them, with the joints filled out a little.
Turn Preview off to edit the spheres again; while it is on, clicks on the model do nothing.

**Resolution**, beside Preview, sets how dense the skin is, and the preview follows as you change it (with the face
count under it), so you see what Make Mesh will give before you make it.

## Make Mesh

**Make Mesh** builds the skin as a new Part right below the Forge Sphere Part and makes it active:

- It is watertight and made of quads, ready for the brushes, [Dynamic topology](dynamic-topology.md),
  [Add Level](subdivision-levels.md) or [Quad Remesh](retopology.md).
- Each link gets its own [face group](face-groups.md), so you can isolate or mask a limb straight away.
- **Resolution** sets how dense it is: cells across the model's longest side. 128 suits a blockout; raise it for
  thin fingers or tails that come out too thin or broken.

The Forge Sphere Part is hidden and kept. To change the proportions later, show and select it, edit the spheres and
Make Mesh again. The armature is saved with the project.

> **Tip:** for clean edge flow, run [Quad Remesh](retopology.md) on the new mesh, then add levels and sculpt.

## Scripting

The same operations are commands (see [Scripting](scripting.md)): `forgesphere_new`, `forgesphere_list`, `forgesphere_add`,
`forgesphere_set`, `forgesphere_delete`, `forgesphere_insert`, `forgesphere_preview` and `forgesphere_make_mesh`. For example, a
simple figure:

```
forgesphere_new radius=0.5
forgesphere_add parent=0 position=0,0.8,0 radius=0.3
forgesphere_add parent=0 position=0.9,0.1,0 radius=0.2 symmetry=x
forgesphere_make_mesh resolution=160
```
