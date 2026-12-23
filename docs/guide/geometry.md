# Subdivide, remesh, decimate and LODs

![A head after Voxel Remesh](images/quick-tour/02-voxel.jpg)

> **In short:**
> - Subdivide, remesh, decimate, make symmetric and build LODs for the active Part.
> - Everything except the LOD preview is undoable with <kbd>Ctrl</kbd>+<kbd>Z</kbd>.
> - Find the tools in **Tool > Geometry**, grouped by what you do.

These tools change the topology of the active Part: add resolution for detail, rebuild an even surface,
reduce the triangle count, make it symmetric, or make a chain of levels of detail for a game engine. This
chapter explains what each one does to your mesh and its attributes, and when to use it.

All of them work on the **active Part** and, except the LOD preview, are undoable with
<kbd>Ctrl</kbd>+<kbd>Z</kbd>.

In **Tool > Geometry** they are grouped by what you do: **Levels** (see [Subdivision levels](subdivision-levels.md)),
**Symmetry** (Make Symmetric, Mirror), **Edges**, **Micro Detail**, **Resolution** (Decimate, Quad Remesh,
Subdivide) and **Cleanup** (Fill Holes).

## At a glance

| Tool | Where | Triangles | Quads | Keeps sculpt layers | Keeps mask and vertex paint | Keeps face groups, hidden faces, UVs |
|---|---|---|---|---|---|---|
| Add Level | **Tool > Geometry > Add Level**, <kbd>Ctrl</kbd>+<kbd>D</kbd> | x4 per level, lower levels kept | Each quad becomes four (Catmull-Clark) | Yes | Yes (interpolated) | Yes |
| Subdivide | **Tool > Geometry > Subdivide** | x4 per level | Each quad becomes four | Yes | Yes (interpolated) | Yes |
| Voxel Remesh | **Tool > Remesh > Voxel Remesh** | Set by resolution | All quads (new ones) | Baked in | Yes (transferred) | No (reset); a texture is kept on new UVs with Keep Texture |
| Quad Remesh | **Tool > Remesh > Quad Remesh** | Set by Target Quads | All quads, with edge loops | Baked in | Yes (transferred) | Face Groups with Follow Face Groups; no hidden faces; a texture is kept on new UVs with Keep Texture |
| Decimate | **Tool > Geometry > Decimate** | Reduced | No, all triangles | Yes | Yes | Yes |
| Make Symmetric | **Tool > Geometry > Symmetry** | Twice the kept side | Yes | Yes | Yes (mirrored) | Yes (mirrored) |
| LOD chain | **Tool > Export** | One level per ratio step | LOD0 keeps them; lower levels are triangles | Yes, on every level | Yes | Yes |

## Quads and triangles

SculptForge sculpts on triangles, but it remembers which pairs of triangles were one quad. A model you open from the
Bridge, Blender or Maya (OBJ, FBX, PLY, USD) keeps its quads: **Wire** draws them as quads, without the diagonal, and
OBJ, FBX, PLY, USD and Bridge exports write them back as quads, corner for corner.

Polygons with more than four sides are split into triangles. The new **Plane** and **Cube** are made of quads, and so
is the result of a voxel remesh.

Sculpting, masking, vertex paint, sculpt layers, undo, Parts and project files all keep the quads. Subdivide
turns every quad into four quads. Two things turn quads into triangles:

- **Decimate** (and the lower levels of a LOD chain) collapses edges, so its result is all triangles.
- When the two halves of a quad end up in different face groups, or one half is deleted, they show and export as
  two triangles.

glTF (`.glb`) and STL only hold triangles, so those exports always write triangles.

## Subdivide

For sculpting at several resolutions use **Add Level** (<kbd>Ctrl</kbd>+<kbd>D</kbd>), which keeps the lower levels to
step back to: see [Subdivision levels](subdivision-levels.md). **Subdivide (removes levels)** is the one-way
version; on a Part with levels it asks before removing them.

