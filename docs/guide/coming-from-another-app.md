# Coming from another sculpting app

![The SculptForge window in the Classic layout](images/learn/coming-classic.jpg)

> **In short:**
> - One click sets the **Classic sculpting keys** and the **Classic layout** together.
> - Most keys and gestures you already know work as they do there; a short list differs.
> - <kbd>F3</kbd> finds any task by what it does, in your own words.

You can already sculpt. This page is about moving house: how to make SculptForge feel familiar on the first day, where
the everyday tasks live, and what is different. It uses SculptForge's own names throughout; when you can't find a
feature by its old name, describe what it does in the command search (<kbd>F3</kbd>), which knows the usual words.

## Set it up your way

**Keys and layout together.** The welcome (**Help > Getting started**) has a **Coming from** row: pick **Classic
sculpting keys** and you get the Classic keys and the Classic layout (the alphabetical palette bar). The first start's small bar
offers just the keys, in one tap, after **I've sculpted before**. **Help > Getting started**
shows it again whenever you want to change your mind.

**Or one at a time**, in **Edit > Preferences**:

| You want | Set |
|---|---|
| The keys | **Input > Style**: **SculptForge**, **Classic sculpting keys**, Blender or Maya |
| The screen layout | **Interface > Look > Layout**: **SculptForge** (menus by task) or **Classic** (palette bar) |
| The colours | **Interface > Look**: Neutral, Forge Terminal and others; independent of the layout |
| Your own keys | **Hotkeys**: click an action, press the key you want |

> **Classic layout:** Preferences is not under **Edit** there but its own **Preferences** palette in the palette
> bar (**Edit > Preferences...** opens it too). In both layouts <kbd>Ctrl</kbd>+<kbd>,</kbd> (<kbd>Cmd</kbd>+<kbd>,</kbd>
> on macOS) or <kbd>F3</kbd> > **Preferences** opens it.

