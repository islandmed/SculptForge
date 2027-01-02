# Quick tour for experienced sculptors

![Two sculpted heads in SculptForge](images/shading.jpg)

> **In short:**
> - The twelve stops of the in-app tour: **Help > Quick tour**.
> - Each slide's **Show me** opens the panel it talks about.
> - Covers remeshing, dynamic topology, levels, Parts, posing, texturing and rendering.

You know how to sculpt; you just need to know where SculptForge keeps things. This chapter is the same twelve stops
as the in-app tour: **Help > Quick tour**, or **Quick tour** in the welcome. Each slide
there has a **Show me** button that opens the panel it talks about and flashes it, while the tour waits in a small
bar at the bottom of the view (**Back to the tour** brings it back). The bar stays above the panel Show me opens, so it is always in reach.

The pictures are SculptForge in its default look and layout. A teal ring on each picture marks the panel the slide is
about, and the dots under the text show where you are in the twelve. The slides change with a short fade, which is off
with **Edit > Preferences > Interface > Reduce motion**. On a phone the buttons are a finger tall and stack in full-width
rows.

The interface is also in Spanish, Traditional Chinese and Simplified Chinese: the welcome's **Language** row (or **Edit > Preferences > Interface > Language**) switches it at once.

## Where things are

![The command search finding Quad Remesh by the word "retopo"](images/quick-tour/01-where.jpg)

The menus along the top are sorted by task: **Sculpt** (brushes, strokes, alphas, symmetry), **Paint**, **Mesh**,
**View** and **Render**. The right tray holds the **Tool** palette: Parts, Geometry, Remesh, Masking, Cut, Bake and
more.

The shelves around the view hold the brush, its size and strength, and the brush, stroke, alpha and material tiles.
**Benches**, the tabs under the menu bar (<kbd>Ctrl</kbd>+<kbd>1</kbd> to <kbd>Ctrl</kbd>+<kbd>5</kbd>), switch the trays
and shelves to a stage of your work: Sculpt, Paint, Pose, Topology or Render. Every tool stays in the menus and the search.
A right-click (or <kbd>Space</kbd>) in the view opens the **Quick Menu**. Every shelf, tray and the Library has a thin line
on its edge toward the model: click it to open or close the panel, drag it to resize (on a side the upper half is the shelf,
the lower half the tray). See [The interface](interface.md).

On a tablet or phone a tray opens as a sheet along the bottom, and a long-press on a control offers to put it on a shelf.

Lost? Press <kbd>F3</kbd> and type what you are after in your own words. The search knows the usual sculpting
words too, and says which one it matched:

| Type | Finds |
|---|---|
| `remesh`, `voxel`, `block out` | **Voxel Remesh** |
| `retopo`, `retopology`, `quads` | **Quad Remesh** |
| `subdivide`, `multires`, `levels` | **Add Level**, **Lower Level**, **Higher Level** |
| `groups` | **Face Groups** |
| `clip`, `trim`, `slice` | **Tool > Cut** |
| `folders`, `objects` | **Tool > Parts** |
| `insert`, `kitbash` | **Append** (a mesh as a new Part) |
| `vertex color` | **Vertex Paint** |
| `armature` | **Forge Spheres** |

## Voxel and Quad Remesh

![Tool > Remesh open in the right tray](images/quick-tour/02-voxel.jpg)