**Tool > Geometry > Subdivide** smooths the mesh with Loop subdivision. Each level
multiplies the triangle count by four and rounds off the shape slightly.

- Sculpt layers are subdivided with the mesh, so blend shapes keep working.
- Mask, vertex paint and UVs are interpolated; face groups and hidden faces carry over.
- Each quad becomes four quads; triangles become four triangles.
- SculptForge refuses to subdivide past 50 million triangles.

> **Note:** Subdivide replaces the mesh with a denser one and drops any [subdivision levels](subdivision-levels.md):
> it subdivides the level you are on, which becomes the new base, and the status line says so (undo brings the
> levels back). Voxel Remesh, Decimate and Quad Remesh do the same. To add triangles only where you sculpt, use
> [Dynamic topology](dynamic-topology.md).

> **Tip:** The bar along the top shows the triangle count of the whole scene. A few million triangles sculpt
> smoothly on a recent GPU; go up a level only when you need finer detail.

## Voxel remesh

**Tool > Remesh > Voxel Remesh** rebuilds the active Part as an even surface. An open Part is sealed where its gaps are under about a voxel; wider gaps stay open, so run **Tool > Geometry > Fill Holes** first (or **Solidify** under **Tool > Parts** for a flat, single-sided shell).
Use it to:

- fuse overlapping pieces into one surface (append a sphere, overlap it, merge, remesh);
- even out stretched triangles after heavy Move or Tendril work;
- clean up scans, splat conversions and AI-generated models before sculpting.

The **Resolution** slider next to the button sets how many voxels span the longest side of the model (4 to 4096, as
the `remesh` command; default 200). Higher keeps more detail and makes more triangles, about four times as many for
each doubling.

The slider's first stretch is 4 to 31 (the coarse starts), most of the rest covers 32 to 512, the everyday range, and the
end goes up to 2048 and then 4096. Four buttons under it jump to **Coarse** (16), **Medium** (200), **Fine** (512) and
**Very fine** (1024). Drag the slider, or **Ctrl+click** or **double-click** it to type an exact number. **Medium** goes back to the default, 200.

The line under the buttons estimates the result, *About 1.6M triangles*, from the Part's surface area (fine detail smaller
than a voxel counts there, so a dense scan comes out somewhat lower). Above 512 it adds the memory the remesh needs: orange
when that is more than is free now (it may use swap and be slow), red when the computer can't hold it. Past 512 a remesh asks
once before it starts, runs in the background with a progress percentage, and **Cancel** (Tool > Remesh) stops it with the
Part unchanged.

**Coarse starts.** Resolution 4 to 16 gives a closed mesh of about 100 (at 4) to 2,000 (at 16) triangles on a sphere, a good block-out to
sculpt from. A part thinner than a voxel is kept as a thin sliver when it can be, otherwise the status line says it was lost:
raise the Resolution for thin parts.

Creases and hard edges a little wider than the voxels (wrinkles, eyelid and lip lines) keep a clean, even line. A
crease narrower than about two voxels can't be held at that Resolution: when a remesh loses a good share of such
creases, the status line starts *Resolution 384 keeps fine creases (about 1.1M triangles)*. Undo, set that
Resolution and remesh again to keep them. The hint only appears when that Resolution fits in the free memory, once per
Part and Resolution in a session, and not when you have already raised the Resolution above the default.

The voxels sit on a fixed grid in the Part's own space, the same for the same Resolution, so remeshing again
without changing anything gives the same wireframe and the same creases instead of slowly smoothing them; after a
stroke, only the area it touched is rebuilt. (Detail finer than a voxel is still
rounded to the grid: raise the Resolution for finer work.) The voxel size is rounded to a fixed step, so a
Resolution can give voxels up to 1% finer or coarser than the slider says.

512 is safe on an 8 GB computer: a 28M-triangle scan remeshes at 512 in about 8 s (14 s on 4 cores) into about
760,000 triangles; a round 2M-triangle sculpt, which fills its box, in about 3 s (5 s on 4 cores) into about 2.5
million triangles, with about 2 GB of memory at its peak.

