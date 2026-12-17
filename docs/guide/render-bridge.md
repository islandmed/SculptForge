# Render with your renderer

> **In short:**
> - **File > Render with... (preview)** renders a still of your sculpt from the current view with a renderer you already
>   have: any Hydra render delegate your OpenUSD install finds, or the fast preview renderer that comes with it.
> - The still shows in SculptForge, is kept in your Renders folder and can open in any image editor: a quick
>   preview for a client, straight from the sculpt.
> - It is off until you choose a render helper. The helper runs as its own program; nothing runs inside SculptForge.
> - Have Blender 3.6 or newer? **Eevee (Blender)** in the same window renders a **hero still** or a **turntable** in one of
>   three looks (**Studio**, **Rim**, **Outdoor**). Blender runs headless, only to render; your sculpting view is untouched.
> - It is marked **(preview)** until artists have confirmed it with more renderers on their own machines; tell us how
>   it goes on Discord.

## What you need

A **render helper**: OpenUSD's `usdrecord` program. It comes with every OpenUSD install, with the USD Python
packages many DCC applications and studios ship, and with most pipeline toolkits. Whatever renderers (Hydra render
delegates) that install finds through its own plugin folders are the ones you can pick; studios get exactly the
OpenUSD version, renderers and licences their pipeline already uses.

## Set it up once

1. Open **Edit > Preferences > Render bridge**.
2. **Choose Helper...** and pick `usdrecord` (on Windows, the `usdrecord` script in your USD install's `bin`
   folder, not `usdrecord.cmd`). If one is on your PATH, **Use Found** offers it; you confirm the path before it is
   ever run.
   A prebuilt OpenUSD download unpacked into a folder works as it is: pick `bin/usdrecord` inside it, and SculptForge
   uses that folder's own Python and libraries for the render.
3. Optional: **Choose Editor...** picks the image editor finished stills open in (any program). Without one they
   open in your system's default program for images. **Choose Folder...** changes where stills are kept
   (default: a `SculptForge Renders` folder in your Pictures folder).

SculptForge remembers a fingerprint of the helper you confirmed. If the file changes later (an update, or anything
else replacing it), you are asked again before it runs.

## Render a still

