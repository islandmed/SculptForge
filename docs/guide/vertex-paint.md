# Vertex Paint and materials

![Vertex Paint on a sculpt with the Paint menu open](images/vertex-paint.jpg)

> **In short:**
> - Vertex Paint stores a colour on every vertex: no UVs or textures needed.
> - Paint with the Paint brush, or turn on **Rgb** to paint while you sculpt.
> - Lit Sphere materials change how the model is shaded in the viewport.

Vertex Paint (experienced sculptors: Vertex Paint) stores a colour on every vertex of the mesh, so you can paint a sculpt
without UVs or textures. This chapter covers the Paint brush, painting while you sculpt, fills and cavity paint, picking colours,
paint layers with blend modes, and the Lit Sphere materials that change how the model is shaded in the viewport.

## How vertex paint works

- Colour is stored per vertex. The detail you can paint is limited by how dense the mesh is: on a light mesh,
  colour edges look soft. [Subdivide](geometry.md#subdivide) or [remesh](geometry.md#voxel-remesh) at a higher
  resolution before fine painting.
- Painting respects the [mask](masking.md) (masked areas keep their colour) and skips
  [hidden faces](face-groups.md).
- Symmetry works for painting as it does for sculpting.
- Vertex Paint is per Part and is saved in projects. It is exported as vertex colours to PLY, glTF/GLB, OBJ, USD
  (`displayColor`) and Bridge files. FBX export doesn't include it. [Paint layers](#paint-layers-in-exported-files) go to GLB, USD and PLY
  as colour attributes of their own, too.
- A mesh starts without vertex paint. The first paint stroke or fill adds it (white everywhere you haven't painted).

> **Texture painting:** to paint finer than the mesh, give the Part a texture and paint into it instead; the
> Paint brush, fills and paint layers work the same way. **Vertex Paint > Texture** bakes vertex paint into a texture.
> See [Texture painting](texture-painting.md).

## Paint with the Paint brush

1. Press <kbd>P</kbd>, click **Paint** on the top shelf, or pick **Paint** on the bottom shelf.
2. Choose a colour (see below).
3. Stroke over the model. Size, the stroke type and the alpha work as they do for sculpting; **Colour intensity** (<kbd>I</kbd>) sets how strongly the colour goes on.

While the Paint brush is active:

- <kbd>Alt</kbd> paints back towards white.
- Hold <kbd>Shift</kbd> to smooth the colour: each stroke blends the colours under the brush toward their neighbours'
  (noise, hard edges and speckles melt away). It uses Smooth's own Intensity, and respects the mask, symmetry and the
  active paint layer. The shape is never touched.
- The surface isn't changed.

Press <kbd>P</kbd> again, or click **Sculpt** on the top shelf, to go back to sculpting.

### Blend mode

**Blend** in **Sculpt > Draw & Tablet** sets how the brush's colour mixes with the colour already
there. **Normal** lays the colour as it always did. **Multiply** and **Darken** darken, **Screen**, **Add** and
**Lighten** lighten, **Overlay** and **Soft Light** add contrast, **Subtract** and **Difference** take away, and
**Erase** paints back to white (on a paint layer it removes the layer's coverage, like <kbd>Alt</kbd>). The maths is the
[paint layers'](#paint-layers), so a stroke in Multiply leaves what a Multiply layer of that colour would. On a paint layer the
mode works against the colour the layer already holds; where the layer is still empty the colour goes down as it is.

Each brush keeps its own Blend mode, with its size and intensity, and Save Brush Settings stores it; a brush you
haven't set starts on Normal. It works the same on a Part painted into a [texture](texture-painting.md). Scripts and
the MCP tools set it with `brush_paint_blend`.

## Paint while sculpting

Turn on **Rgb** on the top shelf (or **RGB while sculpting** in the **Paint** menu). Every sculpt brush then also
paints the current colour along its stroke, Add and Sub (<kbd>Alt</kbd>) alike. The Smooth brush and <kbd>Shift</kbd>-smoothing
never paint; with a sculpt brush <kbd>Shift</kbd> smooths the shape, and with the Paint brush it smooths the colour.

## Choose a colour

- The **left shelf** has a colour picker (a square plus a hue strip), two swatches, a **Fill** button and an **Eyedropper** button. Clicking
  the second swatch swaps it with the main colour.
- Under the two swatches, the **recent colours** are the last eight you painted with or filled with, newest first.
  Click one to paint with it again. They are kept when you restart.
- The **Paint** menu has a larger hue wheel with a hex value, ten preset swatches (white, near black, red,
  orange, yellow, green, blue, purple, skin and brown) and the fill buttons.
- Press <kbd>C</kbd> with the cursor over the model to pick the colour under it (the mesh needs vertex paint for this,
  or a texture while painting into the texture).
- The **Eyedropper** button, right under **Fill** (on the left shelf and in the **Paint** menu), does the same
  with a tap: press it, then tap or click the model. It takes the colour there as the paint colour and lets go, and
  your brush stays as it was. It works with a finger or pen (no hover and no <kbd>C</kbd> key needed) and with the mouse.
  <kbd>Esc</kbd> cancels it; a tap beside the model keeps it ready.

## Fill, cavity paint and clear

The **Paint** menu has four buttons:

| Button | What it does |
|---|---|
| **Fill** | Fills the unmasked area with the colour (the whole mesh when nothing is masked). Same as **Fill** on the left shelf |
| **Fill masked** | Fills only the masked area. Available when the mesh has a mask |
| **Cavity** | Darkens the creases and cavities with a dark brown, respecting the mask. A quick way to bring out detail |
| **Clear** | Removes all vertex paint from the active Part |

All of them are undoable. **Show vertex paint** in the same palette (or **Paint** on the right shelf) turns the colours
off in the viewport without deleting them.

> **Tip:** To paint a base colour and then dirt in the creases: **Fill** with the base colour, then **Cavity**. For
> a different cavity colour or strength, use the command (below).

## Line Gradient

**Line Gradient** (under **Clear**) paints a straight colour ramp across the model as you see it: turn it on, then
drag a line over the view. The paint colour at the start of the line runs into the **End** colour at its end; past the
ends the two colours carry on.

Tick **Clear** to fade the paint colour out instead, so the paint underneath shows through towards the end. The swap
button swaps the two colours.

The line stays on screen with a handle at each end until you keep it: drag a handle, or change a colour, and the
gradient is painted again in place of the last one. <kbd>Enter</kbd> keeps it (so does turning the view or any other
edit), <kbd>Esc</kbd> takes it back. Each gradient is one undo step.

It respects the mask like **Fill**, never paints hidden faces, and goes into the texture when the Part paints into
one. With it on, <kbd>Ctrl</kbd> still masks and
<kbd>Shift</kbd> still smooths; turn it off with its button or <kbd>Esc</kbd>.

## Paint through a Stencil

A [Stencil](sculpting.md#stencil) (**Sculpt > Alpha > Stencil**) paints too: load a photo or a pattern, place it over
the model, and paint over it with the Paint brush. Where it covers the model the brush lays the image's colours (with
your Colour intensity, falloff and mask); off the image it paints your paint colour as if there were no Stencil (set
**Outside the image** to **Block** and it paints nothing there).

Turn off **Paint its colours** to paint the paint colour through the image's brightness instead (a grayscale pattern
as a mask). Turn the model or move the stencil and paint again to cover a whole model.

## Paint layers

Paint layers stack vertex paint the way Photoshop stacks image layers. Each layer has its own name, visibility,
opacity and **blend mode**, so you can paint dirt on a Multiply layer, glow on a Screen layer or tint on an
Overlay layer, then change or hide it later without repainting the rest. Every Part has its own stack.

![Tool > Paint Layers: Base, a Multiply dirt layer, a Soft Light tint and an empty Normal layer](images/paint-layers.jpg)

### How paint layers work

- **Base** is the bottom layer: the Part's vertex paint, always opaque. With only Base, vertex paint works exactly as
  it did before, and nothing changes in your files.
- Layers above Base start transparent. Painting on a layer adds colour **and coverage**: where you haven't
  painted, the layer is see-through. Painting never touches the layers you aren't on.
- What you see, and what every export writes, is the stack composited from Base up: each visible layer blends
  its colour over the result below with its blend mode, scaled by its coverage and opacity.
- Blending happens on display colours, like Photoshop, so the modes behave as Photoshop users expect: 50% grey
  on an Overlay or Soft Light layer changes nothing, white on Multiply changes nothing, black on Screen changes
  nothing.
- The Paint brush, **Rgb** while sculpting, **Fill**, **Fill masked** and **Cavity** all write into the
  **active** layer (highlighted in the list; the **Paint** menu shows "Painting on: ..."). They respect the mask and
  hidden faces on every layer.
- With the Paint brush on a layer, <kbd>Alt</kbd> **erases** the layer's paint (on Base it paints back towards
  white, as before).
- A hidden or locked layer can't be painted, filled or cleared; the status line says why.

### Blend modes

| Mode | Effect |
|---|---|
| Normal | The layer's colour covers what is below |
| Multiply | Darkens: dirt, shadows, cavity grime. White does nothing |
| Screen | Lightens: highlights, glow, dust. Black does nothing |
| Overlay | Adds contrast and tints the midtones. 50% grey does nothing |
| Soft Light | A gentler Overlay, good for skin tints and colour variation |
| Add | Adds the colours (Photoshop's Linear Dodge); strong highlights |
| Subtract | Subtracts the layer's colour |
| Darken / Lighten | Keeps the darker / lighter colour, channel by channel |
| Difference | The difference between the colours; useful for checking two paint passes against each other |

### The Paint Layers sub-palette

Open **Tool > Paint Layers** in the right tray (it sits under the sculpt **Layers** sub-palette). The list shows
the layers top first, with Base at the bottom, like Photoshop's Layers panel. Each row has the name, the blend mode
and opacity, a lock and an eye.

- **Click** a row to paint on that layer. **Double-click** it to rename. **Right-click** for Rename, Duplicate,
  Merge down, Clear and Delete.
- The **eye** shows or hides the layer; the **lock** protects it from painting, fills, clears and merges.
- Under the list: the active layer's **blend mode** and **Opacity** slider. The opacity previews live while you
  drag and is one undo step when you let go.
- **New** adds a transparent layer above the active one. **Duplicate** copies the active layer (Base becomes an
  opaque layer). **Delete** removes the active layer.
- The arrows move the active layer up or down. **Merge down** merges it into the layer below (into Base for the
  lowest layer). **Flatten** bakes every visible layer into Base and removes the layers; hidden layers are
  discarded.
- **Clear layer** makes the active layer transparent again (Base: white). **Fill layer** fills it with the current
  colour, like **Fill** in the **Paint** menu.

Hold <kbd>Ctrl</kbd> over any control for its description. Every action is undoable with <kbd>Ctrl</kbd>+<kbd>Z</kbd>.

> **Tip:** Merging onto Base, and merging a layer onto a Normal layer it fully covers, keeps the look exactly.
> Merging a Multiply, Overlay or other blended layer onto a partly transparent layer can't always match, so the
> result takes the lower layer's blend mode, as in Photoshop.

### The Layers list in the Paint menu

**Paint > Layers** (above the material channels) shows the same stack as Tool > Paint Layers as a compact list, so you can
choose a layer, hide it and change how it blends without leaving the palette you paint in. Each row has the layer's name
(shortened to fit the tray), its blend mode and opacity, and an eye; a Fill layer's row also carries an **M**, because it is
the one kind of layer with a mask. Click a row to paint on that layer; the **Blend** menu and **Opacity** slider under the list
edit the selected layer, and **New layer** adds one above it. It is the one stack: the same data, order and undo, and the layer
you select here is the layer selected in Tool > Paint Layers. Click the **Layers** header to open or close the list; the
palette remembers which. In the Classic layout (where the palette is called **Color**) the list is off until **Show newer menu rows** is on.

### Paint layers in exported files

GLB, USD and PLY export every paint layer as a colour attribute of its own, next to the flattened colour (the stack as you see it:
hidden layers left out), so a game engine, Blender or a pipeline script can use a layer as a mask or re-blend them:

- **GLB**: `COLOR_0` is the flattened colour. `_PAINT_BASE` holds Base and `_PAINT_1_<NAME>`, `_PAINT_2_<NAME>`... each layer from the
  bottom up, as linear RGB plus the layer's coverage in the fourth component.
- **USD**: `primvars:displayColor` is the flattened colour. `sculptforge_paintBase` and `sculptforge_paint1`, `sculptforge_paint2`...
  are vertex primvars (`color4f` for a layer: RGB plus coverage).
- **PLY**: `red`, `green`, `blue` are the flattened colour (8 bit). `paint0_red`... is Base and `paint1_red`... `paint1_alpha`... each layer,
  as floats.

Each file also keeps the layers' names, opacity, blend mode, visibility and lock. Importing a GLB, USD or PLY written this way brings
the stack back as paint layers, with the same names and settings; the flattened colour is rebuilt from the layers. A file without them
imports as plain vertex paint, as before. PLY merges every visible Part into one mesh, so it carries the layers only when one Part is
exported (hide the others, or use **Active Part only**). FBX and OBJ carry the flattened colour only.

### Paint layers and sculpt layers

They are separate stacks. **Tool > Layers** holds sculpt layers: shape changes exported as blend shapes.

**Tool > Paint Layers** holds colour. Selecting a sculpt layer doesn't change the paint layer you paint on, and the
other way round, so a stroke with **Rgb** on can sculpt into the "Smile" layer and paint into the "Blush" layer at
once.

### Files, Parts and geometry

- Paint layers are saved in projects (`.sfproj`) with their names, blend modes, opacity, visibility, lock and the
  active layer. Older versions of SculptForge open these projects with the paint flattened.
- Exports (OBJ, PLY, glTF/GLB, USD, Bridge) write the composited colours, exactly what the viewport shows.
- [Duplicating](parts.md) a Part copies its layers, and [Split](parts.md#split-a-part) keeps them on each piece.
  [Subdividing](geometry.md#subdivide) and [decimating](geometry.md#decimate) keep them too.
- [Merging](parts.md#merge-parts) Parts, a [voxel remesh](geometry.md#voxel-remesh) and other rebuilds keep the look but
  flatten the layers into Base.

## Materials (Lit Spheres)

SculptForge ships about 60 looks, grouped by family: **Clay & sculpt**, **Skin** (nine tones, from pale to deep, plus
a wet look), **Wax, gel & jade**, **Ceramic & plastic**, **Metals**, **Toon & ink**, **Reading aids** and **Stylised**.
Each is a picture of a lit sphere that shades the whole model. SculptForge draws every one itself from a small set of
numbers (colour, softness, shine, rim light, metal reflection, thin-film colour, toon bands), so they are sharp at any
size. They change only how the model is shaded in the viewport. They aren't exported and don't change vertex paint.

A few to start with:

| Material | Look |
|---|---|
| Soft Clay | The default: a matte warm light grey with a clear light and shadow side and a soft rim |
| Sculpt | Made for sculpting: neutral warm clay under a strong key light from the upper left, a crisp highlight and deep cavity shading, so small strokes and undulations stay readable |
| Form Reader | Hard planes, a cool fill and deep creases: the best look for judging form and reading stroke edges |
| Skin and the skin tones | Warm skin with a soft light falloff; Wet Skin adds a shine |
| Red Wax, Candle, Jade | Waxy, glossy and glassy looks that let the light sink in |
| Chrome, Gold, Copper, Old Bronze, Satin Steel | Metals with their own reflections, good for checking surface flow |
| 3-Tone Toon, Ink Toon | Flat bands of colour with crisp edges |
| Normals | The surface direction as colour |
| Studio | Softer clay shading with studio lighting (the default in earlier versions). Its colour is **Base colour** in **Render > Materials** |

The eight looks of earlier versions (Sculpt, Red Wax, Clay, Skin, Chrome, White, Bronze, Soft Clay) are unchanged, so
projects keep their look. They stay together at the top of the list with Studio, before the families.

Find a look fast: type in **Search looks** at the top of the material list (it matches the name and the family), or
right-click a look (or hold a finger or the pen on it) and choose **Add to favourites**: favourites collect under their own **Favourites** heading at the
top of the Material picker and the Library's Material tab, and are kept with your preferences.

To choose one:

- Press <kbd>M</kbd> for the material picker under the cursor, or click the **Material** tile on the left shelf.
  Point at a material to preview it on the model, click to keep it. <kbd>Esc</kbd> or clicking away puts the
  previous material back.
- Open **Render > Materials**, or the **Material** tab of the Library.

![The material picker with the built-in Lit Spheres and Studio](images/material-picker.jpg)

Vertex Paint multiplies the material, and cavity shading stays on with every material (strongest with Sculpt). The
material is saved with the project: projects saved with Studio open with Studio.

**Colour tints the material** (in the **Paint** menu, on by default): on a Part with no vertex paint yet, the current
colour tints its Lit Sphere material, so you can try a skin, stone or bronze tone without painting anything. The
colour's hue and saturation tint it; grey (the starting colour) and black leave the material as it is, and the
material keeps its own light and shade. Once a Part has vertex paint, the paint shows instead.

PBR shading uses the material channels and is not tinted. Saved with the project.

> **Tip:** **Sculpt** is the material to judge strokes with. The prettier ones (Skin, Red Wax) soften small
> detail; switch to them for presenting.

### Your own Lit Spheres

Your own Lit Spheres are material capture (lit sphere) images too (Sloan and others, 2001): the view colours each point
of the model with the sphere's colour where its surface faces the same way. Any lit-sphere image works: a square PNG, JPG or EXR
with the sphere filling it (a non-square image is cropped to its centre; big ones are scaled to 1024 pixels).

- **Render > Materials > Load Lit Sphere...** picks an image. It joins the material list under its file name, the view uses
  it, and a copy goes into the **Lit Spheres** folder of your library (**Documents/SculptForge/Lit Spheres**, or the
  folder set in **Edit > Preferences > Library**), so it is there next time.
- Or put images into that **Lit Spheres** folder yourself (a whole folder of images you have the rights to works the same way: copy it in and each sub-folder becomes a heading): they show up the next time you open the material picker,
  **Render > Materials** or the Library's Material tab, no restart needed. Studios can share a read-only folder by
  listing it in the `SCULPTFORGE_LITSPHERE_PATH` environment variable (separated by `:`, `;` on Windows); those load
  when SculptForge starts.
- **Drop an image onto the Library's Material tab** to load it the same way (dropped on the canvas, an image keeps
  its usual meaning).
- **Rename** one: right-click it in the material picker, **Render > Materials** or the Library's Material tab and choose
  **Rename...**, type the name and press <kbd>Enter</kbd>. Its file in the Lit Spheres folder is renamed too. A name
  another Lit Sphere already has is refused, so nothing is overwritten. Projects that use it keep their look: they find
  it by its pixels, not its name.
- **Organise** them in folders: each sub-folder of the Lit Spheres folder (one level) is a heading in the lists.
  Right-click a Lit Sphere and choose **Move to folder** for an existing folder, **New folder...** to make one, or
  **Lit Spheres (no folder)** to take it out again. You can also make the folders in your file manager.
- Lit Spheres from a pack, from a studio folder or carried only by the open project have no file of yours to change:
  Rename and Move to folder are greyed out, and pointing at them says why.
- To remove one, right-click it and choose **Remove**. An image from your
  Lit Spheres folder goes to the trash (the Recycle Bin on Windows), so you can still get it back. On macOS it is
  only hidden until you restart, and the message says where its file is so you can delete it yourself.
  Built-in materials can't be removed.

![A Lit Sphere loaded from an image (Gold) in Render > Materials](images/custom-lit-spheres.jpg)

![Right-click a Lit Sphere for Rename... and Move to folder; the Metals folder is a heading in the list](images/lit-sphere-folders.jpg)

Your Lit Spheres appear in the material picker (<kbd>M</kbd>), **Render > Materials** and the Library, after the
built-in ones, those in folders under their folder's name. A project that uses one carries a copy of the image, so it
opens with the same look on another computer (or after you delete the file).

Loading an image with the same name again replaces it. EXR images are read as linear light, so very bright highlights
clip to white.

### A material per Part

One material shades the whole scene until a Part asks for its own: chrome eyes in a clay head, a bronze base under a
wax figure. The material picker (<kbd>M</kbd>) and **Render > Materials** have a **Scene | This Part** switch at the
top:

- **Scene** (where it starts, and the picker as it always was): the material every Part is shaded with.
- **This Part**: a material for the active Part alone; the other Parts keep the scene's. Hover previews it on that
  Part only. The first tile, **Scene**, shows the scene's material and puts the Part back on it, as does
  **Render > Materials > This Part > Scene material**.
- Right-click any material for the other target: **Use for this Part only** (in Scene mode) or **Use for the whole
  scene** (in This Part mode).

The switch stays where you left it for the session, so giving the eyes, teeth and nails their materials is one click
each. A Part's own material is saved in the project (a Lit Sphere loaded from an image travels inside it, as the
scene's does), duplicates and linked copies inherit it, and the Parts list names it when you point at the Part. PBR
viewport shading ignores Lit Spheres as before; vertex paint multiplies whichever material the Part has.

Scripts, Python and the AI assistant use `part_material material=Chrome` (`studio`, or `scene` to follow the scene
again), with `index=` or `name=` for a Part other than the active one.

## Smooth and flat shading

**Smooth** shading (the default) blends the light across polygons, so the surface reads as one form. **Flat**
shading lights every polygon on its own, so you see the faces: how the mesh is built, where its vertices sit, and
exactly what a stroke, crease or pinch did to the geometry, without smooth blending hiding small lumps. It helps
most when blocking out forms on a low-poly base mesh.

- **Render > Materials > Shading**: **Smooth** | **Flat** for the whole scene. The same buttons are in
  **Tool > Viewport Look**.
- **This Part**: **Scene** (the default) follows the scene's shading; **Smooth** or **Flat** keeps the active
  Part that way whatever the scene says, for example a flat body with smooth eyes.

![Smooth and Flat shading on the template head, with its eyes kept smooth](images/shading.jpg)

Shading works with every material, vertex paint, textures and the mask. Like the material, it only changes the view:
exports are unaffected. Projects save the scene's shading and each Part's own; projects from before open with your
preferred shading.

The scene's shading you choose is also the preference for the next session (it saves itself). Smooth and Flat have no
default shortcut, so no classic key changes meaning; assign one under **Edit > Preferences > Hotkeys** if you switch
often.

## Scripting

| Command | What it does |
|---|---|
| `set_color color=#c08060` | Set the paint colour: `rrggbb`, `#rrggbb` (quote it in scripts), `r,g,b` or a name such as `white`, `skin`, `bone` |
| `paint_fill area=unmasked` | Fill; `area` is `unmasked` (default), `masked` or `all`; `strength` 0-1 |
| `paint_gradient x0=-1 y0=0 x1=1 y1=0 to=clear` | Line Gradient from the paint colour (or `color`) at the start to `to` (a colour, or `clear`) at the end; the line in -1..1 view coordinates (`view_proj`, default the front view); `area` as `paint_fill` |
| `paint_from_cavity color=#202020 strength=0.7 smoothing=2` | Cavity paint (defaults: dark brown, 0.7, 2 blur passes) |
| `paint_clear` | Remove all vertex paint, paint layers included |
| `paint_layer_add name=Dirt blend=multiply opacity=0.8` | Add a paint layer above the active one and paint on it |
| `paint_layer_set index=0 opacity=0.5 blend=overlay visible=false locked=true name=Grime` | Change a layer (`layer=Dirt` picks it by name; default: the active layer) |
| `paint_layer_select layer=Base` | Paint on another layer (`index=-1` is Base, 0 the first layer above it) |
| `paint_layer_duplicate`, `paint_layer_delete`, `paint_layer_clear` | Copy, delete or clear the active (or given) layer |
| `paint_layer_move direction=up` | Move a layer up or down the stack |
| `paint_layer_merge` / `paint_layer_flatten` | Merge down / bake every visible layer into Base |
| `paint_layer_list` | List the layers, top first (`*` marks the active one) |
| `set_material name=Chrome` | Viewport material: a Lit Sphere name (`Soft Clay` is the default, your own Lit Spheres included) or `studio` (desktop app only) |
| `load_litsphere path=gold.png` | Load a Lit Sphere image and use it; `keep=false` doesn't copy it into the Lit Spheres folder (desktop app only) |
| `rename_litsphere name=Gold to="Old Gold"` | Rename one of your Lit Spheres and its image in the Lit Spheres folder; a name in use is refused (desktop app only) |
| `move_litsphere name=Gold folder=Metals` | Move one of your Lit Spheres into a sub-folder of the Lit Spheres folder (made if needed; `folder=""` moves it back) (desktop app only) |
| `remove_litsphere name=Gold` | Remove one of your Lit Spheres; its image in the Lit Spheres folder goes to the trash (desktop app only) |
| `set_background mode=flat color=60,70,80` | The view's background: `gradient` (the default) or `flat` with a colour (`#rrggbb`, `r,g,b` or a name); see [The background](interface.md#the-background) (desktop app only) |
| `set_shading mode=flat` | The scene's shading: `smooth` (the default) or `flat` (desktop app only) |
| `part_shading mode=smooth name=Eyes` | A Part's own shading: `default` (follow the scene), `smooth` or `flat`; `index` or `name` picks the Part (default: the active one) |
| `part_material material=Chrome name=Eyes` | A Part's own material: a Lit Sphere name, `studio`, or `scene` (follow the scene's material again); `all=true` sets every Part; `index` or `name` as above |

```text
set_color color="#d9b38c"; paint_fill; paint_from_cavity strength=0.5
paint_layer_add name=Dirt blend=multiply opacity=0.8; paint_from_cavity color=4a2c18 strength=0.9
```

## See also

- [Masking](masking.md): protect areas from painting
- [Sculpt layers and blend shapes](layers.md): the shape counterpart of paint layers
- [Sculpting and brushes](sculpting.md): Size, Falloff, strokes and alphas also apply to painting
- [Exporting](exporting.md): which formats carry vertex colours
