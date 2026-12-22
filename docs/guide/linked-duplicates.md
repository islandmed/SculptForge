# Linked Duplicates

![Two lion busts side by side](images/qremesh2-compare.jpg)

> **In short:**
> - A Linked Duplicate shares its mesh with another Part but sits in its own place.
> - Sculpt, paint or mask one and every linked copy changes too.
> - Move, turn and scale each copy on its own; **Make Unique** breaks the link.

A **Linked Duplicate** is a Part that shares its mesh with another Part but sits in its own place: rivets on a
belt, the four legs of a table, the teeth of a gear, a row of columns. Sculpt, paint or mask any one of them and
every linked copy changes with it; move, turn or scale each one on its own. A hundred linked copies cost about as
much memory as one mesh, on the graphics card too.

![Three linked copies of one sphere, the last one scaled up: a stroke on it shows on all three; the Parts list shows a link and the count on each row](images/linked-duplicates.jpg)

## Make a linked copy

1. Select the Part in **Tool > Parts**.
2. Click **Linked Duplicate** (or right-click its row > **Linked Duplicate**).

The copy is named `<name> link`, goes right under the original in the list and appears beside it on +X. It becomes
the active Part. Each linked Part shows a link and the number of Parts sharing the mesh at the end of its row; point
at the row to see the count in the tooltip too.

Making a linked copy is undoable: <kbd>Ctrl</kbd>+<kbd>Z</kbd> takes it away again.

## Sculpt any of them

- Brushes, masking, Vertex Paint, texture painting, face groups and whole-mesh tools (remesh, subdivide,
  decimate, layers) work on the shared mesh: every linked copy shows the change at once.
- Strokes land where you see them on whichever copy is active, even when it is turned or scaled. **Symmetry**
  mirrors across the copy's own axes, so a turned copy still sculpts symmetrically.
- Linked copies share one undo history: undo on any of them steps back the shared mesh.
- The copies that aren't active are drawn slightly darker, like other Parts. The mask shows on the active one.

## Move, turn and scale a copy

Use the [Gizmo](gizmo.md) on the active linked Part: it moves, turns or scales that copy as a whole and leaves the
others where they are. Each move is one undo step. Scaling a linked copy is always even (the same along every
axis), so it stays a copy of the same shape; uneven scaling takes the mean.

