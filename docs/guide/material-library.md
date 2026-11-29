# Material library: texture sets on any sculpt

> **In short:**
> - A material set is a texture set (base colour, roughness, metallic, normal and more) you lay on a Part in one click.
> - It needs no UVs: the images are projected onto the sculpt from three sides, so you can try a material mid-sculpt.
> - Twelve sets come with SculptForge; import your own from a folder of PNG images.
> - Once the Part has UVs, **Bake to texture** turns the set into a Fill layer you can paint over and export.

A **material set** is a group of images that together describe a surface, the way game engines and renderers read
materials (physically based rendering, PBR): its colour, how rough or shiny it is, whether it is bare metal, and the
small bumps of its grain. The **material library** keeps these sets in one place and lays one on a Part without any
preparation: no UVs, no texture, no painting.

The library is in **Render > Materials > Material sets** (the Classic layout has the same section in its Material
palette). Each set shows as a ball wearing it, drawn by SculptForge itself, so what you see in the grid is
what you get on the sculpt.

## Put a set on a Part

1. Open **Render > Materials > Material sets**.
2. Pick a set in the grid, then click **Apply to Part**. Or double-click the set. Or drag it onto any Part in the view:
   that Part wears it, even when it isn't the active one.
3. The view switches to **PBR** (the material only shows there; **Render > Materials > Viewport Shading** switches back).

A small check mark in the corner of a set's ball marks the one the active Part wears. **Remove** takes it off again.
Every change is one step of **Undo**, and the set a Part wears is saved with the project.

Type in the search field above the grid to show only the sets whose name contains that text.

## On a sculpt without UVs (triplanar)

A material set doesn't need UVs. SculptForge projects the images onto the Part from three sides (front and back, left
and right, top and bottom) and blends the three where they meet, which is called **triplanar projection**. The
projection is fixed to the Part, not to the world: move, turn or scale the Part with the gizmo and the material moves
with it. Sculpt on, remesh, add or remove subdivision levels: the material stays, because it doesn't depend on the
mesh's layout.

Below the grid, three sliders shape the projection of the set the active Part wears. They change the view while you
drag and become one undo step when you let go:

- **Pattern size**: how far one repeat of the images spans, in scene units. Smaller gives finer grain.
- **Rotation**: turns the images on every side, in degrees, so wood grain or a weave can run the way the form does.
- **Blend**: where two projections meet. Low blends them over a wide, soft band; high keeps the band narrow, which suits
  hard-surface forms with flat sides.

A set starts at a pattern size that suits the Part it lands on, measured by the Part's size: a ring, a bust and a
full figure all show the same grain. Each Part then keeps its own values: make the grain finer on one and coarser on
another.

## The bundled sets

Twelve sets come with SculptForge, made from CC0 (public domain) texture sets by Poly Haven and ambientCG:

- **Clay**: smooth modelling clay with fine tool marks.
- **Bronze**: cast bronze with a dark, worn patina.
- **Worn stone**: weathered pale stone, pitted and cracked.
- **Marble**: polished white marble with grey veins.
- **Wood**: oak with a clear, straight grain.
- **Leather**: brown leather with a pebbled grain.
- **Rusty metal**: steel under heavy orange rust.
- **Linen**: rough woven linen in natural flax.
- **Gold**: hammered gold with a soft satin shine.
- **Granite**: speckled grey granite, polished.
- **Glazed terracotta**: orange terracotta under a glossy glaze.
- **Bark**: deeply furrowed brown tree bark.

Hover a set to see where it came from and its licence. The bundled sets can't be removed.

## Import your own sets

1. Put the images of one set in a folder of their own, as PNG files (8 or 16 bit).
2. Click **Import set...** next to the search field and choose the folder.
3. A window lists every image in the folder and the channel SculptForge read from its name. Images it can't place are
   listed with the reason and left out. Give the set a name and click **Import**.

The set is copied into your library (your SculptForge data folder, **materials**), so moving or deleting the original
folder later changes nothing. Images larger than 2048 pixels are scaled down to 2048 on import; images larger than
8192 pixels are refused.

### How files are named

SculptForge reads the channel from the words in a file's name, in any case, split at `_`, `-`, spaces, dots and
capital letters (`Rock_BaseColor.png`, `rock-basecolor.png` and `RockBaseColor.png` all work):

| Channel | Words in the file name |
| --- | --- |
| Base colour | basecolor, albedo, diffuse, col, color |
| Roughness | rough, roughness |
| Metallic | metal, metallic, metalness |
| Normal | normal, nrm, nor (add `gl` or `dx` to say which way green goes) |
| Height | height, disp, displacement, bump |
| Ambient occlusion | ao, occlusion |
| Emissive | emissive, emission, emit |
| Opacity | opacity, alpha |

A name that says two channels at once, such as a packed `arm` or `metal_rough` image, is not guessed: it is listed and
left out. JPEG and EXR files are left out too (PNG only for now).

**Normal maps** come in two styles: OpenGL (green up) and DirectX (green down). A name with `gl` or `dx`
(`rock_normal_gl.png`, `rock_nor_dx.png`) says which; otherwise the import window asks. Picking the wrong one makes the
bumps look lit from below: import the set again with the other style.

To take an imported set out of the library, right-click it in the grid and choose **Remove from library**.

## Bake to texture (when the Part has UVs)

A set laid by projection lives only in SculptForge's view. To export it with the model, or to paint over it, bake it
into the Part's texture:

1. Give the Part UVs and a texture: **Tool > Texture Image > Auto UV**, then **New Texture**
   ([Texture painting](texture-painting.md)).
2. With the set on the Part, click **Bake to texture**.

The set becomes a **Fill layer** in **Tool > Paint Layers** with its base colour, roughness, metallic and normal, and
the set comes off the Part (the layer now shows the same thing). It is one undo step. From there it is like any Fill
layer: add a mask to let the paint underneath show through, paint over it, and export it with the model's other
channels ([Fill layers, Mesh Maps and Material Recipes](fill-layers.md), [Export presets](export-presets.md)).

**Bake to texture** is greyed out until the Part has a texture.

## From scripts

The `material_set` command does everything the panel does: `material_set action=list`, `action=import path=<folder>
name=<name>`, `action=apply name=marble tile_scale=12`, `action=set rotation=45`, `action=remove`, `action=bake`, and
`action=delete name=<id>` for an imported set ([Scripting](scripting.md)).
