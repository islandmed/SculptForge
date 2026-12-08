# Texture painting

![A painted lion bust](images/paint-layers.jpg)

> **In short:**
> - Texture painting puts colour into an image on the UVs, not on the vertices.
> - Detail comes from the texture's resolution, not the mesh density.
> - Press <kbd>P</kbd> for the Paint brush; the same colours, fills and layers apply.

Texture painting puts the colour into an image laid over the model's UVs, instead of on its vertices. The
detail you can paint then comes from the texture's resolution, not from how dense the mesh is: a 4K texture on a
light, game-ready mesh holds pores, freckles and sharp decals that vertex paint could only show on millions of
polygons. Everything you know from [vertex paint](vertex-paint.md) still applies: the same Paint brush, colours, fills,
symmetry, mask and paint layers with blend modes.

![Texture painting: a sharp texture stroke above a soft vertex paint stroke, with the UV view in Tool > Texture Image](images/texture-painting.jpg)

> The texture can also carry roughness, metallic, normal, height, AO, emission and opacity, painted in the same
> strokes: see [Material painting (PBR)](pbr-painting.md).

## Start in one click

Press <kbd>P</kbd> for the Paint brush (or turn on **Rgb**). While the Part has no texture, **New Texture** appears on
the top shelf and in the **Paint** menu. Click it: if the model has no UVs, SculptForge runs **Auto UV** first (in the
background; the status bar shows its progress), then gives it a white texture (2K, or the size chosen in Tool >
Texture Image) and switches painting to **Texture**.

Paint away. The steps below do the same thing by hand, with more choices.

## Paint a texture in four steps

1. Open **Tool > Texture Image** in the right tray.
2. If the Part has no UVs (the sub-palette says "No UVs"), click **Auto UV**. SculptForge cuts the model
   into UV islands and packs them into the texture square. It works in the background with a progress bar; on
   a few hundred thousand triangles it takes seconds, on millions it can take a minute or more. Models imported
   with UVs already have them: skip this step.
3. Choose a size (**1K**, **2K**, **4K**, **8K** or, on a computer that can carry it, **16K**; 2K is the default) and click **New Texture**. The model now
   carries a white texture, and painting goes into it: **Texture** lights up next to **Vertex** on the top
   shelf.
4. Press <kbd>P</kbd> and paint. Size, Colour intensity, pen pressure, the stroke type, the alpha, symmetry and the
   mask work as they do for vertex paint.

Click **Show UVs** to see the texture with the UV layout drawn over it, below the buttons, or open the
[UV Editor](uv-editor.md) (<kbd>Alt</kbd>+<kbd>U</kbd>) to cut seams, unwrap, pack and edit the UVs. Paint on the model and
watch the texture fill in.

## Vertex or Texture

When a Part has a texture, **Vertex** and **Texture** appear on the top shelf next to **Rgb** (and in the Color,
Paint Layers and Texture Image palettes). They choose where paint goes:

- **Texture**: the Paint brush, **Rgb** while sculpting, **Fill**, **Fill masked**, **Cavity**, **Clear** and
  the Paint Layers palette work on the texture.
- **Vertex**: they work on the vertex paint, exactly as before.

The model shows both: the vertex paint multiplied by the texture, over the material. If paint looks as coarse as the
mesh's polygons, it is going into the vertices: check that **Texture** is lit, and that the Part carries no old vertex
paint (Tool > Paint Layers, or **Vertex Paint > Texture** to move it into the texture). Texture paint itself is as
sharp as the texture: a hard alpha gives the same texels on a two-triangle plane as on a dense mesh.

Each Part keeps its own choice, saved in the project. **Show texture** (Texture Image, or the **Paint** menu) hides
the texture in the viewport without deleting it.

