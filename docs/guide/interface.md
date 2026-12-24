# The interface

![The SculptForge window with its main regions labelled](images/interface-overview.jpg)

> **In short:**
> - The canvas sits in the middle, with shelves, menus and trays around it.
> - Two layouts, **SculptForge** (default) and **Classic**, hold the same controls.
> - <kbd>Tab</kbd> hides the shelves and trays for a bigger canvas.
> - Your art is never uploaded or used for training.

SculptForge's window has the 3D view (the canvas) in the middle, shelves of the most-used controls around it, menus
along the top that hold every function, and trays at the sides where panels can stay open. It comes in two layouts:
the **SculptForge layout** (the default), with menus by task, and the **Classic layout**, with a bar of alphabetical
palettes. Both hold the same controls; see [Looks and layouts](#looks-and-layouts) to switch.

This chapter walks through each region, the pop-up pickers, the Library, the built-in help, and how to rearrange the
interface and keep your changes. The pictures show the default look and layout.

## The regions at a glance

| Region | Where | What it holds |
|---|---|---|
| Menu bar | Top edge | The menus **File, Edit, Sculpt, Paint, Mesh, View, Render, Help**; the status message; mode, brush, file name, triangles and frame rate; layout presets **1 2 3**; **Search** |
| Top shelf | Under the menu bar | Sculpt/Paint, Draw/Move/Scale/Rotate, Add/Sub, Rgb, Size, Intensity, Dynamic, symmetry |
| Left shelf | Left of the canvas | Brush, Stroke, Alpha and Material tiles, the colour picker, Fill |
| Canvas | Centre | The 3D view, with the Sculpt Timeline along its top; strokes and navigation start only here |
| Right shelf | Right of the canvas | Undo and Redo, Frame, Move, Zoom and Rotate, view and display toggles, Solo |
| Right tray | Far right | The **Tool** panel: the active Part, Parts, Layers, Geometry, Masking and more |
| Bottom shelf | Below the canvas | Your quick brushes |

Press <kbd>Tab</kbd> to hide the shelves and trays for a bigger canvas, and again to bring them back. The
menu bar stays, so every function is still one click away. With the cursor over a shelf, <kbd>Tab</kbd> hides
only that shelf (the trays and the other shelves stay); do the same over a second or third one to close any
combination. A small bright tab with a dark outline appears just inside the canvas edge where each hidden shelf was: click or tap it (or press
<kbd>Tab</kbd> over it) to bring back just that shelf, no keyboard needed. <kbd>Tab</kbd> over the canvas brings back
what you hid, or hides everything. **Edit > Preferences > Saving & Layouts** has a **Shelves** checkbox for each shelf too.
Which shelves are hidden is saved with your layout.

The **Classic layout** has a title strip and a bar of 16 alphabetical palettes instead of the menu bar, and
a two-row top shelf; the rest is the same. See [The title strip](#the-title-strip-classic-layout) and
[Palettes](#menus-and-palettes).

## Looks and layouts

**Edit > Preferences > Interface > Look** sets how the interface looks and how it is laid out. Neither changes your
models, brushes or shortcuts.

> **Classic layout:** Preferences is not under **Edit** there but its own **Preferences** palette in the palette
> bar (**Edit > Preferences...** opens it too). In both layouts <kbd>Ctrl</kbd>+<kbd>,</kbd> (<kbd>Cmd</kbd>+<kbd>,</kbd>
> on macOS) or <kbd>F3</kbd> > **Preferences** opens it.

**Layout**:

- **SculptForge** (the default for new installs): a status bar along the top with the task menus **File, Edit,
  Sculpt, Paint, Mesh, View, Render** and **Help**, the document name and scene statistics; a one-row top shelf
  (Sculpt/Paint, Draw, Move, Scale, Rotate, Add/Sub, Rgb, Size, Intensity, Dynamic, symmetry). Every palette
  is a section of one menu: **File** (File, Script), **Edit** (Edit, Preferences), **Sculpt** (Brush, Draw &
  Tablet, Stroke, Alpha, Symmetry & Gizmo), **Paint** (Vertex Paint & Color), **Mesh** (Parts & Geometry, which is
  the Tool palette, and Generate 3D), **View** (Display), **Render** (Materials, Gaussian Splats) and **Help**. Pin
  a section to a tray as you would a palette. Brush Lab, Front and the pressure options are under **Sculpt**, the
  Library and the console under **View > Display**, and <kbd>F3</kbd> finds everything.
- **Classic**: the alphabetical palette bar under a title strip, and a two-row top shelf (see [The title
  strip](#the-title-strip-classic-layout) and [Top shelf](#top-shelf)).
  Experienced sculptor? In the welcome shown at the first start, pick the **Classic layout** card or **Coming
  from: Classic sculpting keys** (which also sets the keys).

Switching the layout swaps the shelves for that layout's standard ones; the trays and what is in them stay.

**Look** (the colours and style):

- **Forge Terminal** (the default): tiles with small gaps and thin borders, JetBrains Mono for labels and numbers.
  **Colours** picks the scheme: **Neutral** (the default since 0.10.9: pure grey panels and the orange accent, so
  your model's colours read true), Tokyo Night (the default in 0.10.7 and 0.10.8), Catppuccin Mocha, Gruvbox Dark,
  Nord, Rosé Pine, Kanagawa or Everforest. **Monochrome** is brightness only, no hue anywhere: panels in greys and a
  white accent (a light fill with dark text marks the current tool, the switches that are on and the focus; deletes
  and errors keep their red; masks, face groups and paint stay coloured, they are your data; the Library's active tab, its page buttons, the
  panels' icons and the Command palette's frame and highlighted row use the white accent too). **Match my desktop theme** uses your Omarchy theme's colours when Omarchy
  is installed (Linux; the option shows only then). SculptForge never changes the theme; toggle it again after
  switching themes.
- **Classic**: the dark grey interface with the orange accent that SculptForge had before 0.10.7, now exactly
  neutral grey (red, green and blue equal in every background, panel and frame colour).
- **Phosphor**: green or amber on black, monospace, with optional scanlines and glow on the interface (never on
  the 3D view).
- **Blueprint**: deep blue with cyan and white line work.

**Custom colours** (below the looks): tick it for an accent, a panel and a text colour of your own, in any look and
either layout. Click a swatch to pick; the shelves, buttons, borders and hovers are worked out from the panel and
the text, and deletes and errors keep their red. If the text on the panel is below WCAG AA (4.5:1), or the accent
is below 3:1 (it marks the current tool and the focus), a warning says so; it changes nothing, the choice is yours.
**Reset colours** goes back to Neutral's three. The colours are saved with your preferences and kept while the
option is off. The `ui_look` command takes `custom`, `accent`, `panel` and `text` (`#rrggbb`; quote it in a script, where `5e81ac` alone reads as a number).

**Outlines** (Forge Terminal, Phosphor and Blueprint) sets the panels' borders: **Subtle** (the default: faint
borders, and nothing lights up under the pointer), **Off** (no borders; the gaps alone separate the panels) or
**On** (clear borders, the panel under the pointer a faint step lighter). **Outline opacity** (0-100%, default
100%) fades the borders further into the panels. Hovering a control only gives that control a faint fill, never a
bright border.

**Pop-up colours** sets how pop-ups stand out from the panels. **By role** (the default) gives each kind its own
colour, as a strip across the top, an edge and an icon beside the title, with the surface a step lighter than the
panels: tips and help in blue, the welcome and the quick tour in teal, What's New and the membership cards in the
SculptForge orange, warnings in amber and deletes in red. The title and the icon say the same thing, so the colour is
never the only cue. **Plain** draws pop-ups in the panels' own colours, as before. Nothing moves either way.

**Getting started** (the welcome, no longer shown by itself at the first start) shows three looks to pick from: **Neutral**, **Forge Terminal** (Tokyo Night)
and **Classic layout** (Classic with the palette bar). **Coming from** sets the keys and the layout together:
Classic sculpting keys (the keys and the Classic layout), Blender, Maya or New to sculpting (their keys, the SculptForge layout).
Help > Getting started shows it again.

Choosing Forge Terminal, Phosphor or Blueprint also switches to the SculptForge layout; you can pick the
Classic layout again right after. The look and layout are remembered for the next start on their own, like every
[preference](#saving-preferences-and-layouts).

**Updating from an older version** opens What's New as **New since** the version you last used: the features of
every version you skipped, newest first (the first eight, then "and N more improvements", which opens the What's New
chapter). Help > What's New shows the newest version. It also keeps the look and layout you had. A card, **SculptForge has a new look**,
shows once: **Try it** switches to Forge Terminal with the Neutral colours and the SculptForge layout; **Keep my layout**
changes nothing. Either way, Edit > Preferences > Interface > Look changes it later.

In scripts: `ui_look look=forge scheme=neutral outlines=subtle layout=sculptforge` (or `look=classic layout=classic`).

## Turning AI off

Your art is never uploaded or used for training. AI features run only when you use them and can be turned off.

**Edit > Preferences > AI > Enable AI features** turns off everything AI: **AI Brush** (Brush Lab, where you describe
a brush in words) and **Generate 3D** (image or text to a model) leave the shelves, menus and the command palette,
their commands leave scripts, `sculptforge-cli` and the MCP tool list, and SculptForge makes no AI network calls. The
offline image tools (**Relief**, **Inflate**, **Stamp**) and the MCP server stay.

The first-run welcome asks the same question. The choice is saved at once; turn it back on the same way, or search the
command palette for "Enable AI".

Studios can turn it off for everyone with the environment variable `SF_AI=off` (or start with `--no-ai`); the
setting is then locked. See [Studios](studios.md#environment-variables).

## What leaves your computer

Your sculpt never does. [Show SculptForge on Discord](discord.md), when on, tells the Discord app
on this computer only that you're sculpting, painting or idle; Discord shows it on your profile. An AI feature sends only the request below, only when you press its button. The first time a
service on someone else's computer would receive anything, the panel says what is sent, to which address and who pays,
and nothing goes until you press **Allow and generate** (**Allow and create** in the AI Brush), asked once per service.

**Use local instead** switches to a model on this computer when one is running (Ollama or LM Studio for brushes,
ComfyUI for 3D); otherwise **Set up local** shows how. **Edit > Preferences > AI > Online AI services** lists each
service as **Allowed** or **Asks first**, with **Revoke** or **Allow**. An AI tool's **Allow this AI step?** dialog
shows the same host and who pays, and allowing the step allows the service too. Models on this computer (`localhost`, `127.0.0.1`) never
ask.

| You use | Sent | To | Who pays |
|---|---|---|---|
| AI Brush, **Free** (the default) | Your brush description and the current brush settings | Pollinations.ai (`text.pollinations.ai`); a running Ollama on this computer if it can't be reached | Pollinations (free, rate limited), no account |
| AI Brush, Anthropic, OpenAI or OpenRouter | The same text | `api.anthropic.com`, `api.openai.com` or `openrouter.ai` | You, on your own key |
| AI Brush, Ollama, LM Studio, llama.cpp, vLLM | The same text | This computer (or the server address you typed) | Nobody / your server |
| Generate 3D, **Hugging Face** (the default) | The picture (framed, at most 1024 px) or your text | The model author's Space, for example `tencent-hunyuan3d-2-1.hf.space` | Hugging Face's free shared GPUs (a daily allowance) |
| Generate 3D, fal.ai, Meshy, Hyper3D, Tripo | The picture or your text | `queue.fal.run`, `api.meshy.ai`, `api.hyper3d.com` or `openapi.tripo3d.ai` | You, per generation, on your own key |
| Generate 3D, ComfyUI | The picture or your text | Your ComfyUI (this computer by default) | Your own GPU |
| Generate 3D, your command, Offline blockout | Nothing | Stays on this computer | - |
| Connect an AI tool (MCP) | Nothing from SculptForge | Your AI tool talks to SculptForge on this computer | Your tool |

SculptForge has no servers of its own and no telemetry: no request goes through us, and no key of ours is used.
Studios can pre-allow the services their policy lists, or forbid the rest (see
[IT deployment](studios.md#ai-providers)).

## The menu bar

From left to right:

- **SculptForge** and the task menus **File, Edit, Sculpt, Paint, Mesh, View, Render, Help**. Click a menu to
  open it: its sections are listed down the left (for example **Sculpt** has Brush, Draw & Tablet, Stroke,
  Alpha and Symmetry & Gizmo) and the chosen one opens beside them. See [Menus and palettes](#menus-and-palettes).
- **The status message**: the result of the last command or action. Errors show in red for a few seconds.
- **Mode** (SCULPT, PAINT, MOVE...), the active **brush**, the **file name** (`*` after it means unsaved
  changes), the **triangle** count of the scene and the **frame rate**. On a narrow window the least important
  of these are left out.
- **1**, **2**, **3**: the layout presets (see [Layout presets](#layout-presets)).
- **Search** (<kbd>F3</kbd>): opens the [command palette](#the-command-palette).
- **Minimize** and **Close** at the far right. Close asks to save changes first, as
  <kbd>Ctrl</kbd>+<kbd>Q</kbd> does.

## The title strip (Classic layout)

In the Classic layout the top edge is a title strip instead, with the palette bar under it. From left to
right:

- **SculptForge** and the **document name** ("Untitled" until you save). A `*` after the name means there are
  unsaved changes; click the name to save (<kbd>Ctrl</kbd>+<kbd>S</kbd>).
- **Scene statistics**: vertices and triangles across all Parts, the active Part and its position
  ("Part Body (2/5)"), the active sculpt layer ("Layer Base" when you sculpt the base mesh), the number of
  Gaussian splats when a capture is loaded, and the frame rate.
- **The status message**: the result of the last command or action. Errors show in red for a few seconds.
  Point at a long message to read all of it.
- **Snapshot**: saves a timestamped copy of the whole scene to your library without touching your project
  file (see [Projects, autosave and snapshots](projects.md)).
- **1**, **2**, **3**: the layout presets (see [Layout presets](#layout-presets)).
- **Menus**: shows or hides the palette bar.
- **Search** (<kbd>F3</kbd>): opens the [command palette](#the-command-palette).
- **Minimize** and **Close** at the far right. Close asks to save changes first, as
  <kbd>Ctrl</kbd>+<kbd>Q</kbd> does.

## Menus and palettes

Every function in SculptForge lives in one of 16 palettes. In the SculptForge layout each palette is a section of one
task menu (the table below); in the Classic layout the palettes sit side by side in the palette bar.

Either way, click the name and the palette drops down under it. Click another name to switch, or press
<kbd>Esc</kbd> or click outside to close it.

![The Sculpt menu open on its Stroke section](images/palette-dropdown.jpg)

Menu paths in this guide name what you click in the SculptForge layout: **Edit > Preferences > Input** is the **Edit**
menu, its **Preferences** section, then the **Input** sub-palette. **File** and **Edit** have a section of the same
name, which paths leave out (**File > Save**).

Paths starting with **Tool** are in the Tool panel in the right tray, in both layouts (it is also
**Mesh > Parts & Geometry**). In the Classic layout, drop the menu: **Edit > Preferences > Input** is **Input** in the
palette named **Preferences**, and **Sculpt > Stroke** is the palette named **Stroke**.

In the Classic layout, the palette bar lists **File** and **Edit** first and **Help** last, where other
desktop applications put them, and the rest in alphabetical order. If you prefer strict A to Z order,
turn on **Edit > Preferences > Interface > Palettes strictly A-Z (strict order)**.

| Palette | In the SculptForge layout | What's in it |
|---|---|---|
| **File** | File | New Sphere, New Plane, Open, Open Recent, Save, Save As, autosave interval, Import and every export (OBJ, GLB, LOD chain, USD/USDZ, FBX for Unreal, Send to Unreal, splats), Bridge, Quit |
| **Edit** | Edit | Undo and Redo (with the name of the step), Paste brush |
| **Alpha** | Sculpt > Alpha | The brush alphas: Round, Square, Noise and twelve patterns (Pores, Cracks, Scales...), images from your library, Load image, Invert loaded image |
| **Brush** | Sculpt > Brush | AI Brush (Brush Lab), Community brushes, Paste brush, your custom brushes, Front faces only, Invert (Alt), the recipe editor for a custom brush, and every brush as a thumbnail grid with a filter |
| **Color** | Paint | The Paint brush, RGB while sculpting, the paint colour and swatches, Fill, Fill masked, Cavity, Clear, Line Gradient, Show vertex paint |
| **Draw** | Sculpt > Draw & Tablet | Size, Intensity, Colour intensity, Falloff, Sculpt/Paint, Add/Sub, Rgb, Front, and the tablet options (Pressure > strength, Pressure > size) with a pen readout |
| **Generate** | Mesh > Generate 3D (Mesh > From Image while Edit > Preferences > AI is off) | Generate 3D (image or text to 3D), Relief, Inflate and Stamp from an image, and the AI brush provider settings; with AI off only Relief, Inflate and Stamp |
| **Material** | Render > Materials | The Lit Sphere materials (Soft Clay, the default, first), your own (**Load Lit Sphere...**) and Studio, for the scene or the active Part alone (**Scene | This Part**), Base colour, Smooth / Flat shading for the scene and the active Part |
| **Preferences** | Edit > Preferences | Config, Interface, Input, Hotkeys, Display, Library, Tablet, Performance, Updates and Autosave sub-palettes (see [Customizing the interface](#customizing-the-interface)) |
| **Render** | View | Wireframe, Show Mesh, Show Vertex Paint, Show Mask, Show Face Groups, Floor grid, Floor grid at Y=0, Show symmetry line, Show Splats, Background, Frame, Fullscreen |
| **Script** | File > Script | Console, Run script file, Copy session as script, Clear console |
| **Splats** | Render > Gaussian Splats | Gaussian splat tools: show, flip, turn, fit, clean floaters, Make sculptable, sculpt to splats, save, clear |
| **Stroke** | Sculpt > Stroke | The stroke types (Dots, Drag Stamp, Spray, Lazy Stroke) and their settings |
| **Tool** | Mesh > Parts & Geometry, and the right tray | The active Part with Open, Save, Import and Export (a list of the export formats), and its sub-palettes in the order you work: Parts, Forge Spheres, Tube, Geometry, Remesh, Reshape, Cut, Layers, Facial Shapes, Masking, Face Groups, Visibility, Selection Sets, Paint Layers, Texture Image, Bake, Export and Viewport Look |
| **Transform** | Sculpt > Symmetry & Gizmo | Draw, Move, Scale and Rotate (the [Gizmo](gizmo.md) with its pivot, axes, options and numeric entry), Symmetry X, Y and Z, Frame, Solo, Wire |
| **Help** | Help | Controls, User Guide, What's New, Command palette, Website & documentation, Report a problem, Support SculptForge..., About SculptForge (a System block with the version, OS, graphics card and driver, CPU and RAM and a **Copy system info** button for bug reports, licences, the credits, and SourceForge's Rising Star badge, which opens SculptForge's page there) |

### Sub-palettes

Large palettes are divided into **sub-palettes**: headers you click to open or close. The Tool palette is the main
example (Part, Layers, Geometry and so on).

By default opening one sub-palette closes the others in the same palette, which keeps the palette short.
**Shift**+click a header to open it without closing the others, or turn off
**Edit > Preferences > Interface > One sub-palette open**.

## Trays

The trays are columns at the far left and far right of the window where palettes stay open while you work. The
right tray is open by default and holds the **Tool** palette; the left tray starts closed and empty.

- **Put a palette in a tray**: open it from its menu (or the palette bar) and click the tray icon at the left of its header.
  It goes into the right tray; **Shift**+click the icon to put it in the left tray. You can also drag the icon
  onto a tray.
- **Take it out again**: click the tray icon in its header inside the tray. The palette returns to its menu, and a note at the
  bottom of the 3D view ("Material left the tray") has an **Undo** button that puts it back where it was; it goes away by
  itself after a few seconds.
- **Collapse it in place**: click its title (or the arrow at the right of the header).
- **Find it**: a palette that is in a tray shows a tray icon beside its name in its menu (in the palette bar of
  the Classic layout, its name in the accent colour). Clicking the name
  scrolls the tray to the palette and flashes its header.
- **Open or close a tray**: click its divider, the thin strip with a grip between the tray and the shelves.
  **Drag** the divider (five dots) to make the tray wider or narrower: it keeps the width you let go at (between Compact, 240 pixels, and Full, 480 pixels),
  also after a restart, and a tray dragged narrower than Compact folds away. The divider follows the tray's side, in the
  left-handed layout too. On a phone or a tablet held upright the tray is a
  sheet along the bottom: drag the dots above it up or down for Compact or Full height, or down to fold it. The tray's
  line on the edge of the model (the lower half, see Edges below) does the same as its divider.

![The Stroke palette kept in the right tray, under the Tool panel](images/palette-tray.jpg)

When a tray holds several palettes, **Edit > Preferences > Interface > Auto collapse left tray** (on by default) and
**Auto collapse right tray** (off by default) collapse the other palettes when the one you open would not fit.

When you open a Gaussian splat capture, **Render > Gaussian Splats** moves into the right tray by itself.

> **Note:** on a window narrower than 1280 pixels (at 100% UI scale) the right tray folds away and palettes
> open as drop-downs only. The left-shelf tiles get smaller and the bottom shelf scrolls sideways with the
> mouse wheel.

## Benches

A **Bench** is a layout for one stage of your work: its own trays, shelves and Tool sections. The **Bench tabs** under the
menu bar switch between them with one click (or **Ctrl+1** to **Ctrl+5**). Your model, brush, mask, selection, camera and
Undo history never change when you switch; only the panels around the 3D view do.

| Bench | What its trays and shelves hold |
|---|---|
| **Sculpt** | The standard layout. A new install shows a short Tool list (Parts, Layers, Geometry, Remesh, Masking, Visibility, Reshape) |
| **Paint** | Color and the paint sections (Paint Layers, Texture Image, Bake); turns Paint mode on |
| **Pose** | Masking, Stored Masks, Reshape, Morph, Selection Sets and Transform, with Move brushes on the shelf |
| **Topology** | Remesh, Geometry, Polygon, Face Groups, Cut and Tube |
| **Render** | Material, Render, Viewport Look, Bake and Export; no brush shelf |

Nothing is ever removed: every Tool section stays in the **Mesh** menu and in search (**F3**). A shortened Tool palette ends
with a **More sections** row that shows every section on this Bench.

- **Change a Bench**: work as usual. Whatever you change while on a Bench (a palette dragged into a tray, a shelf button,
  an open section) belongs to that Bench and is saved with it.
- **Leave a section out**: right-click a Tool section's header in a tray and pick **Hide on this Bench**. **Show all
  sections** in the same menu brings every one back.
- **Your own Bench**: the **+** at the end of the tabs makes a copy of the Bench you are on (**New Bench from this one**) or
  one whose trays show every tool (**New Bench with every tool**).
- **Rename, duplicate, reset or share**: click the active tab again (or right-click any tab). **Reset this Bench** puts it
  back as it came, and **Undo last reset** brings back the one you had. **Save Bench as file...** writes a `.sfbench` file
  that someone else opens with **+ > Open Bench file...**.
- **Hide the tabs**: pick **Hide the Bench tabs** in a tab's menu; **View > Bench tabs** shows them again. Ctrl+number
  still switches.

> **Classic layout:** (palette bar under the title strip, no View menu) the **Render** palette holds the same controls under
> **Benches**: one button per Bench, **Bench tabs**, **New Bench**, **Reset this Bench** and **Save Bench as file...**.
> While the tabs are hidden, a switch shows **Bench: Sculpt** (or the Bench you picked) in the title strip; click it for the
> list of Benches and **Bench tabs**. **F3**, then "Bench", finds every one of them, and **Ctrl+1** to **Ctrl+5**
> switch from anywhere. With the tabs on they sit under the palette bar, as in the SculptForge layout.

On a phone, or a window shorter or narrower than the tabs need, a single Bench button in the menu bar opens the same list.

## My Panel

**My Panel** is a panel you build yourself, out of the buttons and sections you use most. It is in the **Edit** menu
(**Edit > My Panel...**; the Classic layout's palette bar shows it once it holds something or sits in a tray), and it
works like any other palette: put it in a tray, or open it in a window of its own for a second monitor.

- **Add a button, a control or a whole section**: hold <kbd>Alt</kbd> and drag it from any palette (or a shelf) into
  My Panel. The same drag onto a shelf puts the button or control there instead (see [The shelves](#the-shelves)). A section keeps all its controls, live, so **Masking** or **Geometry** can sit next to the three buttons
  you press all day. A line shows where it will land.
- **One control on its own**: any slider, checkbox, choice or readout comes by itself the same way: hold <kbd>Alt</kbd>
  and drag **Backface culling** (Tool > Viewport Look), the brush **Size** slider (Draw), the triangle count at the top of
  the Tool palette, or **Orbit around the pointer** (Edit > Preferences > Input). It stays the palette's own control, live: a
  change in My Panel is a change everywhere. While <kbd>Alt</kbd> is held a slider is picked up, not changed. A control
  its palette shows only sometimes (the Levels line of a Part without levels) shows as its dim name until it is back.
- **On a tablet**: long-press a button, a control or a section's title (finger or pen held still for half a second), lift, and
  choose **Add to My Panel**. It goes to the end of the panel. A slider is the exception, and so are the light ball and the colour field: a finger on one is always dragging it, so it does not
  take a long press. With a mouse, right-click the control for the same menu.
- **Reorder**: hold <kbd>Alt</kbd> and drag an entry to a new place in My Panel.
- **Take one out**: drag it out of My Panel (still holding <kbd>Alt</kbd>) and let go anywhere else, or right-click it
  and choose **Remove** *name* **from My Panel** (it names the item, such as *Remove Create cube from My Panel*).
- **Fold a section** in My Panel by clicking its title. This does not change the same section in its own palette.
- **Open it where you are working**: press <kbd>F4</kbd> (change the key in **Edit > Preferences > Hotkeys**, the action is
  **My Panel**). My Panel appears at the cursor in a window you can resize by its edges (the size is kept); press the key
  again or <kbd>Esc</kbd> to close it. With My Panel in a window of its own, the key brings that window up.
- **Settings** (the **Settings** button at the bottom of My Panel):
  - **Layout**: **Stacked** (the default) fills each line with buttons, one after the other. **Free grid** puts every button in
    a cell of a grid: hold <kbd>Alt</kbd> and drop one on any cell, empty cells and rows stay empty, and a section or a control
    takes a row of its own. **Button width** (Narrow, Medium, Wide) sets the cell size, and **Close gaps** moves the rows up
    so no row is empty. Going back to **Stacked** keeps the order the grid had.
  - **The key opens it as**: **A window** (the default) or **A popup**. A popup appears at the cursor like the Quick Menu (Space):
    hold the key and let go to close it, or tap the key and it stays until you press a button in it, click outside it or press
    <kbd>Esc</kbd>.

However My Panel is open (its key, the Edit menu, a tray, or a window of its own), hold <kbd>Alt</kbd> and drag an
entry onto it. In a window of its own the entry lands where you let go of it; drag within that window to reorder.
What is in My Panel is saved with your layout (**Edit > Preferences > Saving & Layouts**), and **Reset panels and shelves** empties it (**Undo last reset** brings it back).

## The shelves

Shelves surround the canvas and hold the controls you use all the time. Point at anything with <kbd>Ctrl</kbd>
held to see what it does. **Any control from any palette can go on a shelf**: hold <kbd>Alt</kbd> and drag a checkbox,
slider, choice, readout or button (**Backface culling**, the brush **Size**, **Orbit around the pointer** from
Edit > Preferences > Input, **Subdivide**) onto the shelf you want; an orange line shows where it lands. It stays the
palette's own control, live. On a tablet, with no keyboard: **long-press** a control (hold a finger or the pen still on it for half a
second; a ring shows it took), lift, and pick **Add to the top shelf** (or left, right, bottom) from the small menu (not a slider: a
touch on one is always a drag); with a mouse, right-click the control. Right-click an item on a shelf for **Remove from shelf**; see [Customizing the
interface](#customizing-the-interface) to move items around.

### Top shelf

- **Sculpt** / **Paint** (<kbd>P</kbd>): brushes change the shape, or paint colour without sculpting.
- **Draw**, **Move**, **Scale**, **Rotate** (<kbd>Q</kbd> <kbd>W</kbd> <kbd>E</kbd> <kbd>R</kbd>): sculpt, or
  move, scale and rotate the Part with the [Gizmo](gizmo.md).
- **Add** / **Sub**: brushes add to or subtract from the surface. Holding <kbd>Alt</kbd> flips it for one
  stroke.
- **Rgb**: sculpt brushes paint the colour at the same time.
- **Size**: the brush radius in screen pixels (2 to 800). While you drag it, the brush ring shows on the model at the
  new size, where the cursor last was (or in the middle of the view), and fades out when you let go.
- **Intensity**: how strongly each dab changes the surface (1 to 100). While <kbd>Shift</kbd> is held it shows
  Smooth's own value.
- **Dynamic**: [dynamic topology](dynamic-topology.md), with its **Detail** slider while it is on.
- **X**, **Y**, **Z**: symmetry across each axis (<kbd>X</kbd> toggles X); **R** is radial symmetry.

The Classic layout's top shelf has two rows: **Library** (<kbd>,</kbd>), Sculpt/Paint, Add/Sub, Rgb, Size
and Intensity on the first; **AI Brush**, **Front**, symmetry, **Pressure > Strength** and **Pressure >
Size**, and the **ActiveTris / TotalTris** count on the second. In the SculptForge layout these are in the
**Sculpt** menu (AI Brush, Front, pressure) and **View** menu (Library).

Size and Intensity are sliders with the label inside: drag along them, or double-click (or
<kbd>Ctrl</kbd>+click; a pen's double-tap too) to type a value. This works on every slider and drag number in the
panels, the top bar and Brush Lab: <kbd>Enter</kbd> applies, <kbd>Esc</kbd> cancels, <kbd>Tab</kbd> goes on to the next
field, and a number past the slider's ends is moved to the end.

To put a slider or drag number back to its default, right-click it and choose **Reset to default**. The menu shows on
every control that has one standard value (Size, Intensity, Falloff, the preferences and most panel settings), in both
layouts; a control with no single default, such as one that reads a Part's own setting, has no menu.

### Left shelf

Four large tiles, each showing the current choice. Click one to open its [pop-up picker](#pop-up-pickers):

- **Brush**: the active brush, with a rendered preview.
- **Stroke**: Dots, Drag Stamp, Spray or Lazy Stroke.
- **Alpha**: the brush's stamp shape.
- **Material**: how the model is shaded in the view.

Under them is the **colour picker** for vertex paint (a saturation/value square and a hue strip), two swatches and **Fill**, which fills the
unmasked area with the main colour.

### Right shelf

- **Undo** and **Redo** (<kbd>Ctrl</kbd>+<kbd>Z</kbd>, <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd>): greyed out when
  there is nothing to undo or redo. A layout you customised before they were added gets them at the top (and the
  view toggles below Rotate and Paint).
- **Frame** (<kbd>F</kbd>): fits the model in the view.
- **Move**, **Zoom**, **Rotate**: drag on these buttons to pan, zoom and orbit the view.
- **Turn**: rotation drags turn the model upright like a turntable (on) or freely (off), as **View > Orbit
  lock** sets it.
- **Ortho** (<kbd>Numpad 5</kbd>): an orthographic view (on) or perspective (off).
- **Floor**: the floor grid under the model, as **View > Floor grid**.
- In a window too short for all of them, Turn, Ortho, Floor, Flat and Unlit fold into one **View** button: click it for
  their list.
- **Wire** (<kbd>Shift</kbd>+<kbd>F</kbd>): shows the mesh's polygons: quads as quads, triangles as triangles.
- **Groups**: colours each face group.
- **Mask** (<kbd>Ctrl</kbd>+<kbd>H</kbd>): shows or hides the mask's darkening (on by default). Hiding it keeps
  the mask, which still protects the surface.
- **Paint**: shows vertex paint colours (on by default).
- **Flat**: flat shading, every polygon its own face (on), or smooth shading (off), as **Render > Materials > Smooth | Flat**.
- **Unlit** (<kbd>Alt</kbd>+<kbd>L</kbd>, **Render > Materials > Unlit**, or in the **View** list when the shelf is folded; not a default shelf button, but Customize can add one): the base colour alone, with no lighting, Lit Sphere or PBR shading, so vertex
  paint, texture paint and PBR base colour read exactly as stored. The mask tint and **Wire** still draw. The status
  bar shows **Unlit** while it is on. Saved with the project (a new session starts shaded); `set_unlit on=true`
  from a script. Suggested by @nagdav853.
- **Solo**: shows only the active Part (available with two or more Parts).
- **Splats**: shows or hides a Gaussian splat capture (only shown while one is loaded).

Options that are on are highlighted; a filled button in the accent colour marks only the current tool or mode. See [Navigating the view](navigation.md) for the camera.

### Bottom shelf

A row of quick brushes: Standard, Clay, Clay Block, Sharp Crease, Move, Smooth, Inflate, Pinch, Flatten,
Crease, Trim, Tendril, Layer, Nudge and Paint. The small digit in a tile's corner is its shortcut
(<kbd>1</kbd> to <kbd>9</kbd> and <kbd>0</kbd> select the first ten built-in brushes, <kbd>P</kbd> is Paint).
The active brush is outlined in the accent colour.

![The bottom shelf of quick brushes](images/bottom-shelf.jpg)

- **Add a brush**: click **+** at the end of the shelf and pick any brush, built-in or one of your own. Or
  right-click a brush in the brush picker and choose **Add to bottom shelf**. Custom brushes show a small
  sparkle in the corner.
- **Remove a brush**: right-click its tile and choose **Remove from shelf**.
- **Bigger or smaller tiles**: right-click any brush on the shelf and choose **Tile size**: Small, Medium (the
  default) or Large. The same setting is in **Edit > Preferences > Interface > Shelf tiles**. Small leaves the most
  room for the model on a laptop screen.
- **A key for any brush on the shelf**: hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd>, click its tile, then press the key.
  Custom and pack brushes show their key in the top-right corner.
- **Brush sets**: keep the shelf as it is now, with the keys of its brushes, as a named set (Wood, Metal,
  Stone...): **Sculpt > Brush > Brush set > Save**, or right-click the shelf and choose **Brush set > Save Shelf as Brush
  Set...**. Pick a set from either menu, or type **Brush Set** in the command palette (<kbd>F3</kbd>), to swap the
  whole shelf and its keys in one step. The set you switched to comes back the next time you start SculptForge.
  Sets are saved in your brush library (a `sets` folder next to your brushes); deleting a set leaves the brushes
  and the shelf as they are.

## Pop-up pickers

Pickers are pop-up grids of thumbnails. They open beside the left-shelf tile you click, or under the mouse when you
use a key.

They close when you pick something, press <kbd>Esc</kbd> or click elsewhere. Pointing at a tile for a moment shows
**help box**: a large preview and a description.

### Brush picker

Press <kbd>B</kbd> (or click the Brush tile). The picker shows a **Recent** row, then **Built-in**, **Custom**
(your brushes and Brush Lab creations) and **Library** (`.sfbrush` files in your library that aren't loaded
yet; picking one loads it).

![The brush picker after pressing B and typing S](images/brush-picker.jpg)

Choose a brush with the keyboard:

1. Press <kbd>B</kbd>.
2. Type the first letter of the brush. Only the brushes starting with that letter stay, and each shows an
   orange letter: the next key that tells it apart.
3. Press that orange letter to pick the brush. For example <kbd>B</kbd> <kbd>S</kbd> <kbd>T</kbd> picks
   Standard.

<kbd>Backspace</kbd> takes back a letter and <kbd>Enter</kbd> picks the first match. If no name starts with
what you typed, the picker falls back to names that contain it. The letter chips along the top (with a count
for each letter) filter by a click as well.

Right-click a brush for **Add to bottom shelf** and, for custom brushes, **Copy brush code**, **Rename...**,
**Save as .sfbrush...**, **Delete...** and **Reveal in folder** (see [Brush Lab and sharing
brushes](brush-lab.md)).

### Stroke, Alpha and Material pickers

- **Stroke** (click the Stroke tile): Dots, Drag Stamp, Spray and Lazy Stroke, with Scatter for Spray, Steady
  Stroke (and its radius) and Precision Intensity. See [Sculpting and brushes](sculpting.md).
- **Alpha** (click the Alpha tile): Round, Square, Noise and the twelve built-in patterns (Pores, Cracks, Scales,
  Rivets, Stitches, Fabric Weave, Bark, Rock Strata, Wrinkles, Skin Folds, Hair Strands, Dot Grid), the image alpha you loaded, images in your
  library's Alphas folder, **Load image...** and **Invert loaded image**.
- **Material** (<kbd>M</kbd>, or click the Material tile): the Lit Spheres and Studio. Point at a material to
  preview it on the model; click to keep it. Closing the picker without clicking puts the old material back.
  See [Vertex Paint and materials](vertex-paint.md).

### Sliders at the cursor and the Quick Menu

Press <kbd>S</kbd> for a Size slider under the mouse, <kbd>U</kbd> for Intensity, <kbd>I</kbd> for Colour intensity or
<kbd>O</kbd> for Falloff. Drag the slider, or type a number and press <kbd>Enter</kbd> (<kbd>Esc</kbd> cancels). The
pop-up closes when you release the slider.

<kbd>[</kbd> and <kbd>]</kbd> make the brush 10% smaller or larger at any time. <kbd>Space</kbd> (or a right click on
the canvas) opens the Quick Menu with all of them and the brush, stroke, alpha and material (see [The Quick
Menu](sculpting.md#the-quick-menu)).

## The Library

The Library is a strip of thumbnails across the top of the canvas for browsing everything you can load. Press
<kbd>,</kbd> (comma) or click **Library** on the top shelf to show or hide it. Its edge toward the model is a
thin line: click it to close the Library, drag it to make the strip taller or shorter (it settles on one to four rows of
thumbnails). Closed, the Library leaves the same line on its edge of the model: click it, or drag it out, to open it.
<kbd>Esc</kbd> and the **x** at the right end of its header close it too. In the 2027 layout the Tool Shelf on the left starts
below the open Library, so none of its tools hide under it. It opens on its own at start-up (see [Preferences](#interface-preferences)).

![The Library on the Tool tab](images/library.jpg)

| Tab | Shows | Double-click (a click for brushes, alphas and materials) |
|---|---|---|
| **Project** | Projects (`.sfproj`) in your library and recently opened projects | Open the project |
| **Tool** | Sphere, Plane and Cube, and model files in your library | Open (replaces the scene) |
| **Brush** | Every brush: built-in, custom and `.sfbrush` files, and the VDM brushes (built-in ones too) | Select or load the brush (one click) |
| **Alpha** | Round, Square, Noise, the twelve built-in patterns and images in your Alphas folder | Use as the brush alpha (one click) |
| **Material** | The Lit Spheres (your own included) and Studio | Use the material (one click) |
| **Image** | Reference images in your library | A menu: Generate 3D, relief, inflate, project onto the model, use as alpha |
| **Splats** | Gaussian splat captures (`.ply`, `.splat`) | Open the capture as a reference |
| **Snapshots** | The autosave and your snapshots, newest first | Open it |
| **Recent** | Recently opened files of every kind | Open it |

Working with the strip:

- **Shift+drag** a model or primitive onto the model to stand it there as a new Part, or click it and press
  **Place on model** (also **Shift+double-click**) to drag it on as an [Insert brush](parts.md#placing-a-model-from-the-library).
  **Append as Part** in the right-click menu adds it beside the scene.
- Drag sideways (or use the mouse wheel) to scroll through the strip. A drag of more than a few pixels scrubs,
  so a plain click still selects (and uses a brush, alpha or material).
- Drag a tile down out of the Library onto the canvas to load it, like a double-click. With Shift, over the
  model, it is placed there instead; beside the model it is appended.
- Folders open with a double-click; the first tile inside a folder goes back up. The arrows at the top go back
  and forward through tabs and folders, and the breadcrumb shows where you are.
- Type in **Filter** to show only items whose names contain the text.
- Choose **1** to **4** rows of thumbnails.
- Drag the strip's edge toward the canvas to make the thumbnails bigger or smaller (48 to 128 px; 64 by default).
- **Open folder...** adds a folder of your own to the root of every tab.
- On the Snapshots tab, **Save now** takes a snapshot.
- The **x** at the right end of the header, or <kbd>Esc</kbd>, closes the Library (while you type in Filter,
  <kbd>Esc</kbd> first leaves the field). The **x** stays on screen on small displays such as 1280x720.
- Right-click a tile for **Open**, **Append as Part**, the image actions, **Show in file manager** and
  **Refresh thumbnail**.

At the root of the Tool and Image tabs is a **Built-in** folder (the models and images that ship with
SculptForge, such as the demo lion head), and the Project, Tool, Brush, Alpha, Image and Splats tabs have a
**User** folder, your library folder (**Documents/SculptForge** by default). To use a different library folder,
choose it in **Edit > Preferences > Library > Library folder**.

## Getting help on anything

### Ctrl-hover help

Hold <kbd>Ctrl</kbd> and point at any button, slider, tile or shelf item. A box shows the item's name, its
shortcut as keycaps, what it does, where it lives (for example "Tool > Geometry") and the script command it
runs.

![Ctrl-hover help on the Subdivide button](images/ctrl-help.jpg)

Hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> instead to see the **scripting reference** for items that run a command:
the command's usage line and each parameter with its type and description. This is the same information the
console, `sculptforge-cli` and AI agents use.

Without <kbd>Ctrl</kbd>, a button or slider that has a key shows its name and the key after a short delay, like
**Size (S)** (**Edit > Preferences > Interface > Tooltip delay**). It is your own key: rebind it in **Hotkeys** or
switch the input style and the tooltip follows; a control with no key shows no parentheses. Icon-only buttons and labels
that don't fit show their name the same way. Turn Ctrl-hover help off with **Edit > Preferences > Interface > Ctrl+hover
help**, and make the box more or less see-through with **Help box opacity**.

### The Controls sheet

Press <kbd>F1</kbd> (or **Help > Controls**) for the **Controls** window. The **Keyboard** tab lists every action that
has a shortcut, grouped by palette and generated from the actions themselves, so it always shows your current keys.
The **Mouse & pen** tab lists the gestures.

Type in the filter field to search both. Double-click a row on the Keyboard tab to give that action a new key.

### This guide

**Help > User Guide** (<kbd>Shift</kbd>+<kbd>F1</kbd>) opens this guide in its own window: the contents on
the left (the open chapter lists its sections), the chapter on the right, and links between chapters.

![The User Guide window on the Masking chapter](images/user-guide.jpg)

- **Search:** type in the search box (<kbd>Ctrl</kbd>+<kbd>F</kbd>) to find every section that mentions all
  of your words. Click a result to jump there; the words are marked on the page. <kbd>Esc</kbd> clears it.
- **Back and forward:** the arrow buttons, <kbd>Alt</kbd>+<kbd>Left</kbd> / <kbd>Alt</kbd>+<kbd>Right</kbd>,
  or the back and forward buttons of your mouse.
- **From any control:** while Ctrl-hover help is showing, press <kbd>F1</kbd> (keep <kbd>Ctrl</kbd> held) to
  open the chapter about that control. The help box shows which chapter it is ("Learn more: ...").
- **Code blocks** have a **Copy** button, and **Open in browser** shows the same page on the SculptForge
  website.

The guide is built into SculptForge, so it works offline and always matches your version.

## Search help

Lost? Right-click the model and type in the **Search help** box at the top of the menu, or open **Help > Search help**
(<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>/</kbd>, <kbd>Cmd</kbd>+<kbd>Shift</kbd>+<kbd>/</kbd> on a Mac). Say what you want in your own
words, such as "make it smoother", "lost my model" or "export for 3D print", and the box lists up to eight answers:
the control, where it lives in the menus, its key in the key style you use, and the guide section that explains it.
**Show me** opens the panel and flashes the control; **Do it** runs a harmless one-step command (Undo, Frame model,
Save) right there; **Open guide** jumps to the exact section. Arrow keys and <kbd>Enter</kbd> work too, **Back to menu**
brings the normal menu back, and nothing is sent anywhere: the search uses only what is installed with SculptForge, in
the language of the interface (English words find things as well). The same search is the console command
`help_search query=...`.

Shortcuts written with a punctuation key, like <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>/</kbd>, match the character the key types on your keyboard layout (on a Russian layout that is the backslash key with Shift), and menus show the keys to press.

## The command palette

Press <kbd>F3</kbd> (or <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>P</kbd>, or click **Search** at the top right)
to find any action or command by name and run it. It opens at the top centre of the canvas.

![The command palette searching for subdivide](images/command-palette.jpg)

- Type part of a name, a palette or a word from the description. The search is forgiving: letters in order are
  enough ("sbdv" finds Subdivide), and every word you type must match somewhere.
- Each row shows the action, its palette and its shortcut.
- <kbd>Up</kbd> and <kbd>Down</kbd> (or <kbd>Page Up</kbd> and <kbd>Page Down</kbd>) choose a row,
  <kbd>Enter</kbd> runs it and <kbd>Esc</kbd> closes the palette.
- With nothing typed, the palette lists the actions you used most recently.
- Commands with a required parameter (for example `image_relief path=`) open in the console with the name
  already typed. Other commands run with their default values; <kbd>Shift</kbd>+<kbd>Enter</kbd> sends a
  command with parameters to the console instead, so you can set them first.

Everything scriptable is in the command palette, including commands that have no button in the interface.

### Say what you want

You can also just type what you want, in plain words. The first row says what <kbd>Enter</kbd> will do before it
does it, and nothing runs until you press <kbd>Enter</kbd>.

| Type | What happens |
|---|---|
| `clay 40` | Picks the Clay brush and sets its size to 40. `clay 40 30%` also sets its intensity to 30%. |
| `intensity 30`, `size 40` | Sets that one number. A number past the end of the slider is moved to the end. |
| `mirror x`, `symmetry off`, `wireframe on` | Flips or sets a switch. `on` and `off` only change it when it is not already so. |
| `remesh 200k` | Voxel Remesh to about 200 000 triangles. `remesh 300` is 300 voxels across. |
| `hide all but head`, `show all`, `isolate body` | Shows and hides Parts by name. |
| `ortho`, `turntable` | A plain action name, as before. |

- It forgives typos (`smoth`, `wirefrmae`) and understands other names for things (`no perspective` finds
  Orthographic). Names work in every interface language, with or without accents, and numbers may be written
  `40`, `40px`, `30%`, `200k` or `1.5m`.
- A word that means nothing here is just a normal search, so nothing odd runs.
- The result line at the bottom shows the shortcut for what you ran, so the next time it is one key.
- <kbd>Up</kbd> in an empty field brings back the last command you ran (the last 50 are kept, also
  when you restart); <kbd>Up</kbd> again goes further back and <kbd>Down</kbd> returns. <kbd>Enter</kbd> runs it again.
- It never goes online, and it only runs what the buttons and menus already run.

## The console

Press <kbd>`</kbd> (the backtick key, left of <kbd>1</kbd> on US keyboards) to open the console, a strip
between the canvas and the bottom shelf. It works:

- Every command you run, from a button, a key, the command palette, a script or an AI agent, appears as a
  script line followed by its result. Errors show in red.
- Type a command and press <kbd>Enter</kbd>: for example `remesh resolution=200` or `subdivide; decimate
  ratio=0.5`. <kbd>Tab</kbd> completes command and parameter names, <kbd>Up</kbd> and <kbd>Down</kbd> recall
  earlier lines, and `help` (or `help remesh`) explains commands.
- Drag the console's top edge to make it taller or shorter.
- **File > Script** has **Run script file...**, **Copy session as script** (every command you ran this
  session, ready to replay, which makes it a macro recorder) and **Clear console**.

![The console after a few commands](images/console.jpg)

See [Scripting and automation](scripting.md) for the command language, scripts and headless use.

## Customizing the interface

Everything about the layout can change: which palettes sit in the trays, what's on each shelf, and which keys
do what. **Shortcuts, preferences and the layout save themselves** (the layout a couple of seconds after a change and when
you quit); **Save my layout** marks the layout **Restore my saved layout** returns to.

### Move, add and remove shelf items

1. Open **Edit > Preferences > Saving & Layouts** and turn on **Customize Shelves**. The shelves get a dashed orange outline and
   the status line reads "Customize: Ctrl+Alt+drag to move or remove items".
2. Hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> and drag any button, slider or tile:
   - onto a shelf to put it there (an orange line shows where it will go), which is how you **add** buttons
     from palettes to a shelf;
   - along its shelf, or to another shelf, to **move** it;
   - off the shelves (onto the canvas, for example) to **remove** it.
3. Turn **Customize Shelves** off when you're done, and click **Save my layout** (same palette) to keep the result.

Right-clicking a shelf item and choosing **Remove from shelf** works without Customize mode. So does **adding any control**:
hold <kbd>Alt</kbd> (without <kbd>Ctrl</kbd>) and drag any checkbox, slider, choice, readout or button from any palette
onto a shelf, Customize on or off. It is the palette's own control, live both ways; while <kbd>Alt</kbd> is held a slider
is picked up, not changed. On the top or bottom shelf it is as wide as it is in its palette; on a side shelf it takes the
column's width (a long label is cut short there and ends in "...": drag the left shelf's inner edge to widen the column, or
point at it with <kbd>Ctrl</kbd> for its name). A control its palette shows only sometimes (the Levels line of a Part without levels) is hidden on the
shelf until it is back; Customize Shelves shows it dim so you can move or remove it. The same drag puts a control into
[My Panel](#my-panel), and an entry dragged out of My Panel onto a shelf moves there. Without a keyboard, long-press the control
(or right-click it) and choose the shelf: it lands at the end of that shelf, where an <kbd>Alt</kbd>-drop at its end would put it. Every control of every palette can be added this way, **Remove Hidden** (Tool > Visibility) included; only lists, text boxes, presets next to a slider and menu rows are left out.

A shelf you empty is hidden when Customize Shelves is off, and the canvas takes its room. Turn Customize Shelves
back on and the empty shelf returns, outlined, so you can drag buttons onto it again.

### Assign shortcuts

- Hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> and **click** any button (with Customize off), then press the key you
  want. <kbd>Esc</kbd> cancels and <kbd>Backspace</kbd> removes the button's shortcut.
- Or open **Edit > Preferences > Hotkeys**, find the action (there's a filter), click its key button and press the
  new key. Keys you changed show in orange. **Default shortcuts** undoes every change.
- Or double-click a row in the Controls window (<kbd>F1</kbd>).

If the key already belongs to another action, it moves to the new one and the status line says
which action lost it.

### Saving preferences and layouts

Every preference (key style, shortcuts, tablet, interface, performance, radial menus...) **saves itself** a moment
after you change it; there is nothing to press. So does the layout: what you change in the shelves, trays and open
palettes is written a couple of seconds later and when you quit, so a restart or a crash brings it back.

**Edit > Preferences > Saving & Layouts** has three blocks. **My layout** is the layout you keep, **Share** moves it to
another computer, and **Start over** throws the layout away, which is why each of those asks once first and **always keeps
what it replaces as a backup**.

| Block | Item | What it does |
|---|---|---|
| My layout | **Save my layout** | Marks the current shelves, trays and open palettes as your saved layout (the time is shown under it) |
| My layout | **Restore my saved layout** | Goes back to the layout the last Save my layout kept (the autosave then keeps that one). Greyed, with "Nothing saved yet", until you have saved one |
| Share | **Export layout file...** | Saves the layout, shortcuts and preferences to a `.json` file you can share |
| Share | **Import layout file...** (<kbd>Ctrl</kbd>+<kbd>L</kbd>) | Loads such a file (its layout saves itself like any other) |
| Start over | **Reset panels and shelves** | Built-in shelves, trays and panels, every panel in the main window; shortcuts and preferences stay |
| Start over | **Reset layout and shortcuts** | Goes back to the built-in layout, shortcuts and radial menus (Restore my saved layout still returns to your saved one) |
| Start over | **Reset panel windows** | Puts every panel that is in a window of its own back in the main window |
| Start over | **Undo last reset** | Puts back exactly what the last reset (or restore) replaced: layout, shortcuts, radial menus and panel windows. Kept across a restart |

Each Reset asks "This replaces your current layout. Your current one is kept as a backup." and writes the backup
(`ui.reset-backup.json` in the settings folder) before it changes anything; if the backup cannot be written, nothing is reset. A second
Reset of what the first one left keeps the first backup, so pressing Reset twice never loses the layout you had.
**Restore my saved layout** and **Import layout file...** keep the layout you had too, without asking (you chose the file or the saved layout yourself).

The command palette (<kbd>F3</kbd>) also has **Save Preferences Now**, which writes them at once; you never need it.

The first time you change the layout in a session, the status line tells you once: "Layout changes save themselves -
Edit > Preferences > Saving & Layouts > Save my layout sets what Restore my saved layout returns to". What a session changes by itself (the console and Library being open, the Library
tab) doesn't count as a layout change.

### Layout presets

The **1**, **2** and **3** buttons at the top right (also in **Edit > Preferences > Saving & Layouts**) switch between three
arrangements of the current layout:

1. **Standard**: the Tool panel in the right tray and shelves around the canvas.
2. **Sculpt**: both trays closed, for the largest canvas.
3. **Wide**: Brush, Stroke and Alpha in the left tray, Tool and Material in the right tray.

A preset changes the layout only (the console, Library and left-handed setting stay as they are). The
layout saves itself.

### Interface preferences

> **Classic layout:** Preferences is not under **Edit** there but its own **Preferences** palette in the palette
> bar (**Edit > Preferences...** opens it too). In both layouts <kbd>Ctrl</kbd>+<kbd>,</kbd> (<kbd>Cmd</kbd>+<kbd>,</kbd>
> on macOS) or <kbd>F3</kbd> > **Preferences** opens it.

**Edit > Preferences > Interface**:

| Setting | Default | What it does |
|---|---|---|
| **Look**, **Outlines**, **Pop-up colours** and **Layout** | Forge Terminal, Neutral, Subtle, By role, SculptForge | See [Looks and layouts](#looks-and-layouts) |
| **Language** | English | The interface language: **English**, **Español**, Traditional Chinese, Simplified Chinese, **Japanese**, **Italiano**, **Português (Brasil)**, **Français**, **Deutsch**, **Russian** or **Korean** (see below) |
| **Fix triangle winding on import** | On | Opening a model file turns triangles wound against their neighbours, and closed pieces wound inside out, the right way; the status line says how many (**Turned 325,909 triangles to face outward**). Without it such a file shows holes where back faces are hidden. Off: the file's windings stay as they are. Nothing is merged or deleted either way |
| **Show startup splash** | On | The SculptForge logo and version at every start, for half a second or more while SculptForge loads, then it fades into the main window. Turn it off for an instant start. Applies at the next start |
| **Ctrl+hover help** | On | Ctrl-hover help boxes |
| **Help box opacity** | 0.97 | How solid the help box is |
| **Tooltip delay** | 0.5 s | How long to point at an icon-only button before its name appears |
| **Reduce motion** | Off | Hover and focus highlights change colour only: no easing, and tiles don't lift |
| **One sub-palette open** | On | Opening a sub-palette closes the others in that palette |
| **Auto collapse left tray** / **right tray** | On / Off | Collapse other palettes in the tray when one wouldn't fit |
| **Palettes strictly A-Z (strict order)** | Off | Classic layout: strict alphabetical palette bar instead of File and Edit first, Help last |
| **Show newer menu rows** | Off in Classic, on in SculptForge | File > Render with..., File > Active Part only, File > Export / Import Forge Notes, Edit > Preferences > Scripts, Edit > Preferences > Render bridge, Tool > Scatter, Tool > Cloth, Tool > Parts > Primitive, Tool > Parts > Extract > Solidify and View > Floor grid at Y=0 (added after 0.13.0); a feature you have set up keeps its row either way |
| **Left-handed layout** | Off | Mirrors the shelves and trays: tools on the right, navigation on the left |
| **UI scale** | Automatic | Size of text and controls, a slider from 70% to 300%, applied when you let it go; Automatic follows the monitor; remembered per monitor (see below) |
| **Camera notch** | Automatic | Keeps the interface below a laptop's camera notch in fullscreen (see below) |

**Language** changes the interface at once, without a restart; saved automatically for the next start. In **Español**
the menus, the palettes, the shelves, the Library, the command palette and the Ctrl-help titles are in Spanish, while
the names of tools and brushes stay in English, as Spanish-speaking sculptors use them (Parts, Quad Remesh, Forge
Spheres, Library, Lit Sphere, Clay Block, Add). The command palette finds a command by its Spanish or its English
name.

**Traditional Chinese** (the button with its Chinese name; contributed by yoyomaimai) works the same way, with Taiwan
usage and the brush and tool names in English; **Simplified Chinese** (the fourth button) is the same translation in
simplified characters with mainland terms, drawn with mainland glyph shapes. The fifth button, **Japanese**, is Japanese
with the same rules: names of tools and brushes stay in English, polite form in tooltips and help, Japanese glyph shapes.
It is a first translation and a native speaker's review is welcome (tell us in #testers on Discord or open an issue).
**Italiano** (the sixth button) and **Português (Brasil)** (the seventh; any Portuguese computer starts in it) follow
the same rules: names of tools and brushes stay in English, short imperative labels (*tu* in Italian, *você* in
Portuguese), Library, Part and Face group in the words Italian and Brazilian artists use (Libreria, Parte, Gruppo di
facce; Biblioteca, Peça, Grupo de faces). Both are machine translations, and a native speaker's review is welcome: to
report a bad translation, tell us in #testers on Discord or open an issue on GitHub with the screen and the text.
**Français** and **Deutsch** (the eighth and ninth buttons) follow the same rules: names of tools and brushes stay in
English, the generic words are French or German (Pièce and Teil for Part, Groupe de faces and Flächengruppe for Face
group, Bibliothèque and Bibliothek for Library), tooltips address you as *vous* in French and *du* in German. Both are
a machine translation, checked with care, and a native speaker's review is welcome.
To report a bad translation in any of them, say the language, the English text and the better wording in #testers on Discord, or open an
issue on GitHub; the fix rides the next release.
**Russian** (the tenth button) and **Korean** (the eleventh) are the same: machine translations, native review welcome,
names of tools and brushes in English, and Part, Library and Face group in the words Russian and Korean artists use.
Russian has no plural forms in the tables, so a count is worded without agreement. Korean is drawn with a small Hangul
font subset. If a Russian or Korean label looks cut off, say the window width and the panel in your report (Russian words run long, so
some labels are short forms).
Anything not translated yet (most Ctrl-help descriptions, this guide) shows in English. Scripts and `sculptforge-cli`
commands are the same in every language.

**On the first start** SculptForge looks at the language your computer's interface is in (Windows display language,
macOS preferred language, or `LC_ALL`, `LC_MESSAGES` and `LANG` on Linux). If it is one of the eleven above it starts in
it, with a small note along the bottom, *SculptForge is in Español. Change*, in that language and in English;
**Change** opens Edit > Preferences > Interface.

Any other computer language (French, German...) starts in English, and the **Language** row at the top of the
welcome shows the eleven names, each in its own script: one click switches the whole interface. **Help > Getting started** shows
the row again. Nothing is ever sent anywhere, and the choice is asked once.

**UI scale** is a slider from **70%** to **300%** in steps of 5% (double-click it to type a value). The size applies
the moment you let the slider go, no restart: text, buttons, shelves and trays resize together, and the text and icons
are built again at the new size, so they stay sharp at every setting (nothing is a stretched or shrunk bitmap). The
sample line under the slider shows the size while you drag. Below 100%, for a 4K or 5K screen whose system scaling makes
the interface too large, buttons and sliders keep a little more room around their text than the text itself loses, so
they stay easy to hit with a mouse or a pen. Saved automatically.

**Automatic** (the tick beside the slider) uses the scale of the monitor the window is on (Windows: **Settings >
Display > Scale**; macOS and Wayland: the display's scaling; X11: the desktop's font DPI). Drag the window to a monitor
at another scale, or change the system setting, and the interface follows.

**On Android** (a tablet or a phone) Automatic is the screen's own scale made half again as large, so buttons are easy to
hit with a finger. On a big tablet (a 10 to 13 inch screen) it also looks at the size of the screen, so the interface is
about 800 pixels tall in logical units whatever the screen's density: a 12-inch 2560 x 1600 tablet in landscape shows
both trays and every panel, and held upright it shows one tray at a time, as a sheet along the bottom (on a phone too) that
leaves the model more than half of the height; tap the handle strip above the sheet to close it. If it is still not the size you like, the
welcome's **Interface size** row (**Smaller**, **Larger**, **Automatic**; **Help > Getting started** shows it again) and **Interface size...** in the **Edit** section of the **Edit** menu are one tap from the slider.

A chosen size is remembered **per monitor**: set 80% on a 4K monitor and leave the laptop's own screen on Automatic,
and each keeps its setting as the window moves between them (monitors are told apart by their name and pixel size, so
two identical monitors share one setting). A monitor the window has never been on uses the last size you chose.

**Edit > Preferences > Cursor**:

| Setting | Default | What it does |
|---|---|---|
| **Viewport cursor** | Crosshair | The pointer over the 3D view: a crosshair, or the arrow (#73). The crosshair stays while the view turns, pans or zooms. Panels, menus and popups always show the arrow |
| **Cursor follows surface** | On | The brush ring lies on the model: a true circle at the brush's real size, in the plane of the surface (averaged over the brush, so bumps don't bend it), with a short line along the surface's direction. Symmetry and radial copies show as dots where their dabs land. Off: a flat ring on the screen |
| **Hide ring while stroking** | Off | While a stroke runs, only the dot where the brush touches (and the symmetry dots) shows, not the ring |
| **Show brush normal line** | On | The short line out of the ring's centre, along the direction of the surface. Off: the ring and the dot stay, the line goes. Also a button in the right-click Quick Menu |

**Edit > Preferences > Hints**: **Show hints in the viewport** (on) and one box per hint (Strokes start off the model,
How to turn, zoom and undo, Previewing an LOD, Face landmark steps, A Part off the symmetry plane). Each hint over the 3D view also has its own **Don't show again**; **Show
all hints again** brings them all back. Saved automatically.

**Scrolling panels with a pen**: on small screens a palette or tray that doesn't fit scrolls with the mouse wheel,
and also with a **left-drag on empty space** in it (between and beside the controls) or a **middle-drag anywhere**
on it, as you would scroll a list with a finger (#100).

**Edit > Preferences > Input** sets the key **Style** (the first start sets it from your **Coming from** answer):
**SculptForge** (the default for new installs): <kbd>1</kbd> to <kbd>9</kbd> and <kbd>0</kbd> pick the first ten
brushes, <kbd>I</kbd> opens Intensity like <kbd>U</kbd>, and <kbd>Ctrl</kbd>+drag on the background zooms when nothing
is masked; **Classic**: the Classic sculpting keys, with the number keys free (<kbd>9</kbd> is Save Snapshot),
<kbd>I</kbd> for Colour intensity and <kbd>Ctrl</kbd>+drag on the background for a mask rectangle (see [the Classic
sculpting keys](shortcuts.md#classic-sculpting-keys)); **Maya**: Maya's view controls; or **Blender**: middle-drag
navigation, the numpad views and Blender's sculpt-mode keys (see [Blender keys](shortcuts.md#blender-keys)). In the
Blender style, **Emulate Numpad** makes the number row work as the numpad, and **Import Blender keymap...** takes the
keys from a keymap you exported in Blender. **Right click opens the Quick Menu** (on by default, in every style) opens
the [Quick Menu](sculpting.md#the-quick-menu) with a right click on the canvas; a right drag navigates either way.

**Hold Space and drag to move the camera** (off by default) turns <kbd>Space</kbd> into a camera key: held, left-drag
rotates, right- or middle-drag pans and <kbd>Ctrl</kbd>+drag zooms (see [Navigation](navigation.md#mouse-and-pen)).
**Radial Menus** edits your pie menus and their keys (see [Radial menus](sculpting.md#radial-menus)).
**Cursor follows surface** (on by default) lays the brush rings on the model under the pointer (see [Size and
Falloff](sculpting.md#size-intensity-colour-intensity-and-falloff)); off, they are flat circles on the screen.

**Rotation** chooses free rotation or a turntable. **Orbit around the pointer** (on for new installs) turns the view
about the point of the model under the pointer when a rotation starts over it, and about the model, not the view's
middle, when it starts beside a small model that is off-centre (see
[Navigation](navigation.md#orbit-around-the-pointer)). See [Quick tour for experienced sculptors](quick-tour.md).

### The background

**Edit > Preferences > Display** (and the **View** menu) sets the view's **Background**: **Gradient**, the charcoal
radial gradient (the default), or **Flat Colour**, one solid colour without the gradient. Click the
**Background colour** swatch to pick the colour; picking one switches to Flat Colour.

The choice saves itself for the next session, and each project keeps the background it was saved with. From a script:
`set_background mode=flat`, `set_background color=60,70,80` or `set_background mode=gradient`.

**Edit > Preferences > Library** has **Show at startup** (on by default), the number of **Rows**, the **Thumbnails** size, **Placement**
(along the top of the canvas, or at the bottom above the bottom shelf) and the **Library folder**.
**Edit > Preferences > Autosave** sets how often a recovery copy is saved (see [Projects, autosave and snapshots](projects.md)).

![Edit > Preferences with the Config and Interface sub-palettes](images/preferences.jpg)

### Fullscreen, hiding panels and the camera notch

- <kbd>F11</kbd> (or **View > Fullscreen**) fills the screen with SculptForge; press it again to go back to
  a window. `sculptforge --fullscreen` starts that way. SculptForge reopens the way you left it; on macOS a window
  closed in full screen reopens maximised instead, so the menu bar and the window buttons stay reachable (press
  <kbd>F11</kbd> or the green button to go full screen again).
- <kbd>Shift</kbd>+<kbd>F11</kbd> (or **View > Clean view**) goes fullscreen and hides everything but the 3D view: the
  menu bar, shelves, trays, floating windows and status bar. Sculpting, navigation, the right-click menu, pie menus and
  a game controller's [bound buttons](shortcuts.md#controller-buttons) work as usual; a note says the key for a moment. A job that runs in the background (Quad Remesh, Quick Remesh, Auto UV, a bake) shows its status line in a note at the top of the 3D view (Quad Remesh its percentage), then its result. Press the key again, <kbd>Esc</kbd> (when nothing else is using it) or
  <kbd>F11</kbd>, and the window and layout come back as they were. Hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> and click the button to give it another key.
- In the Classic layout, **Menus** in the title strip hides the palette bar; click it again to bring it back.
- <kbd>Shift</kbd>+<kbd>Tab</kbd> (or **View > Hide all panels**) hides every shelf, tray and edge grabber at once and leaves the menu bar; a note says how to come back the first time. The same key, <kbd>Tab</kbd> or **View > Show all panels** brings them back exactly as they were, each shelf with its own folded state. It is never kept for the next start. Desktop only.
- <kbd>Tab</kbd> hides the shelves and trays; over a shelf, only that shelf (any combination; a tab on the canvas edge brings each back).
- **Edges**: every shelf, tray and the Library has a thin line on its edge toward the model, open or folded.
  Click (or tap) the line to open or close that panel; drag it to resize the panel: a tray or the left shelf keeps the width you let go at, the bottom shelf and the Library settle
  on their nearest size (dragged small enough, any of them folds). A shelf and the tray on the same side share that edge, split by a small gap: the
  upper half is the shelf, the lower half the tray; a panel alone on its edge has all of it. On the top edge the left half is the top shelf and the right
  half the Library (mirrored when left-handed). The line widens under the pointer; on a touch screen it is always drawn a
  little wider and takes a finger anywhere near it, but a swipe in from the very edge of the screen stays the system's (Back,
  Home). A new install on a phone starts with the side shelves folded (held sideways: all four), with a one-time note beside
  the line; on a phone or a tablet held upright the side shelves open over the model instead of pushing it aside. Shelves and
  trays ease open and shut over a fraction of a second (not with **Reduce motion** on).
- **Menu size** (**Edit > Preferences > Interface**, or search for "menu size"; Automatic picks a size for the screen: compact
  on a 720p or 768p screen, standard at 1080p, larger at 1440p and on a 4K screen at 100 % system scaling): Compact 85 %, Normal 100 %, Large 120 % or any size from 70 to 130 % (a phone up to 110 %) scales the shelves, tiles, text and spacing of the menus together, on top of the UI scale; Reset brings Normal back.
- On MacBooks with a camera notch, SculptForge keeps the interface below the notch when it fills the screen
  and fills the band beside the notch with the shell colour. **Automatic** asks macOS for the safe area (on
  Linux it recognises a notched MacBook display); **Always reserve** always keeps a band free at the top,
  whatever the display; **Off** uses the full height.

## See also

- [Navigating the view](navigation.md)
- [Keyboard and mouse](shortcuts.md)
- [Scripting and automation](scripting.md)
- [Troubleshooting and FAQ](troubleshooting.md)