1. Frame the view you want.
2. **File > Render with... (preview)** opens the **Render** window.
3. Pick the **renderer** (the list is what your helper finds; **Default** is the helper's own), the **width**
   (with **Match view** the height follows the viewport's shape; off, type both), **PNG** or **EXR**, and whether
   to use the **Studio light** (a key, fill and rim light that turn with the camera, and a soft white sky; off, the
   renderer's own camera light).
4. **Render**. The view stays usable while it renders; **Stop** ends it.
5. The still shows in the window and is kept in your Renders folder. **Open in Image Editor**, **Show Folder** and
   **Save As...** are under it; **Open in editor when done** opens each new still by itself.

EXR stills are linear and keep the full range for compositing; the window shows them converted for the screen.

If a render fails, the window says why and shows the renderer's last messages (for example a renderer that can't
find its licence).

## Eevee: a hero still or a turntable

If you have Blender (3.6 or newer, any of the usual installs), the **Renderer** list in the Render window ends with
**Eevee (Blender)**. It needs no USD tools: SculptForge hands your sculpt to Blender, which renders it with Eevee and
quits. Nothing from your Blender setup is used (no add-ons, startup file or scripts); nothing is saved as a `.blend`.

1. Pick **Eevee (Blender)** (or click **Use Eevee (Blender)** when no render helper is set up). **Choose Blender...** and
   pick Blender's program (on macOS the Blender application), or **Use Found**, which offers the Blender SculptForge
   found on this computer; you confirm it before it is ever run. **Back to Renderers** returns to the list above.
2. Pick a **Look**: **Studio** (soft key, fill and rim lights in a light grey room), **Rim** (a dark room lit by two strong
   back lights: the form's edge glows) or **Outdoor** (sun and sky).
3. **Hero Still** renders one PNG from the current view. **Turntable** renders one turn around the model (**Turntable:
   frames**, 2 to 120, default 36) from the current view; the frames are kept in a folder in your Renders folder
   (`My_Head_0001`) and play here as a loop. **Stop** ends either; the turntable shows which frame it is on.
4. The **width** (up to 4096 pixels) and **Match view** work as above. Eevee renders are PNG.
   Vertex paint is rendered as painted (the material reads it as its colour; a texture on the Part is used instead of it),
   and the colours are shown with Blender's Standard view transform (unless you pick another under **Lighting options**), so
   the still is not washed out: a mid-grey Part renders mid-grey in all three looks. The Render window always stays on the screen (close and reopen it to bring it back to its place).

### Lighting options: set Eevee's own lighting

The Look buttons are starting points. Open **Lighting options** under them to set what Eevee itself offers, one to one
(the viewport's PBR and Lit Sphere settings are **not** read by this render; Eevee is lit only by what you set here):

- **Exposure** (in EV stops) and **View transform** (Standard keeps your colours as painted; Filmic and AgX roll highlights
  off and look softer).
- **World**: a **Flat colour** or a built-in environment (**Sky**, **Sunset**, **Overcast**, **Softboxes**), its **colour** or
  tint, **strength** and **Environment rotation**. Sunset and Softboxes have a bright side that the rotation turns around
  the model; the environments are made inside the render, so no image files are read.
- **Lights**: up to 8. Each has **on/off**, a kind (**Area**, **Sun** or **Point light**), its **Angle** around the model (0 in
  front, + to the right, 180 behind), **Height**, **Distance**, **Power**, **Size** or softness and **colour**. **All
  lights** scales every power and **Turn all lights** swings the whole set around the model. Moving a light never changes
  how bright it is.
- **Reset to look** puts every value back to the chosen Look; **Studio**, **Rim**, **Outdoor** and **Studio clay** (soft softbox light with a blue rim, a plasticine clay look) do the same.
- **Use viewport lighting** copies what you set up in the viewport into these options: its lights (direction, colour,
  strength, shadow on or off; with no added light, the Lit Sphere or studio light), the exposure, the environment rotation
  and the tone map. Eevee has no ACES view transform, so ACES becomes Filmic. The viewport's HDRI, shadow strength and
  softness, ambient occlusion and roughness are not read; the World stays as you set it above. Each light has its own
  **Shadows** switch.

The values are saved in the project. The same keys work in `render_bridge` (from the app, `sculptforge-cli` and the AI
assistant): `exposure`, `view_transform`, `world`, `world_strength`, `world_colour`, `hdri_rotation`, `light_strength`,
`light_angle` and `lights` (a JSON list of lights, each with `shadow`); `look=studio_clay` picks the Studio clay look.

SculptForge remembers a fingerprint of the Blender you confirmed and checks it again right before every run: a Blender
that was updated or replaced asks you again. If it says **too old**, update to 3.6 or newer. Eevee draws with the
graphics card, so on a computer without one (a headless Linux machine, some virtual machines) Blender can't render and
the window says so; use a Hydra renderer there, or render on another machine.

## What gets rendered

The visible Parts, exactly as **File > Export USD / USDZ** writes them: one mesh per Part, vertex paint, textures,
edge creases and the clay material, plus the current camera (lens shift and orthographic views included), the
studio light and the image size. Each render is written to a fresh folder in your cache (`render.usda` beside
`scene.usda`); the last few are kept, with the renderer's log, in case you want to look.

## From scripts and the command line

The `render_bridge` command renders from the current view (`renderer=`, `width=`, `height=`, `format=png|exr`,
`light=`); `backend=eevee` renders with Blender instead (`mode=still|turntable`, `look=studio|rim|outdoor`, `frames=`);
`render_bridge_cancel` stops it. `sculptforge-cli` renders a three-quarter view of the visible Parts in
the foreground and writes the image where you say:

```
sculptforge-cli -c "open path=head.sfproj; render_bridge path=head.png width=1600 height=1600"
sculptforge-cli --render-helper /opt/usd/bin/usdrecord -c "open path=head.obj; render_bridge path=head.exr"
```

With `backend=eevee` the `path` of a turntable is a folder for the frames. `sculptforge-cli --blender /opt/blender/blender`
names the Blender for that run; without it the one confirmed in the app is used (no command takes a program path).
Without `--render-helper` it uses the helper confirmed in the app. `render_bridge_renderers` lists what the helper
finds.

## Safety

- Only the helper you chose runs, by its full path, as a separate program with your own environment (SculptForge's
  own settings and secret-looking variables such as API keys are left out). No ports, no network, nothing else.
- Renderers load inside that program, from your USD install's plugin folders only; SculptForge never loads one.
- The scene file is written by SculptForge from your meshes; nothing in a file you imported is ever run.
- Eevee: Blender starts with its factory settings and without a window, on a folder SculptForge wrote (your scene, the
  camera and our own render script), with a cleaned environment (no Python or Blender variables of yours). SculptForge
  reads back only the PNG files that run writes there, and never opens or writes a `.blend`. Nothing stays running
  afterwards: no server, no connection to Blender.
- Studios can turn the render bridge off for everyone with `"render": {"bridge": "never"}` in the policy file
  ([SculptForge for studios](studios.md)).