Above 512 only the voxels near the surface are stored, so memory grows with the surface, not the volume: a sculpted
head remeshes at 1024 into about 5.6 million triangles in about 3 s (5 s on 4 cores; 0.8 GB at its peak) and at
2048 into about 22 million in about 9 s (21 s on 4 cores; 3 GB). At 4096 the same head would be about 90 million
triangles and needs over 16 GB, so on most computers it says so instead of starting. Above 512:

- the estimate line also shows the memory the remesh needs, in red when that is more than is free now;
- the first remesh asks once, with the estimate (**Remesh** or **Cancel**); it asks again after the Resolution has
  been back at 512 or less;
- a remesh that won't fit in the free memory doesn't start: the status line says how much it needs and how much is
  free. Lower the Resolution or close other apps;
- it runs in the background with a progress bar that moves through every stage; **Cancel** stops it at once (within a
  blink even on a 5M-triangle sculpt) and the Part stays as it was.

Sculpting tens of millions of triangles needs a fast computer: **Decimate** or a lower Resolution makes the result
lighter.

![Wireframe of a model before and after a voxel remesh](images/remesh.jpg)

What happens to your data:

- Sculpt layers are baked into the surface: the result has no layers.
- Mask is transferred from the nearest original vertex. Vertex paint too, unless the result has more triangles than
  the Part had: then it takes the colour at the closest point of the original surface, blended across its triangle,
  so a paint edge stays smooth. Paint lives on the vertices, so a result with fewer vertices than the Part had
  softens paint finer than that (the status line says so): raise the Resolution to keep it, or paint into a
  [texture](texture-painting.md#uvs-and-geometry), which Keep Texture carries.
- The Part's materials are not touched: the Lit Sphere is the scene's (**Material** shelf tile), and a Part's PBR
  material channels travel with its texture (Keep Texture, below).
- Hidden faces and UVs are reset (everything becomes visible). Hidden parts are remeshed too.
- Face groups are reset to one group unless **Keep Face Groups** (under the button, off by default) is on: then each
  new polygon takes the group of the original surface nearest its centre, so the groups come through with hard borders
  (stepped at the voxel size, as the surface itself is) and no stray polygons along them. Quad Remesh's **Follow Face
  Groups** does the same for quads. Command: `remesh keep_groups=true`.
- A painted texture is kept with **Keep Texture** (on by default, shown next to the button when the Part has a
  texture): the result gets Auto UVs and the texture is projected onto it, every layer included, in the same undo
  step. This runs in the background (Auto UV of a few hundred thousand triangles takes several seconds) with a
  progress bar and **Cancel**. Off: the texture is dropped. See [Texture painting](texture-painting.md#uvs-and-geometry).
- Separate pieces that don't touch stay separate pieces; overlapping ones are merged.
- **Keep Thin Parts** (off by default): a part thinner than about a voxel (a needle, the tip of a horn or a finger, the
  edge of a blade) is thickened to about a voxel across instead of breaking into specks or ending short of its tip. A
  part already thicker than that comes out exactly as without it, and so does a smooth surface. The thickened part is
  a little fatter than the original, by up to half a voxel all round: raise the **Resolution** to get its real
  thickness back. Very thin tips can come out rough or with small faults;
  **Find Problems > Check** lists them. A hair-thin spike, under about half a voxel
  across, can still be lost; a higher **Resolution** (smaller voxels) keeps it. On a Part that was remeshed before,
  only what you pulled out since then is kept: not a part made thinner by smoothing, nor one grown with **Dynamic** on. Off: thin tips can vanish at low Resolutions. Command: `remesh keep_thin=true`.
- The new surface is made of even quads (the original's quads are rebuilt, not kept).
- **Keep Masked** (off by default): masked areas stay exactly where they are, detail included, and only the rest
  is remeshed, right up to the mask's edge. The new surface is joined to the masked area along the mask's edge by a
  narrow strip of triangles, so the model stays closed. On a sparse mesh the masked triangles along the edge are
  split (their surface stays exactly where it was) down to the new polygons' size, and with a finely detailed mask
  at a low Resolution the new surface's edge is split down to the mask's spacing, so the strip is even either way,
  with no fans of long triangles. A triangle counts as masked when all three of its corners are at least half masked.
  A ragged mask edge is tidied by itself (#67): where it touches itself the corner triangles are remeshed, masked
  spots smaller than the new polygons are remeshed with the rest, and narrow gaps between masked areas are kept;
  the status line says when it did. If it still can't be joined, the status line says what to change (blur or grow
  the mask, or unmask where two parts overlap) and nothing changes. Command: `remesh keep_masked=true`.

To remesh several Parts into one, first combine them with **Merge visible...** or **Merge down...** in
[Parts](parts.md#merge-parts).

### Quick Remesh

Remesh as you sculpt, without going to the palette (#121). On by default in the SculptForge layout; in the Classic layout tick
**Tool > Remesh > Quick Remesh** first (the checkbox switches it either way). It is a Voxel Remesh at the palette's Resolution, so an open Part is sealed only where its gaps are under about a voxel; run **Fill Holes** first for wider ones. Then:

- press <kbd>Shift</kbd>+<kbd>R</kbd>, or
- hold <kbd>N</kbd> and click or drag on the background (anywhere off the model).

Either one remeshes the active Part at the **Resolution** above, with **Keep Masked**, **Keep Face Groups**, **Keep Thin Parts** and
**Keep Texture** as set there. It runs in the background with the same progress bar and **Cancel**, so you can keep sculpting; the status bar
says when it's done and how many triangles the Part has now.

Each remesh is one undo step. If you sculpt or undo while it runs, it doesn't throw that work away: it remeshes the
Part again as it is now.

Both keys change in **Edit > Preferences > Hotkeys** (*Quick Remesh* and *Quick Remesh (hold and drag)*). Neither
<kbd>Shift</kbd>+<kbd>R</kbd> nor <kbd>N</kbd> is used by any key style, and holding <kbd>N</kbd> changes no other
drag on the background: without it, a drag there turns, pans or zooms the view, or draws the mask and hide shapes,
exactly as your key style says. With Quick Remesh off, the keys only tell you where to turn it on. The right-click
[Quick Menu](sculpting.md#the-quick-menu) has a **Quick Remesh** button too, beside **Quad Remesh** and **Remove Hidden**.

### Refresh the topology under the brush

The same key, on the model: hold <kbd>N</kbd> and drag over the stretched part of the surface (the long triangles a
Move or Tendril pull leaves) and only that part is remeshed, as you drag, with no dialog and no remesh of the whole
Part. Edges longer than one and a half times the surface's own edge length (the detail around the brush, or the
Part's where everything near is stretched) are split, the new points following the surface's curve as dynamic topology
splits do; the points that were there don't move and nothing finer is coarsened, so detail next to the stretched area
stays as it is. The refresh follows wherever the pull stretched: a big Move brush stretches a wide area, so a drag some
way from the tendril itself can still split a few triangles there. With [dynamic topology](performance.md#dynamic-topology)
on, the refresh aims for its edge length instead (what the brush would make). Masked and hidden parts, face group borders, open borders and symmetry are respected exactly as dynamic
topology respects them. Each drag is one undo step; the status bar says how many triangles the Part has now. A Part
with subdivision levels can't be refreshed (the status bar says so; <kbd>N</kbd> on the background remeshes it whole).

**Tendril** does a light version of this by itself while you pull with Dynamic off: once the pull stretches the triangles
under its tip, the trail behind it is refined to an even mesh as you drag (only where it stretched), so a long pull doesn't fold
into its own pinch. A short tug changes no triangles.

**Remesh after each stroke** (off by default) does it for you: when you lift the pen after a stroke that stretched the
surface (edges pulled to more than 1.6 times their length, as a long Move or Tendril pull does), the active Part is
remeshed in the background. Strokes that don't stretch anything, and masking or painting, never remesh.

Sculpting never waits for it. A Part with a painted texture keeps it (**Keep Texture** carries it to the new surface in
the background, as the button does). A Part with subdivision levels asks first, in the same dialog as the Remesh button
(**Freeze Levels and Proceed**, and Undo brings the levels back); **Cancel** leaves the Part alone and the status bar
says why, once. A Part with sculpt layers is skipped, since a remesh would bake them into the shape; use the button or
<kbd>Shift</kbd>+<kbd>R</kbd> there.

## Quad Remesh

**Tool > Remesh > Quad Remesh** is automatic quad retopology: it rebuilds the Part as
clean quads whose edge loops follow the forms, close to a target polygon count, with Follow Face Groups, Size Variation,
vertex paint density and symmetry. **Project Detail** (**Tool > Parts > Project**) brings the sculpted detail back onto
the new topology after you divide it. Both have their own chapter: [Quad retopology and detail
projection](retopology.md).

Tool > Geometry has a small **Quad Remesh is in Remesh** row with an **Open Remesh** button, so the options are
shown once, next to Voxel Remesh.

## Fill Holes

**Tool > Geometry > Fill Holes** caps every open boundary of the active Part, such as a hole, an open bottom or the
rim of an extracted shell. The new patch's triangles are sized like the ones around the hole, and the patch follows
the curve of the surface around it, so a hole in a sphere closes round, not flat. The rest of the Part is not changed.

The patches get a [face group](face-groups.md) of their own, so you can mask or hide them in one click. Fill Holes
makes an open scan or an extracted part watertight without a remesh. <kbd>Ctrl</kbd>+<kbd>Z</kbd> brings the holes
back.

## Decimate

**Tool > Geometry > Decimate** reduces the triangle count while keeping the shape, using quadric edge collapse. The **Keep** slider next to the button sets the fraction
of triangles to keep (0.05 to 0.95, default 0.50).

Decimation keeps open borders in place, and because it only removes vertices, every remaining vertex keeps its
exact sculpt layer offsets, mask and vertex paint. Face Groups, hidden flags and UVs survive on the remaining
triangles. The result is all triangles: quads are not kept.

With **Keep Masked** (under the button, off by default) masked vertices are never removed, so masked areas keep
their triangles exactly and only the rest is decimated (`decimate keep_masked=true`).

Use it to make a lighter version of a finished sculpt for export, 3D printing or a review, or to bring a dense
scan down to something you can work with.

> **Tip:** Decimate a duplicate Part (**Tool > Parts > Duplicate**) when you want to keep the full-resolution
> sculpt in the same project.

## Make Symmetric

**Make Symmetric**, in **Tool > Geometry > Symmetry**, makes a model symmetric: it keeps one half (by default the half on the
+ side of the chosen axis; +X is the model's left, your right when you look at its face), mirrors it onto the
other side and welds the two halves along the middle into one watertight mesh. Use it after sculpting one side
without symmetry, to finish a half model, or to repair a model whose sides have drifted apart.

![A head with a scar and a brow ridge on one side, then the same head after Make Symmetric X](images/mirror-weld.jpg)

- Pick the axis with **X**, **Y** and **Z** beside the button (X is on by default). With several on, they apply
  one after the other.
- Pick the direction with **+ to -** (the + side is copied onto the - side, as before), **- to +**, or
  **Last stroke**, which keeps the side you sculpted last (until you have sculpted the Part it uses +), or
  **Both sides (average)**, which keeps neither: each point moves halfway to the spot where the other side mirrors it,
  and the blend is copied across (the two sides may have different topology). The choice is kept for the session.
  With several axes on, it applies to each.
- The mirror plane goes through the world's origin, the same plane symmetry uses. Polygons that cross it are cut
  on it, so the seam is clean wherever the model sits. Points on an open edge within 0.1% of the model's size
  from the plane are welded onto it, which closes a half model whose seam isn't exactly at 0.
- Face Groups, vertex paint, the mask, UVs, quads and sculpt layers are kept; the mirrored side takes the kept side's.
  Subdivision levels are removed (undo restores them), as with the other tools on this page.
- Scripts and MCP: `mirror_and_weld side=negative`, or `sides=+-` with `axis=xz` for a side per axis.

## Mirror

**Tool > Geometry > Symmetry > Mirror** flips the Part across the plane through the origin on the chosen axes, with its
surface still facing outward. Face Groups, vertex paint, UVs and layers come along; subdivision levels are removed
(undo restores them). `mirror pivot=center` flips it in place about its own centre instead.

Beside the axes, **This Part** (the default) flips only the active Part and **Visible Parts** flips every shown Part about
the same plane, so a head's Eyes turn with it and stay in their sockets (one undo step puts them all back). When the
Part has linked copies, shares a folder with another Part, or has another Part inside it, a hint under the choice says
so. Linked copies flip with their mesh and keep their place in the scene; a hidden Part stays put. Scripts use
`mirror parts=active` (the default), `visible` or `all`.

## Merge by Distance

**Tool > Geometry > Merge by Distance** merges the points of the active Part that are closer together than the
**Distance** slider into one. Use it on an import whose triangles don't share their points (an STL, or a model
another program split at its seams): until they are merged, every triangle is loose and a brush tears the surface
apart.

- The line under the slider counts the points that will merge, and those points show on the model in orange while
  the section is open. On meshes with more than 1.5 million points the count updates when you let go of the slider.
- **0** merges only points exactly on top of each other. The slider goes up to 2% of the Part's size; scripts can use
  any distance.
- Points are taken in order: each one within the distance of a point kept before it merges into the nearest of them
  and takes its position, mask, vertex paint and sculpt layer offsets. Triangles that collapse (two corners on one
  point) are removed, and so are points no triangle uses.
- One undo step. Subdivision levels are removed (undo restores them).

## Find Problems

**Tool > Geometry > Find Problems** looks for what makes a mesh hard to sculpt, remesh, 3D print or export. **Check**
counts the problems; it changes nothing. Each problem found gets a row with its count and a **Fix** button that
changes only what that row names, as one undo step.

| Row | What it is | What Fix does |
|---|---|---|
| **Non-manifold edges** | Edges shared by three or more triangles (a fin, a wall inside the mesh, two solids touching along an edge) | Pulls the edge apart; nothing is deleted. Solids that only touch come apart closed; a fin or wall comes loose, which leaves its edge open (a hole) |
| **Holes** | Open boundary loops | Caps each with a patch, as [Fill Holes](#fill-holes) does, after sewing what only looks like a hole: extra triangles standing on an edge (non-manifold edges: they are loosened first, nothing is deleted, so the holes beside them have a clean rim), a point on a neighbour's edge (a crack, the neighbour's triangle is split there), doubled points along an open seam (merged), and holes pinched together at a point (cut apart). A piece the caps close that turns out to be inside out is turned the right way out. The edge of a loose triangle or sheet isn't capped (the cap would only repeat it); the status line says how many holes stayed open and why |
| **Duplicate triangles** | Triangles on the same three points as another, either way round | Deletes the copies |
| **Degenerate triangles** | Triangles that use one point twice | Deletes them |
| **Zero-area triangles** | Three different points in one line (a sliver) | Collapses each one's shortest edge |
| **Flipped triangles** | Triangles wound against their neighbours, or a closed piece that is inside out | Turns them to match the rest of their piece, and closed pieces right way out (a piece inside another, such as a hollow's inner wall or an eye, keeps its way) |
| **Isolated points** | Points no triangle uses | Removes them |

**Fix all** fixes every row except **Holes**, in one undo step: a mesh can be open on purpose (a cloth panel, a
mask, a relief), so holes are only capped when you click their own **Fix**. One fix can cause another (collapsing a
sliver can leave a duplicate), so Fix all checks again and repeats until nothing but holes is left. After any fix
the list checks again, and whatever is still there is explained under the rows (**Not fixed:**), with why.

## LOD chains

A level-of-detail chain is a series of lighter copies of the model for game engines: LOD0 is the full sculpt, and
each level after it has a fixed fraction of the triangles of the one before.

1. Open **Tool > Export**.
2. Set **LODs** (2 to 6 levels, including LOD0) and **Reduction** (the triangle ratio from one level to the next,
   0.1 to 0.9, default 0.50).
3. Click **Generate LOD chain**.

![The Export sub-palette with a generated LOD chain](images/export.jpg)

A table lists each level with its triangle count and its budget as a percentage of LOD0. Click a level to preview
it on the canvas (wireframe turns on and sculpting pauses); click **Sculpt** in the table to go back to the
editable mesh. The next stroke, or a change to **LODs** or **Reduction**, clears the chain; click
**Generate LOD chain** again to rebuild it.

Blend shapes ([sculpt layers](layers.md)) are kept on every level, so morph targets work at every LOD.

To write the chain to disk:

- **LOD chain (GLB per level)** in the same sub-palette, or **File > Export LOD Chain...**, writes one GLB per level
  named `<name>_LOD0.glb`, `<name>_LOD1.glb` and so on.
- **Send to Unreal** and **Export FBX for Unreal...** pack the LODs into one FBX for Unreal's automatic LOD import.

See [Exporting](exporting.md) for these exports and their options.

> **Note:** The preview in **Tool > Export** is of the active Part. The exports themselves build a chain for
> every visible Part.

## Undo and safety

Subdivide, remesh, Quad Remesh, decimate, Make Symmetric, Mirror, Merge by Distance, every Find Problems fix and
Remove Hidden are single undo steps on the
active Part. They can use a lot of memory on dense meshes, and undo keeps a full copy of the previous mesh for
each of them. Before a big change on a heavy sculpt:

- **Snapshot** (**File > Save Snapshot**) keeps a timestamped copy of the scene without touching your project file; see
  [Projects](projects.md#snapshots).
- **Duplicate** the Part to keep the old version side by side.

## Scripting

| Command | Options |
|---|---|
| `subdivide` | `levels` 1-4 (default 1) |
| `remesh` | `resolution` 4-4096 voxels across the longest side (default 200; above 512 it stops with a message when it won't fit in the free memory); `keep_texture` (default true) |
| `decimate` | `ratio` 0.01-1 of the triangles to keep (default 0.5), or `triangles` for an exact target |
| `qremesh` | `target` quads (default 5000), `adaptive`, `keep_groups`, `detect_edges`, `use_vertexpaint`, `symmetry`, `keep_original`, `keep_texture`; see [Quad retopology](retopology.md#scripting) |
| `close_holes` | `max_edges` closes only holes with at most that many boundary edges (default 0: all); `refine` (default true; false: as few triangles as possible); `new_group` (default true) |
| `mirror_and_weld` | `axis` x, y, z or several, e.g. `xz` (default x); `side` positive (default) or negative |
| `mirror` | `axis` (default x); `pivot` origin (default) or center |
| `weld_points` | `distance` in scene units (0: only exactly coincident points); `preview=true` only counts them |
| `mesh_check` | Lists the problems, e.g. `holes=2 flipped=14` |
| `mesh_fix` | `issue` non_manifold, holes, duplicate, degenerate, zero_area, flipped, isolated or all (all but holes) |
| `export_lods` | `path` (base name), `levels` 1-8 including LOD0 (default 4), `ratio` 0.1-0.9 (default 0.5) |

```sh
sculptforge-cli -c 'open path=scan.obj; remesh resolution=256; decimate triangles=200000; export_lods path=out/rock.glb levels=4 ratio=0.5'
```

## See also

- [Quad retopology and detail projection](retopology.md): Quad Remesh and Project Detail
- [Parts](parts.md): merge pieces before a remesh, duplicate before a decimate
- [Sculpt layers and blend shapes](layers.md)
- [Exporting](exporting.md): LOD chains, FBX for Unreal, Send to Unreal
- [Image and text to 3D](generate-3d.md): generated models are voxel-remeshed for sculpting