With a mask (and the Gizmo's **Mask** option on), the Gizmo poses the shared mesh instead: the unmasked part
moves, in every copy, along the active copy's own axes.

`transform` does the same from the [console](scripting.md): `transform translate=0,1,0 rotate=0,90,0`.

## Make Unique

**Make Unique** (in **Tool > Parts**, or right-click the row) gives the active linked Part its own copy of the
mesh. It stays where it is and no longer changes with the others. Its undo history starts fresh.

Deleting a linked Part never touches the others: the mesh stays as long as one Part uses it.

## Mirror Copy

A **Mirror Copy** is a Linked Duplicate that stands as the mirror image of its Part: the other ear, the other wheel, the
second sleeve. It keeps up with the Part live, so you sculpt once and see both sides.

1. Select the Part in **Tool > Parts**.
2. Under **Mirror Copy** click **X**, **Y** or **Z**: the plane the copy is mirrored across (X puts it on the other side
   of a left-right plane). The box beside them says where the plane goes: **World centre** (through 0, 0, 0,
   the usual middle of a face) or **Part centre** (through the middle of the Part itself, so the copy lands
   on top of it, flipped). Right-click the row > **Mirror Copy** does the same.

The copy is named `<name> mirror`, goes under the Part in the list and becomes the active Part. It is a linked copy in
every way (one mesh, one undo history, a few bytes of memory), and in addition:

- **Move the Part and the copy moves mirrored**: drag the Part right and its mirror goes left; turn it and the mirror
  turns the other way. Move or turn the *copy* and the Part follows the same way. Each move is one undo step, and undo
  and redo keep the two in step.
- **Sculpt either one**: it is the same mesh, so a stroke on the copy shows on the Part and the other way round.
- **Pose them apart**: untick **Follow** (under **Mirrors <Part>**, whichever of the two is the active Part) and each one
  moves and turns on its own, so the two ears can be posed differently. Nothing else changes: it is still one mesh, a
  stroke on either still shows on both, and with **Symmetry > Local** every stroke mirrors about the Part's own centre
  and axes in the mesh, so it stays symmetric on whichever ear you draw. **Re-mirror** (beside it) snaps the copy back
  to the mirrored place of its Part and ticks **Follow** again. Each is one undo step (<kbd>Ctrl</kbd>+<kbd>Z</kbd>
  brings the apart place back). Projects keep it; a project saved apart opens apart.
- The copy is a true mirror image: it faces outward, lights correctly and exports as its own outward-facing mesh (OBJ,
  STL, PLY, FBX, glTF and USD write it as geometry where it stands).
- A project keeps the pair and it is still live when you open it again.

**Apply** (it appears beside **Mirrors <Part>** while the copy is the active Part) makes it real geometry: the copy gets its
own mesh, mirrored, with its place folded in, and stops following the Part. Like **Make Unique**, Apply starts the copy's edit
history fresh, so it isn't an undo step (undo the Mirror Copy itself before applying if you want it gone). **Make Unique** lets
the copy go but keeps it standing in the mirrored place (its mesh is then its own, still drawn mirrored). Deleting the Part
frees the copy too: it stays where it stands and moves on its own.

Mirror Copy mirrors the Part *as a whole*; for symmetric sculpting on one mesh use [Symmetry](sculpting.md#symmetry), whose
**Local** setting puts the mirror planes through the middle of the active Part and works with every brush (see
[Local symmetry](sculpting.md#local-symmetry)).

## Linked copies in files

| Format | What happens |
|---|---|
| Project (`.sfproj`) | The links and each copy's place are kept; the mesh is saved once |
| glTF / GLB | One mesh, one node per copy with its own matrix |
| USD (`.usda`, `.usdz`) | The first copy holds the mesh; each other copy is an `instanceable` prim that references it, with its own transform |
| OBJ, STL, PLY, FBX, Bridge | Every copy is written as its own mesh, where it is |

**Merge down** and **Merge visible** put every Part where it is in the scene, so merged linked copies end up as
separate pieces of one mesh. Projects with linked copies need SculptForge 0.12 or later to open.

## Arrays

An **Array** shows the active Part as copies placed by a rule, live: a ring of teeth, a row of studs, a grid of
tiles, a spiral of scales. The copies are drawn from the Part's own mesh, like linked copies, so sculpting the Part
changes every copy at once and 64 copies of a dense Part cost about the memory of one.

1. Select the Part in **Tool > Parts**.
2. Pick a rule in **Array** (below the Boolean row):

| Rule | Settings |
|---|---|
| **Radial** | The axis (**X**, **Y**, **Z**), **Count**, **Span** (360 = a closed ring; less puts the last copy at the end of the angle), **Radius**, **Centre** |
| **Linear** | **Count**, the offset from one copy to the next (X, Y, Z) |
| **Grid** | Copies along X, Y and Z, and the spacing along each |
| **Spiral** | **Count**, the axis, **Turns**, **Rise** (from the first copy to the last along the axis), **Radius**, **Centre** |

Count includes the Part itself (up to 1024). The ring turns about the axis through **Centre** (the scene origin to
start with; **Origin** puts it back there), so a Part beside the origin makes a ring round it. **Radius** moves that
centre away from the Part (along -X for the Y axis, -Y for X and Z), so the ring gets wider; a new ring on a Part
that sits on the axis starts with a radius of the Part's size, so the copies don't all land in one place.

All the arrays' copies in a project show up to 100 million triangles together; past that, the panel says how many items
are shown, exports write those (and their message says how many), and **Apply** and **Merge** ask for a lower count.

A Part that is glass draws each copy as its own glass, which costs more than an ordinary copy, so the view draws up to 64
copies (fewer for a dense Part, about 16 million triangles in all) as glass and shows the rest solid; the panel says how
many. Exports, **Apply** and **Merge** still use every item.

Every change is one undo step; drag a slider and the copies follow, then it is recorded when you let go.

- The Part itself stays where it is: sculpt, mask and paint it as always, and every copy follows. **Symmetry**
  works on the Part in its own space, so each copy shows the symmetric stroke too.
- The copies are drawn a little darker, like Parts that are not active, and can't be picked or sculpted on their
  own; Apply them to get Parts you can.
- **Apply** turns the copies into linked Parts named `<name> 2`, `<name> 3`..., each where its copy was. They still
  share the mesh; **Make Unique** breaks a link.
- **Merge** puts every copy into the Part's own mesh, as real geometry (each copy gets its own face group). A Part
  that is linked to others can't merge (they share its mesh): Make Unique first, or Apply. Merge stops at 40 million
  triangles (one real mesh); past that, Apply (the Parts share one mesh).
- **Remove** takes the array away. Apply, Merge and Remove are one undo step each; undo brings the array back.
- Projects keep the array; versions before it open the Part alone. Every export writes the copies: glTF, GLB and
  USD as instances of one mesh, OBJ, STL, PLY and FBX as geometry where they are shown.
- **Frame** (<kbd>F</kbd>) takes the copies in. A Part with a Boolean shows its copies without the Boolean.

## Scripting

| Command | What it does |
|---|---|
| `part_duplicate_linked` | A linked copy of the active Part (or `index=` / `name=`); `offset=x,y,z` places it (default: beside it on +X) |
| `part_make_unique` | Give a linked Part its own mesh |
| `part_mirror_copy` | A [Mirror Copy](#mirror-copy) of the active Part (or `index=` / `name=`): `axis=x\|y\|z` (default x), `about=world\|part` (default world) |
| `part_mirror_apply` | Make a Mirror Copy real geometry (its own mesh, no longer following) |
| `part_mirror_follow follow=false\|true` | Pose a Mirror Copy apart from its Part (`false`), or Re-mirror it: back at the mirrored place, following again (`true`, default); `index=` / `name=` either of the pair |
| `part_list` | Linked Parts show `linked xN`, a Mirror Copy `mirror of <Part>` |
| `part_array count=8 rule=radial` | An array on the Part (`rule=radial\|linear\|grid\|spiral\|none`, `count=`, `axis=x\|y\|z`, `center=x,y,z`, `span=`, `radius=`, `offset=x,y,z`, `grid=x,y,z`, `spacing=x,y,z`, `turns=`, `rise=`); settings left out keep their values |
| `part_array_apply` | Make the copies linked Parts; `merge=true`: one mesh |
| `part_array_remove` | Take the array away |

```text
part_duplicate_linked offset=0,0,2; part_duplicate_linked offset=0,0,2; part_duplicate_linked offset=0,0,2
```

## See also

- [Parts](parts.md): the Parts list, merging and splitting
- [Moving, rotating and posing (Gizmo)](gizmo.md)
- [Exporting](exporting.md)