You can mix freely: the Classic keys with the SculptForge layout, or the other way round. Nothing in your models,
brushes or projects depends on the setup, and switching never loses work. See [Keyboard and mouse](shortcuts.md) and
[The interface](interface.md#looks-and-layouts).

## What works the way you expect

With the Classic sculpting keys the sculpting gestures are the ones you know:

- <kbd>Alt</kbd> inverts the brush for a stroke (dig instead of build).
- <kbd>Shift</kbd> smooths with any brush; <kbd>Shift</kbd> after the stroke has started draws a straight line.
- <kbd>Ctrl</kbd> paints a mask, <kbd>Ctrl</kbd>+<kbd>Alt</kbd> erases it, <kbd>Ctrl</kbd>+drag on the background draws
  a mask rectangle, a <kbd>Ctrl</kbd> click on the background inverts it. See [Masking](masking.md).
- <kbd>Ctrl</kbd>+<kbd>Shift</kbd> are the visibility gestures: isolate, hide and show by Face group. See
  [Face Groups and visibility](face-groups.md).
- <kbd>B</kbd> opens the brush picker and the letters you type after it choose a brush; <kbd>S</kbd>, <kbd>U</kbd>,
  <kbd>I</kbd> and <kbd>O</kbd> open Size, Intensity, Colour intensity and Falloff at the cursor.
- <kbd>Ctrl</kbd>+<kbd>D</kbd> adds a subdivision level, <kbd>D</kbd> and <kbd>Shift</kbd>+<kbd>D</kbd> step up and down
  the levels you made.
- Drag on the background to rotate, <kbd>Alt</kbd>-drag to pan, <kbd>Alt</kbd>-drag then let go of <kbd>Alt</kbd> to zoom.

## Where the everyday tasks live

In the SculptForge layout the **Tool** palette is under **Mesh** and the right tray holds the panels; in the Classic
layout the same panels sit in the palette bar. <kbd>F3</kbd> finds each one by name or by what it does, in both.

| Task | Where in SculptForge | Words that find it with <kbd>F3</kbd> |
|---|---|---|
| Even out a stretched or merged surface | **Tool > Remesh > Voxel Remesh** (<kbd>Shift</kbd>+<kbd>R</kbd> remeshes at once) | remesh, voxel, block out |
| Add triangles as you sculpt | **Dynamic** on the top shelf | dynamic topology, adaptive detail |
| Clean quads for animation | **Tool > Remesh > Quad Remesh** | retopo, quads |
| More detail, keep the lower shape | **Tool > Geometry > Add Level** (<kbd>Ctrl</kbd>+<kbd>D</kbd>) | subdivide, levels, multires |
| Several objects in one scene | **Tool > Parts** | folders, objects |
| Regions to hide, isolate or mask | **Tool > Face Groups** | groups |
| Protect an area while you sculpt | **Tool > Masking** (<kbd>Ctrl</kbd> paints a mask) | mask |
| Slice or trim a shape | **Tool > Cut** | clip, trim, slice |
| Close a hole | **Tool > Geometry > Fill Holes** | fill holes, cap, watertight |
| Move, rotate, scale a part | The Gizmo, see [Gizmo](gizmo.md) | gizmo, manipulator, transform handle |
| Paint colour on the model | **Paint** menu (**Vertex Paint**); <kbd>P</kbd> picks the Paint brush | vertex color, colour |
| Paint into a texture | **New Texture** on the top shelf | texture |
| Look of the model (shading) | The **Material** tile on the left shelf (Lit Spheres) | lit sphere, shader, sphere material |
| Brushes, alphas, starter meshes | The **Library** (<kbd>,</kbd>), the **Alpha** tile, **File > Install Pack** | library, assets, alpha |
| Bake maps for a low-poly | **Tool > Bake** | bake, normal map |
| Save and reopen the scene | **File > Save** (`.sfproj`) | save |

The [Quick tour](quick-tour.md) walks through the same places, one stop at a time, and the
[Glossary](glossary.md) lists SculptForge's own terms.

## What is different

A few keys and ideas work differently even with the Classic sculpting keys:

- **Always editing.** There is no separate canvas to drop the model onto first; the model is always live in the view.
- **Gizmo instead of a move, scale and rotate line.** One tool does all three; see [Gizmo](gizmo.md).
- **Parts list.** <kbd>N</kbd> is Quick Remesh, not a list; the Parts are in **Tool > Parts**.
- **Perspective.** <kbd>P</kbd> is the Paint brush; <kbd>Numpad 5</kbd> switches the view to orthographic.
- **Pop-ups.** <kbd>F1</kbd> opens the Controls window and <kbd>F3</kbd> the command search; <kbd>B</kbd>,
  <kbd>M</kbd> and the left-shelf tiles pop up brushes, strokes, alphas and materials.

The full list, with every key, is [Classic sculpting keys that work differently](shortcuts.md#classic-sculpting-keys-that-work-differently).

## Bringing your work along

- **Models** open from **File > Open...** or by dropping the file on the window; OBJ and common game and film formats
  work. See [Projects](projects.md#open-a-project-or-model) and [Exporting](exporting.md).
- **Brushes and alphas** come as packs or single files into the **Library**; see
  [Packs and macros](packs-and-macros.md) and [Brush packs](brush-packs.md). Your own brush settings are rebuilt in
  [Brush Lab](brush-lab.md), or in the stroke and alpha controls of **Sculpt**.
- **Other 3D programs**: the Blender and Maya bridges send a model across and back; see [Blender](blender.md) and
  [Maya](maya.md).

## Next

New to this version of the program, not to sculpting? Do [lesson 2: block out, then
remesh](learn-2-block-out-remesh.md): it covers the topology tools, which are where SculptForge differs most.

## See also

- [Learn SculptForge: a lesson series](learn.md)
- [Quick tour for experienced sculptors](quick-tour.md)
- [Keyboard and mouse](shortcuts.md)
- [Your first sculpt in 10 minutes](first-sculpt.md)