**Voxel Remesh** is the fast one for blocking out. Pull shapes far out or merge pieces, then rebuild one even surface: open
**Tool > Remesh** in the right tray, set **Resolution** and click **Voxel Remesh**. A higher resolution keeps more
detail. The mask and vertex paint carry over, so you can keep going. See [Geometry](geometry.md#voxel-remesh).

**Quad Remesh** (**Tool > Remesh**) rebuilds a sculpt as clean quads whose edge loops follow the forms, and keeps its UV map.
Set **Target Quads** and leave **Keep Original** on. Add levels to the result, then **Project Detail** (**Tool > Parts**)
brings the detail back. Draw **Quad Remesh Guides** to steer the loops. See [Quad retopology](retopology.md).

## Dynamic topology

![Sculpt > Draw & Tablet with the Dynamic topology controls](images/quick-tour/03-dynamic.jpg)

Dynamic topology adds detail where you sculpt. Turn on **Dynamic** on the top shelf and the brush adds triangles where
it needs them and removes them where it doesn't; **Detail** sets how small they get. Pull horns, ears or fingers out
of a ball without remeshing.

It keeps a painted Part's texture. **Wire** (<kbd>Shift</kbd>+<kbd>F</kbd>) shows the new triangles. See [Dynamic topology](dynamic-topology.md).

## Levels, Parts and Face Groups

![Tool > Geometry with the subdivision levels](images/quick-tour/05-levels.jpg)

<kbd>Ctrl</kbd>+<kbd>D</kbd> divides and keeps the lower levels: <kbd>Shift</kbd>+<kbd>D</kbd> steps down,
<kbd>D</kbd> steps up, and you can sculpt at any level (**Tool > Geometry**). **Freeze Levels** lets you remesh the base of a
Part with levels and keep the sculpted detail. A scene holds several [Parts](parts.md) (**Tool > Parts**);
<kbd>Alt</kbd>+click one in the view to work on it, and drag its row to reorder.

[Face Groups](face-groups.md) split a Part into coloured regions to hide, isolate or mask (**Tool > Face Groups**), and the
**Face Group** brush paints them straight onto the model. See [Subdivision levels](subdivision-levels.md).

## Masking

![Tool > Masking with By cavity and By face group](images/quick-tour/06-masking.jpg)

Hold <kbd>Ctrl</kbd> and paint to mask, <kbd>Ctrl</kbd>+<kbd>Alt</kbd> to unmask. **Tool > Masking** inverts, blurs
and grows the mask, and builds one **By cavity**, **By face group** or along the border. **Polyline Mask** takes <kbd>Ctrl</kbd>+clicks round a polygon.

Press <kbd>G</kbd> for the stroke popup: its **Shapes** row picks **Mask Pen**, **Lasso Mask**, **Rectangle Mask** or **Circle Mask**
for the next <kbd>Ctrl</kbd> stroke. **Auto-masking** (**Sculpt > Brush**) keeps a brush to the surface you want. See [Masking](masking.md).

## Cut, Clip and Fill Holes

![Tool > Cut with its shapes and modes](images/quick-tour/07-cut.jpg)

Pick a shape in **Tool > Cut** and draw it with <kbd>Ctrl</kbd>+<kbd>Shift</kbd>: a line, lasso, rectangle, circle or polyline
goes straight through the whole Part, and a closed Part stays closed. Cut it away, cut in, add, split along it, or **Clip**: press
everything outside the shape flat onto its outline.

**Fill Holes** (**Tool > Geometry**) caps every open boundary. See [Cut](cut.md) and [Fill
Holes](geometry.md#fill-holes).

## Brushes, alphas and the Library

![The Library on the starter meshes](images/quick-tour/08-library.jpg)

<kbd>B</kbd> opens the brush picker; type the first letters of a name to pick one. Its **Insert** group (or typing
`kitbash`) drops shapes and kitbash sets on the model: drag on the surface. The **Alpha** tile picks the stamp shape. The **Library** (<kbd>,</kbd>) holds starter meshes, brushes, alphas, Lit Spheres and snapshots. **Brush along curve**
(**Tool > Tube**) sculpts with any brush along a curve drawn on the model.

A pack (`.sfpack`) brings brushes, alphas and Lit Spheres in one file; **File > Install Pack** shows what is inside
before anything is installed. See [Sculpting and brushes](sculpting.md) and [Packs and macros](packs-and-macros.md).

## Build with Parts

![Tool > Parts with its Append, Boolean and Array rows](images/quick-tour/10-parts.jpg)

**Tool > Parts > Append** adds primitives: boxes, gears, stairs, coils and more. The **Boolean** row combines Parts live, with
ready-made cutters (**Add cutter...**) and a **Blend** slider that rounds the seam. **Insert on the model** drags a shape or a
piece of a kitbash set (eyes, ears, bones, bolts) onto the surface, mirrored by Symmetry. **Array** repeats a Part as live copies in
a ring, row, grid or spiral. **Tool > Tube** draws a curve with a profile and bakes it to a mesh, and the Library has
**Mannequins** to start a figure from. See [Parts](parts.md), [Tube](tube.md) and [Mannequins](mannequins.md).

## Pose and reshape

![The Pose Bench with a mannequin](images/quick-tour/11-pose.jpg)

A rigged USD character opens with its skeleton: tick **Pose joints** under the Parts list, click a joint and turn it with the
gizmo's rings; X symmetry turns the other side too. **Mannequins** are posable figures with no rig to set up. **Tool > Morph**
stores a shape and blends back to it with a slider. The **Pose Bench** puts the gizmo, masks, Reshape and Morph in one place.
See [Gizmo](gizmo.md) and [Mannequins](mannequins.md).

## Baking and texturing

![Tool > Bake with its maps](images/quick-tour/09-bake.jpg)

**Tool > Bake** makes normal, displacement, ambient occlusion, cavity and colour maps from your sculpt onto a
low-poly Part with UVs, in the background. <kbd>P</kbd> picks the Paint brush for vertex paint; **New Texture** on
the top shelf paints into a texture instead (Auto UV runs first), with paint layers and material channels. Textures go up to 16K where your graphics card carries it, and **Apply Displacement Map** (**Tool > Reshape**) pushes a Part out by a height map read through its UVs. See
[Baking](baking.md), [Texture painting](texture-painting.md) and [Material painting](pbr-painting.md).

## Render and share

![The Render Bench with the materials and lights](images/quick-tour/12-render.jpg)

**Render > Materials > This Part** makes a Part glass, water or diamond that bends the scene behind it, and **Still Render**
(**Render > Materials**) builds a clean still from many frames, with soft environment shadows and optional depth of field: it
shows its progress, **Stop** ends it, and it saves PNG or EXR. The **Render Bench** gathers materials, up to four lights, the
background, HDRIs of your own and the turntable. **File > Render with...** makes a hero still or a turntable with Eevee
when Blender is installed ([Render with your renderer](render-bridge.md)). **File > Export** writes OBJ, FBX,
glTF, USD and more; bridges send a model to Blender, 3ds Max, Maya or Unreal and back; **File > Export Forge Notes...** writes
one page a client marks up in any browser. See [Render and materials](pbr-painting.md#still-render), [Exporting](exporting.md) and
[Forge Notes](forge-notes.md).

## SculptForge stays free

Everything in this tour is free, and stays free. If SculptForge helps your work, a membership keeps it moving: members
get early builds (the next version before everyone else; from SculptForge 2027, each release about two weeks early), vote on what we build next and ask for the brushes and alphas they want.

See [sculptforge.app/support.html](https://sculptforge.app/support.html). **Maybe later** on the tour's last slide
closes it, and it doesn't come back by itself.

## Keys

**Edit > Preferences > Input > Style** picks the keys: **SculptForge** (the default), **Classic sculpting keys**,
Blender or Maya. Picking the Classic sculpting keys offers this tour once. See
[Keyboard and mouse](shortcuts.md).

> **Classic layout:** Preferences is not under **Edit** there but its own **Preferences** palette in the palette
> bar (**Edit > Preferences...** opens it too). In both layouts <kbd>Ctrl</kbd>+<kbd>,</kbd> (<kbd>Cmd</kbd>+<kbd>,</kbd>
> on macOS) or <kbd>F3</kbd> > **Preferences** opens it.

## See also

- [Your first sculpt in 10 minutes](first-sculpt.md)
- [The interface](interface.md)
- [Glossary](glossary.md)
