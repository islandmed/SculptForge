# Performance and big meshes

![Edit > Preferences > Performance after a stroke: antialiasing, Fast Navigation, multithreading, what the stroke cost per dab, and memory](images/performance-panel.jpg)

> **In short:**
> - Built to sculpt tens of millions of polygons, on every core.
> - Strokes send the graphics card only what changed; undo stores only touched vertices.
> - **Edit > Preferences > Performance** holds the settings and your hardware tier.

SculptForge is built to sculpt tens of millions of polygons. Brushes, normal updates and the picking structure
run on every core of your processor, a stroke sends the graphics card only the part of the mesh it changed, and
undo stores only the vertices a stroke touched. This chapter explains what to expect, the settings in **Edit > Preferences > Performance**, and how to get the most out of a big
sculpt.

What we're building next, and how each piece works: [Performance: what we're building](https://sculptforge.app/performance/).

## What to expect

On a 2021 laptop (Apple M1 Pro, 10 cores, integrated GPU), with X symmetry on and a medium Size, measured with
`sculptforge --bench` (median of three runs):

| Mesh | One dab of a medium brush | Turning the view, 4% of triangles drawn, 4x antialiasing | Turning the view, 4% drawn, Fast Navigation |
|---|---|---|---|
| 4 million triangles | about 3 ms | about 1,900 frames a second | about 5,500 frames a second |
| 16 million triangles | about 5 ms | about 1,100 frames a second | about 2,600 frames a second |
| 33 million triangles | about 8 ms | about 720 frames a second | about 2,300 frames a second |

The view figures are the benchmark's orbit with only the part of the mesh in view drawn (about 4% of the
triangles), for closed models (no holes); a model with holes draws more, see "Closed meshes draw faster" below.
We have not measured 100 million triangles with this benchmark;
the [benchmarks page](https://sculptforge.app/benchmarks/) lists the 100 million triangle runs we have, on a desktop
with an RTX 3060.

A dab is one step of the brush along the stroke; the app draws several per frame when you move fast. Under
16 ms per dab a stroke keeps up with a 60 Hz display. Very large brushes cost more, since they move more
vertices: on a 33 million triangle sphere a brush of radius 0.4 (about a million vertices per dab with symmetry)
takes about 37 ms per dab with Standard and 32 ms with Smooth.

Every figure comes with its raw output on the [benchmarks page](https://sculptforge.app/benchmarks/#sizes).

[Performance figures](https://github.com/islandmed/SculptForge/blob/main/docs/performance.md) has the full
measurements, and how to run the same benchmark on your own machine.

## Edit > Preferences > Performance

Open **Preferences** and click **Performance**.

| Control | What it does |
|---|---|
| **Antialiasing** (Off, 2x, 4x, 8x) | How many samples per pixel the 3D view uses to smooth edges. 4x is the default. More samples look smoother and cost more on huge meshes. If the graphics card can't make room for them, the view quietly uses fewer and the panel says so |
| **View resolution** (100%, 75%, 50%) | Draws the 3D view at a share of the window's resolution and scales it up: 75% draws about half the pixels and 50% a quarter. Try it on slow or integrated graphics and big screens. **Save Render** always renders at full resolution. Also in **View** |
| **Fast Navigation** | While you rotate, pan or zoom a scene bigger than the hardware profile's motion proxy threshold (see below), draw it without antialiasing and draw big meshes as a lighter version with about a fifth of their triangles, so the view keeps up. The full mesh, smooth again, is back as soon as the view stops. On by default. **View > Turbo** draws the same lighter view on its own, for scenes of any size, even with Fast Navigation off (the panel says so while Turbo is on) |
| **Glass Refraction** | [Glass, water and diamond](parts.md#glass-water-and-diamond) Parts show the scene behind them bent by their index and blurred when frosted: one copy of the frame per frame while a glass Part is on screen. Off, they are seen straight through, as a pane, and cost less on a slow GPU. Scenes without glass are unaffected either way. On by default |
| **Predictive Strokes** | The brush is worked out on its own thread while the view keeps drawing at full speed. The dabs it hasn't finished show at once as a preview on the surface, and the brush cursor and the stroke's head are drawn where the pen is about to be, so on a heavy mesh the surface moves under the pen straight away and lifting the pen never waits. The preview never goes past where the pen really is: it is held to the pen's last step and drops when the pen stops, so it does not overshoot and pull back on a slow computer. The finished sculpt is exactly the same as with it off. On by default (painting, masking, dynamic topology, Move, Tendril and the drag strokes work as before) |
| **Draft Strokes** | With Predictive Strokes: while you sculpt, the brush only moves the surface, the moved part is shaded from its facets, and the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on laptops and on battery. Inflate and the plane brushes use the surface's direction from the stroke's start, so the result can differ slightly from a full stroke. Off by default |
| **Keep Strokes Editable (Experimental)** (off by default) | On a Micro level, each stroke keeps its dabs, so it can be changed later. It is new and still being tried out: tell us how it works for you in #testers on Discord. Experimental: a tester reports Move results can snap back with it on; we're checking. |
| **Live Move** (experimental) | The Move brush's drag is drawn by the graphics card from where the surface started, so it follows the pen at the view's frame rate on any mesh size; the move is applied once, exactly, when you lift the pen. Not with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before there). Off by default |
| **Background Preview** (experimental) | On meshes of 2 million vertices or more a big brush is worked out on its own thread; with this on, the dabs still being worked out show as a preview under the pen. The finished sculpt is exactly the same either way. It does nothing on a Part with a Micro level. Off by default |
| **Fast Upload** (experimental) | While you sculpt, the changed part of the mesh goes to the graphics card through memory both can see and the card copies it into place, instead of the driver copying it during the frame. The sculpt and the view are exactly the same either way. Needs OpenGL 4.4 buffer storage (otherwise it does nothing). Off by default |
| **Multithreading** | Run brushes, normal and picking updates and project saving on every core (the number of threads is shown beside it). The results are exactly the same with it off; turn it off only to compare speeds or rule it out when something goes wrong |
| **Last stroke** | What your last stroke cost per dab: **Brush** (finding and moving the vertices), **Normals** (shading), **BVH** (the structure that finds the surface under the cursor), and the **GPU upload** per frame |
| **Memory** | What the scene holds: the meshes, the BVHs, the subdivision levels kept for stepping between them, the undo history (up to 1 GB; the oldest steps are dropped beyond that) and, roughly, the graphics card's buffers |

## Your hardware tier

On top of the profile below, SculptForge sorts your computer into a **tier**, so the bigger features switch on by
themselves where your machine can carry them, and never where it can't. Every tier sculpts smoothly: the higher
ones give more room for detail.

| Tier | For | What it adds |
|---|---|---|
| **Essential** | every computer SculptForge runs on | settings tuned for the machine; Focus Detail keeps 512 MB of full-resolution detail close by |
| **Standard** | 16 GB of memory, 6 or more threads and a 4 GB graphics card (or graphics that share the memory) | twice the Focus Detail memory, streamed in faster |
| **High** | 32 GB, 8 or more threads and an 8 GB graphics card (or 32 GB shared, such as an Apple Pro or Max) | 2 GB of Focus Detail, 16K paint and bake textures |
| **Extreme** | 64 GB, 16 or more threads and a 16 GB graphics card (or 64 GB shared) | 4 GB of Focus Detail, the most of everything |

A graphics card or processor that measures slow keeps a lower tier, whatever its memory says.

The first time SculptForge starts (and when you change the graphics card or the memory), a small card in the corner of
the 3D view says what it found, for example *Your machine: RTX 3060, 12 GB VRAM, 32 GB RAM. Tier: High*, and what that
turns on.

Click **Got it** (or its close, or press Esc or Enter); it doesn't show again on this computer, even on a laptop that
starts on either of its two graphics cards. The tier is also in the top bar, next to the bolt: click it to open
**Edit > Preferences > Performance**.

There, at the top:

| Control | What it does |
|---|---|
| **Tier** | your machine, its tier, what the next tier would need, and **What this turns on** |
| Auto / each tier | choose the tier yourself. A tier above the detected one is allowed; the memory guard still watches it |
| **Turbo** | the same switch as the bolt (below) |
| **Graphics card** | on a computer with two (a laptop's built-in and gaming graphics, or two cards): which one draws SculptForge. **Auto** takes the fastest one. It applies the next time SculptForge starts; if that card can't start, SculptForge goes back to the system's choice and says so |
| **Compute** | **Auto**, **CPU** or **GPU** for the heavy work. Each task shows where it runs; the ones that have no graphics card version yet say *CPU only for now*. Auto uses the graphics card only where it measured faster, and never on the Essential tier |

**Free memory is watched.** If your computer runs low on memory while you work (another program, a huge scene),
SculptForge steps the tier down one level and says so in the status bar; detail streams in a little later and
nothing is lost. When there is room again for a minute, it steps back up.

### Turbo

The small bolt in the top bar (also **View > Turbo**, <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>T</kbd>) gives everything
your computer can safely spare to sculpting speed: while you sculpt or orbit, the view draws without antialiasing and
with a lighter version of big scenes, and the tier's top budgets apply. The moment you stop, the view is back at full
quality. It turns orange while on, and a line in the status bar says what it changed.

Turn it off and every setting is exactly as you left it. SculptForge remembers it on this computer.

## The hardware profile

The first time you start SculptForge, a small window says **Getting to know this computer** for a second or two: it
checks how fast your graphics card draws and receives data, how fast a brush runs and how fast the memory is, and
picks settings to match. It does this once, and again only when you change the graphics card, update its driver or
install a new version.

Press <kbd>Esc</kbd> or **Skip** to skip it; the settings then come from the type of graphics card and the memory
sizes. Nothing is sent anywhere: the results stay in your settings folder.

There are two main profiles and a safe mode:

| Profile | For | What changes |
|---|---|---|
| **Laptop / Budget** | laptops and most desktops: 8-32 GB of memory, a 2-8 GB graphics card, most Apple Silicon Macs | a moderate number of triangles drawn while the view moves; brushes shade continuously on mains power |
| **Workstation** | 64 GB of memory or more, and a graphics card with 16 GB or more or an Apple Silicon Max / Ultra (or another chip whose graphics share the memory) that measures as fast | more triangles drawn per frame, larger textures and subdivision limits, shading updated with every dab |
| **Software** (safe mode) | no graphics driver, so the drawing happens on the processor (llvmpipe) | the lightest settings, no antialiasing |

On a laptop running on battery, whatever its profile, SculptForge sends less data to the graphics card per
frame and aims for 60 frames a second, and the status bar says so; plugged in again, it goes back.

At the top of **Edit > Preferences > Performance**:

| Control | What it does |
|---|---|
| **Detected ...** | the graphics card, its memory and the profile, and why |
| Measured numbers | triangles drawn per second, upload speed, the cost of a brush dab, memory speed, the processor and the system |
| Settings | how many triangles the view draws per frame, from what size big scenes use their lighter version while moving, memory and upload budgets, texture and subdivision limits, threads, the target frame rate (60, or 120 / 144 on a fast display) |
| **Frame Governor** | while the view moves, watch how long frames take and draw big scenes' lighter version sooner or later to hold the target frame rate. It only changes what you see while moving, never the model. On by default |
| **Re-calibrate** | measure again (your overrides are kept) |
| **Manual overrides** | choose the profile yourself, or set any of the numbers (empty = automatic); **Back to automatic** clears them. Overrides are saved at once and kept when you re-calibrate |

From a shell, `sculptforge --calibrate` measures and prints the result as JSON.

Like the other preferences, these save themselves for the next start. Every
setting is also in the <kbd>F3</kbd> command palette (type "antialiasing", "fast navigation" or
"multithreading").

## Working with big meshes

- **Sculpt at the lowest level that holds the detail.** With [subdivision levels](subdivision-levels.md) you can
  shape the forms a few levels down and only go to the top for fine detail. Each level down is four times
  lighter.
- **Hide what you're not working on.** Hidden Parts aren't drawn and hidden parts of a Part aren't
  sculpted (**Tool > Visibility**). A hidden Part costs no drawing time at all.
- **Memory.** A divided model takes about 85 bytes per triangle: about 37 for the sculpting mesh, 17 for its
  BVH and 29 for its subdivision levels. A 33 million triangle sculpt with levels needs about 3.4 GB of memory, a 100
  million one about 9 GB (and a little more while dividing). Opening a project needs only a little more than the
  model itself. A mesh without levels (an import, a remesh) takes about 60 bytes per triangle for the mesh. Project
  files over 4 GB are saved in the ZIP64 format.
- **How far Add Level goes** depends on the memory: about 160 million triangles on a computer with 32 GB.
- **The graphics card.** A mesh needs about 15 bytes per triangle on the graphics card (vertex paint and a mask add
  about 3; the wireframe, while it is on, about 4; the lighter version Fast Navigation draws, once you move
  the view, about 1.5). If a Part doesn't fit, SculptForge doesn't draw it and says so in the status bar
  instead of failing: hide other Parts or step down a subdivision level.
- **Closed meshes draw faster.** Parts of a mesh that face away from you are skipped when the mesh is closed
  (no holes or hidden parts) and you look at it from outside. A mesh with holes, hidden polygons, or a view from
  inside it draws everything, which can take about twice as long on huge meshes. **Tool > Viewport Look > Backface
  culling** (#68, off by default) skips the back faces of any mesh, open or closed, from any view: an open scan
  seen from behind then draws almost nothing (8M triangles: 3.1 ms down to 0.7 ms a frame), and you see through its
  openings. Brushes then work only on the faces drawn.
- **Undo** keeps only what each stroke changed. Small strokes undo quickly; on a mesh of tens of millions of triangles,
  undoing a big stroke can take around a second. The history holds many strokes within its 1 GB.

## Dynamic topology

[Dynamic topology](dynamic-topology.md) only works where the brush is, so its speed depends on how many triangles the
brush covers rather than on the size of the mesh: on an M1 Pro a medium dab takes 9 to 13 milliseconds on a
one-million-triangle sphere. It gets slower when a big brush (or a low Detail) has to merge many small triangles at
once; it then spreads the work over several dabs.

Undoing a stroke rebuilds the mesh's connections, which takes about a tenth of a second per million triangles.
`sculptforge --bench --bench-dyntopo` measures it on your machine.

## Proof mode: see it for yourself

**Help > Benchmark** (or `sculptforge --benchmark standard-15m`) shows how responsive sculpting is on your own
computer, measured the way it feels rather than the way a developer measures it. Its **standard scenes** are the
ones the [benchmarks page](https://sculptforge.app/benchmarks/) lists: a procedural head of 15 million
(`standard-15m`) or 33 million (`standard-33m`) triangles, the same on every computer, sculpted with a fixed
stroke set: Clay at 25, 60 and 120 pixels, Move, Smooth and a 240-pixel brush, then a turn of the view
(`standard` runs both sizes). Each reports frame time (p50, p95, p99), how far the stroke trails the pointer in
pixels, the worst stall (the longest the screen froze), and peak memory and graphics memory.

Without a scene name (`sculptforge --benchmark`, or **Spheres** in the dialog) it runs the older size sweep: for each size, 5, 20 and 33 million
triangles (and 100 million when there is enough free memory), it builds a sphere with subdivision levels, then
plays a scripted pen stroke into the same code your mouse and pen go through, 240 pointer samples a second: a
figure eight with a 60-pixel brush, the same with a 240-pixel brush, then a turn of the view. It replaces the
scene, so save your work first; <kbd>Esc</kbd> stops it.

While it runs, a panel in the corner shows:

- **fps** and the **frame time**: the median (p50), and the 95th and 99th percentile, the slow frames you
  would notice as a hitch.
- **Stroke trails pointer**: how far the stroke on screen is behind the pointer, in milliseconds (from the
  pointer sample the newest drawn dab belongs to until that frame is handed to the display; the display's
  own refresh comes on top) and in pixels along the path.
- The memory SculptForge uses.

Vertical sync is off during the run so frame times aren't capped at the display's rate (tick **Keep vertical
sync on** to measure with it). At the end a table sums up each mesh and phase, and two files are written: a video
of the run with the panel in it (needs [ffmpeg](https://ffmpeg.org/); recording costs a millisecond or two per
frame) and a JSON file with the results, your processor, graphics card, memory, operating system and the
SculptForge version and commit. In the app they go to the `benchmarks` folder in SculptForge's settings folder
(**Open folder** in the results); from the command line, to the current folder:

```
sculptforge --benchmark standard-15m --benchmark-out mine.json --benchmark-video mine.mp4
sculptforge --benchmark --benchmark-sizes 5,20,33 --benchmark-out spheres.json
```

`--benchmark-no-video` skips the video, `--benchmark-vsync` keeps vertical sync on, `--benchmark-seconds 6`
sets the length of each stroke, and `--size 1920x1080` the window (a tiling window manager may choose another
size; the result records the one used). Share a result on the
[benchmarks page](https://sculptforge.app/benchmarks/) as its
[format description](https://github.com/islandmed/SculptForge/blob/main/docs/benchmark.md) explains.

## Measuring your own machine

`sculptforge --bench` builds a sphere at 4, 16 and 32 million triangles and measures every brush, undo,
stepping subdivision levels, saving and opening a project, and turning the view, then prints a report.
`sculptforge-cli --bench` measures the same without the graphics card. Options:

| Option | What it does |
|---|---|
| `--bench-sizes 4,16,32` | The sizes, in millions of triangles |
| `--bench-dabs 40` | Dabs per test stroke |
| `--bench-brushes large` | Only the brushes whose name contains the text (here the large-radius ones) |
| `--bench-no-project` | Skip saving and opening the project (which needs twice the memory) |
| `--bench-view` | Measure only what the view costs: uploading to the graphics card, a few strokes, and turning the view |
| `--bench-out report.md` | Write the report to a file |

When nothing changes, SculptForge draws nothing: the graphics card and processor rest until you move the mouse,
press a key, or something finishes in the background. `sculptforge --measure-idle 5` sits idle for five
seconds (after a short start) and prints the frames drawn and the processor time used. If the view ever stops
updating when it should (a driver that misbehaves), start SculptForge with the environment variable
`SF_CONTINUOUS_REDRAW=1` to draw every frame as versions before 0.9.5 did, and please
[report it](troubleshooting.md#report-a-problem); `SF_REDRAW_LOG=1` logs why each frame was drawn.

On a very dense mesh a dab can cost more than a frame. The dabs of a stroke then wait in a queue that SculptForge
works through for a few milliseconds each frame, reading the pen or mouse in between, so a fast curve stays a curve;
once more than about 50 ms of dabs are waiting, every second waiting dab is left out (a wider spacing), so the brush
stays close to the pointer and stops soon after you lift the pen. `sculptforge --run "new_sphere" --measure-stroke
3,200` draws a fast circle for three seconds with a 200-pixel brush and prints how far the dabs strayed from it and
the frame times.

`SF_STROKE_IMMEDIATE=1` places every dab as soon as the pointer moves (versions before 0.9.6), `SF_STROKE_BACKLOG=0`
never leaves dabs out, and `SF_STROKE_LOG=1` logs the queue each frame (with Predictive Strokes, each batch the brush
thread places and what packing it for the graphics card cost). `SF_PREDICTIVE_STROKE=0` / `1` and `SF_DRAFT_STROKE=0`
/ `1` override the two preferences, and `SF_FRAME_LOG=16` logs every frame slower than 16 ms with where its time went.
`tools/bench_strokes.sh` in the source runs the stroke measurement on 5, 21 and 33 million triangle spheres and prints
the frame times (mean, 95th and 99th percentile), how far the surface and the preview trail the pointer, press and
release, for one build or two side by side.

The `perf_info` command (also in the [Console](scripting.md)) prints the threads in use and the memory the
scene holds; `set_multithreading enabled=false` turns multithreading off from a script.

## See also

- [Subdivision levels](subdivision-levels.md)
- [Troubleshooting and FAQ](troubleshooting.md)
- [Glossary](glossary.md)