> **Smoothing:** holding <kbd>Shift</kbd> with the Paint brush blends [vertex paint](vertex-paint.md#paint-with-the-paint-brush)
> toward the neighbouring colours. On a Part that paints into a texture it blends the texels the same way, across UV seams, in
> every channel the brush paints (Base Color and the material channels ticked under **Paint > Material**), and never moves the shape.

## How texture painting works

- Each texel under the brush gets its 3D position on the surface, so the falloff, the alpha and the brush size are
  the same as for vertex paint, and a stroke looks the same whatever the UV layout.
- **Front faces only:** the brush never paints through a thin part onto its far side, and never on surfaces facing
  away from you.
- The **mask** keeps masked areas as they are, and **hidden faces** are never painted.
- **Symmetry** paints the mirrored side too, even where the two sides have different UV islands.
- Around every UV island the paint runs on a few texels into the empty space (padding), so seams don't show as
  thin lines when the texture is filtered or mipmapped.
- One stroke is one undo step. SculptForge stores only the 64x64-texel tiles the stroke touched, so undo stays
  light even on an 8K texture. Layer edits (new layer, fill, clear, merge, flatten, delete) also keep only the
  tiles they changed, and an empty or single-colour tile costs almost nothing. Only an edit that changes a whole
  painted layer at once, like clearing a fully painted Base, stores the full layer.
- <kbd>Alt</kbd> (<kbd>Option</kbd> on a Mac) paints back towards white on Base, with every material channel back to its default, and erases on a paint layer, as with vertex paint.
- <kbd>C</kbd> over the model picks the texture's colour under the cursor.

> **Tip:** Painting stays fast with big textures on big meshes: only the triangles under the brush are visited,
> the texels are painted on every core, and only the changed 64x64 tiles of the texture are sent to the graphics
> card. A big brush on a 4K texture takes a few milliseconds per dab. Memory is the limit: a 4K texture takes
> 64 MB per layer, an 8K texture 256 MB, a 16K texture 1 GB.

## 16K textures

**16K** (16384 x 16384 texels, 268 million of them) is an opt-in size for close-ups, big hero props and film work.
2K stays the default and nothing changes for 8K and below. 16K is listed in the size choice (and in the Bake size)
on every computer, with a line under the choice saying what it is for ("16K is for detail: small and medium brushes
stay smooth, big brushes slow down"), and **greyed out with the reason** where it would not fit; hover it:

| What 16K needs | Why |
|---|---|
| A graphics card that allows 16384 texels a side | Every card made in the last decade does |
| About **6 GB** of video memory (the profile's budget, Preferences > Performance) | The texture is 1.3 GB on the card with its mipmaps, and goes up through one more copy |
| Free memory of about **(layers + 2) GB + 4 GB** (5 GB for a texture with no layers yet) | The texture holds 1 GB for the Base, 1 GB for the composite once it has layers and 1 GB per layer, plus two more copies while an edit keeps its undo tiles and the file goes through, and 2 GB of room for the rest |

So a 16K texture with two layers wants about 8 GB free (a 16 GB computer does, a Floor-tier 4 GB card does not). The
guide's [Performance](performance.md) page has the tiers. Create one with **New Texture**, `texture_create size=16k`
or Import Texture of a 16K image; the result of a refusal is the message with what is missing, and nothing changes.

How it behaves:

- **A dab costs the texels under the brush.** It visits only those texels and sends only the 64x64 tiles it changed to
  the card, and undo stores the same tiles, so a brush of the same size on screen covers 64 times as many texels as at
  2K and costs about that much more: measured on a 12-thread PC with a 3060, a small brush takes about 4 ms a dab and a
  medium one about 40 ms at 16K (under 1 and about 1.5 ms at 2K), and a huge one half a second. Paint with a smaller brush, or in 8K
  (11 ms for the medium brush), where you don't need the detail. The first stroke after creating the texture builds the
  UV bins and coverage for the whole texture (about two seconds).
  Measured in the app on the same PC (a 3060): zoomed in, a 20 to 60 px brush takes 20 to 70 ms a frame after the first
  few dabs; zoomed out, where a 40 px brush covers about eight times the surface, a stroke runs at about 3 frames a
  second (12 to 26 ms at 2K). The first time a stroke on a 16K texture takes over 100 ms a dab, the status bar and
  Tool > Texture Image say what helps: zoom in, use a smaller brush, or start a new texture at 8K. A brush on the
  graphics card is the way to make big brushes on big textures smooth; it is not built yet.
- **Mipmaps wait for the stroke to end.** Rebuilding a 16K texture's mipmaps takes several milliseconds on every
  frame, so while you paint on a texture of 8K or more the view shows it without mipmaps (the newest paint is always
  there, and a model seen from far away shimmers a little more); the mipmaps are rebuilt on the first frame after
  the stroke ends and the view settles.
- **Layers cost a gigabyte each.** Adding a layer is refused, with the reason, when the memory is not there. Layer edits
  that touch the whole texture (Merge down, Flatten, a Fill layer's refresh) take a second or more at 16K.
- **Files stream.** Export Texture writes the PNG row by row with a progress bar and a Cancel button (a cancelled
  export leaves no file); Import Texture decodes the PNG row by row into the texture (JPEG, TGA and the like are
  limited by their decoders; use PNG for 16K); a project file stores each layer's PNG the same way and opens without a
  second copy of the image in memory.
- **Bakes at 16K** (`bake size=16k`) write their maps row by row too (8-bit and 16-bit PNG, the float EXR for
  displacement), and Cancel works while the files are written. A bake holds about 3 bytes per texel for a normal map
  (about 800 MB), 4 for displacement, 6 for position, so a 16K bake of several maps needs several GB free; the Bake panel
  greys 16K when the maps you ticked would not fit.
- **32K** would be 4 GB for one colour copy and 5 GB on the card: it is not offered as one image. A model that needs
  that much detail can be split into Parts that each carry their own texture, and [Baking](baking.md) writes UDIM
  tile sets for engines that read them.

## Paint layers on a texture

**Tool > Paint Layers** works on the texture's own stack while painting goes into the texture: new layers, blend
modes, opacity, visibility, lock, Merge down, Flatten, Clear and Fill layer behave exactly as described in
[Paint layers](vertex-paint.md#paint-layers). Switch to **Vertex** and the palette shows the vertex paint layers again;
the two stacks are separate.

## Convert between vertex paint and texture

| Button | What it does |
|---|---|
| **Vertex Paint > Texture** | Bakes the vertex paint (all its layers, as shown) into the active texture layer. Makes a 2K texture if there is none |
| **Texture > Vertex Paint** | Sets the vertex paint of every vertex to the texture's colour under it. Detail finer than the mesh is lost; vertices on a UV seam take the average of both sides |
| **Ignore vertex colour** | Shown when the Part has both. The vertex paint multiplies the texture's colour, so a texture baked from the vertex paint looks twice as dark while the vertex paint is still there. Tick this and the Part shows (and exports to glTF) the texture alone. Off by default; saved in the project |

Both are undoable. Vertex Paint > Texture is a quick way to move an existing vertex-painted sculpt onto a game mesh's
texture after giving it UVs.

## Import and export

- **Export Texture...** saves the texture (every visible layer composited) as a PNG.
- **Import Texture...** loads a PNG, JPEG, TGA, BMP or PSD as the Part's texture (it replaces the texture's
  layers; undoable). The image is laid on the UVs as it is, so a texture made for these UVs in another app lines
  up.
- Opening a glTF or GLB reads the model's base colour: a PNG or JPEG base colour image (embedded in the file, a
  `data:` image, or a file in the same folder as the `.gltf`) becomes the Part's texture on its UVs, and a colour
  factor tints it (without an image it becomes vertex colour). Images are read only from the model's own folder,
  never from the network, and one that is damaged or very large (over 8192 pixels on a side) is skipped: the model
  still opens, uncoloured.
- Projects (`.sfproj`) save the texture with all its layers, blend modes and settings.
- Exporting the model writes the texture next to it as a PNG and references it, so other apps pick it up:
  OBJ writes a `.mtl` material with `map_Kd`; glTF/GLB embeds it as the base colour texture; USD binds a preview
  material that reads it; FBX and Bridge export write the PNG beside the file. See [Exporting](exporting.md).
- **Delete Texture** removes it (undoable); painting goes back to the vertices.

## UVs and geometry

- **Auto UV** replaces any existing UVs. If the Part already has a painted texture, the paint moves with it:
  every texel of the new layout takes the colour of the same point of the surface from the old one, for the Base
  and every texture layer (with their blend modes, opacity and names), and the islands get a padded border. It
  is one undo step: undo brings back the old UVs and the old texture exactly. Moving a 4K texture takes a fraction
  of a second on a million triangles (the unwrap itself takes longer; see below). The paint is resampled once,
  so very fine detail softens slightly (well under one texel).
- [Subdividing](geometry.md#subdivide), [decimating](geometry.md#decimate), [splitting](parts.md#split-a-part)
  and duplicating keep the UVs, so the texture stays on. Decimate leaves the vertices on UV seams in place, so the
  texture stays exact across seams.
- **Keep Texture** (on by default, shown under **Tool > Remesh** and **Tool > Geometry > Quad Remesh** when the
  Part has a texture): a [voxel remesh](geometry.md#voxel-remesh) or [Quad Remesh](retopology.md) builds a new
  surface without UVs, so SculptForge unwraps the result with Auto UV and projects the texture onto it from the
  old surface (each new texel takes the colour of the closest point of the old one), keeping every layer. It is
  part of the same undo step. It adds the time of an Auto UV of the result, so a voxel remesh of a painted
  Part runs in the background with a progress bar and **Cancel**. Turn it off to drop the texture instead
  (the status line says so). Paint finer than the new surface's detail is kept, since it lives in the texture.
- [Merging](parts.md#merge-parts) Parts keeps their textures: the merged Part gets Auto UVs and one
  texture (the size of the largest) holding each part's paint, with the texture layers flattened. Parts without
  a texture come out white.
- Auto UV on dense meshes: the islands are kept to about 4,000 triangles each, so a million-triangle sculpt
  unwraps in a quarter of a minute or so and gets a few hundred islands. The size of the model in the scene doesn't
  matter: a small model (a sculpt a hundredth of the default size, or a scan in metres) unwraps the same as a big one.
- UVs outside the 0-1 square (other UDIM tiles) aren't painted yet; the [UV Editor](uv-editor.md) lays them out.

## Scripting

| Command | What it does |
|---|---|
| `uv_auto` | Unwrap the active Part (xatlas); `resolution=4096` packs the islands for that texture size. A painted texture moves onto the new UVs (`keep_texture=false` leaves it as it was) |
| `texture_create size=2048` | Give the Part a texture (1024, 2048, 4096, 8192, 16384 or `1k`...`16k`) and paint into it; 16K is refused with the reason where the card or memory cannot carry it; `from_vertexpaint=true` starts from the vertex paint |
| `paint_target target=texture` | Where painting goes: `vertex` or `texture` |
| `texture_from_vertexpaint` | Bake the vertex paint into the active texture layer |
| `texture_ignore_vertex_color ignore=true` | Leave the vertex colours out wherever the Part has a texture (they multiply it otherwise); `false` is the default |
| `vertexpaint_from_texture` | Copy the texture into the vertex paint |
| `texture_export path=skin.png` | Save the texture as a PNG |
| `texture_import path=skin.png` | Load an image as the texture |
| `texture_delete` | Remove the texture |

`remesh`, `qremesh`, `part_merge_down` and `part_merge_visible` keep a texture unless you add
`keep_texture=false`.

`paint_fill`, `paint_from_cavity`, `paint_clear` and every `paint_layer_*` command work on the texture while
`paint_target` is `texture`. See [Scripting and automation](scripting.md).
