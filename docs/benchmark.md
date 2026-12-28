# Proof mode results (`sculptforge-benchmark/1`)

Proof mode (**Help > Benchmark**, `sculptforge --benchmark`; user guide: [Performance](guide/performance.md))
measures how responsive sculpting is on a given computer and writes the result as one JSON file, next to an MP4
of the run with the live numbers burned in. This page describes that file, how to submit one, and how the
website's [benchmarks page](../website/benchmarks/index.html) lists them.

## Standard scenes (what the website lists)

`sculptforge --benchmark standard-15m` (or `standard-33m`, `standard-100m` (the same head at 104 million triangles; about 16 GB of free memory), or `standard` for 15M + 33M; Help > Benchmark offers the
same choice) runs the **standard scene**: a procedural head (`makeBenchHead` in `src/core/Benchmark.cpp`: skull,
brow, eye sockets, nose, cheekbones, jaw, ears and neck as a displacement of a cube-sphere, then divided into
subdivision levels like the spheres below) of about 15.0 or 33.2 million triangles. It is built from a formula,
not loaded from a file, so every build on every platform sculpts the same surface. The stroke set
(`settings.stroke_set` = `standard/1`; changed strokes get a new value) is the figure eight below, once per brush,
on the same mesh in this order:

| Phase | Brush | Radius | Strength |
|---|---|---|---|
| `clay small` | Clay | 25 px | 0.35 |
| `clay medium` | Clay | 60 px | 0.35 |
| `clay large` | Clay | 120 px | 0.35 |
| `move` | Move | 80 px | 0.25 |
| `smooth` | Smooth | 60 px | 0.5 |
| `240 px brush` | Clay | 240 px | 0.35 |
| `orbit` | (the view turns once in 3 s) | | |

Each run adds `worst_stall_ms` (the longest frame, or lifting the pen if that took longer, over all phases; per
phase too), `gpu_buffers_mb` (the most the renderer's vertex and index buffers held, an estimate that works on
every GPU) and, where the driver reports free graphics memory (`GL_NVX_gpu_memory_info`, `GL_ATI_meminfo`),
`vram_used_mb` (how far it dropped from before the mesh was built; on unified-memory GPUs this is system memory
and other programs move it). `peak_ram_mb` is as below. The JSON's `settings.scene` names the scene; `settings.hw_simulate` holds the value of `SF_HW_SIMULATE` when it was set (a simulated hardware tier such as `floor`), so a simulated result says so.

The sphere sweep below is what `sculptforge --benchmark` with no scene name runs.

## What is measured

For each mesh size (default 5, 20 and 33 million triangles; 100 million when the free memory exceeds about
150 bytes per triangle with a quarter to spare; other features can add sizes through `proofExtraSizes()` in
`src/app/ProofMode.h`, e.g. a 300 million triangle micro-displaced mesh):

1. A sphere with subdivision levels is built (`makeBenchSphere`, as `--bench` does) and framed.
2. **stroke**: a figure eight across the model, three times round in `stroke_seconds`, with the Standard brush
   at 60 px (X symmetry on, as the app starts). Pointer samples are generated at 240 Hz and passed to
   `App::onMouseDown` / `onMouseMove` / `onMouseUp`, the handlers SDL's mouse and pen events call, once per
   frame (the samples that arrived since the last frame, in order), so the dab queue, its time budget, the
   undo step, the Sculpt Timeline and the renderer all run as when a person sculpts.
3. **large brush stroke**: the same with a 240 px brush.
4. **orbit**: the view turns once in 3 seconds.

Per frame, at the moment the frame is handed to the display (just before `SDL_GL_SwapWindow`):

- `frame_ms`: the time since the previous frame was handed over.
- `lag_ms`: from the time of the pointer sample the newest drawn dab belongs to (the nearest sample to it) to
  now. The display's scan-out and the compositor add to this on a real screen (about one refresh).
- `lag_px`: the distance along the stroke path from that sample to the newest sample (where the pointer is).
- `lag_on_model_ms` / `lag_on_model_px`: the same over the frames whose newest dab reached the surface, and
  `dabs_off_model`: the dabs that found none. A dab off the model costs nothing, so the quick frames after it pull
  `lag_ms` down; the stroke path is fitted to the model on screen (at most 2% of it off the model). The website lists
  only the on-model columns, and no lag for results without `dabs_off_model` (builds before 0.13.11).

Vertical sync is off unless `settings.vsync` is true. Recording the video (`settings.video`) reads every frame
back through pixel buffers and encodes on another thread; it costs about 1 to 2 ms per frame. The machine is not
otherwise controlled: other programs running at the same time slow it down.

## The file

```json
{
  "schema": "sculptforge-benchmark/1",
  "sculptforge": { "version": "0.9.7", "commit": "930f814" },
  "date": "2026-11-01T05:46:51Z",
  "hardware": {
    "cpu": "Apple MacBook Pro (16-inch, M1 Pro, 2021)",
    "logical_cores": 10,
    "ram_gb": 30.9,
    "os": "Arch Linux ARM (Linux 7.1.13-3-1-ARCH aarch64)",
    "gpu": "Apple M1 Pro (G13S C0), OpenGL 4.6 (Core Profile) Mesa 26.1.8",
    "framebuffer": [1920, 1080],
    "ui_scale": 1
  },
  "settings": {
    "vsync": false, "video": true, "pointer_hz": 240, "stroke_seconds": 6,
    "input": "...", "lag": "..."
  },
  "runs": [
    {
      "label": "20M", "triangles": 20971520, "vertices": 10485762,
      "build_seconds": 9.1, "ram_mb": 2410, "peak_ram_mb": 2702,
      "phases": [
        {
          "name": "stroke", "brush_radius_px": 60, "seconds": 6.0, "frames": 512, "fps": 85.3,
          "frame_ms": { "p50": 10.8, "p95": 19.0, "p99": 26.4, "max": 41.0, "mean": 11.7 },
          "lag_ms":   { "p50": 18.0, "p95": 35.0, "p99": 48.0, "max": 70.0, "mean": 20.1 },
          "lag_px":   { "p50": 12.0, "p95": 25.0, "p99": 33.0, "max": 48.0, "mean": 13.0 },
          "dabs": 1530, "pointer_samples": 1440, "path_px": 4300, "pointer_speed_px_s": 716
        },
        { "name": "large brush stroke", "brush_radius_px": 240, "...": "..." },
        { "name": "orbit", "seconds": 3.0, "frames": 600, "fps": 200.0, "frame_ms": { "...": "..." } }
      ]
    }
  ],
  "video": "sculptforge-benchmark-20261031-224651.mp4",
  "notes": "only present when something went wrong or the run was stopped"
}
```

Field notes:

- `sculptforge.commit` is the commit the build was configured from (`unknown` for builds outside git).
- `hardware.cpu` is the processor's name, or on ARM Linux the machine's model from the device tree.
- `runs[].ram_mb` is the resident memory at the end of that size's phases, `peak_ram_mb` the most during them
  (Linux; 0 elsewhere).
- Percentile objects always have `p50`, `p95`, `p99`, `max` and `mean`, in milliseconds or pixels.
- New fields may be added; readers should ignore fields they don't know. An incompatible change gets a new
  `schema` value.

## Submitting a result

1. Run proof mode on a quiet machine (close other heavy programs) with a release build or an official package.
2. Check the file: `python3 tools/benchmark/submit.py check mine.json` validates it and prints a summary.
3. Add it to the list: `python3 tools/benchmark/submit.py add mine.json --name "Your name or handle"
   [--machine "the computer"] [--video https://...]` appends a compact entry to `website/benchmarks/results.json`. Open a pull request with
   that change, attach the full JSON (and a link to the video, e.g. uploaded to YouTube) in the description.
   Or open a **Benchmark result** issue (`.github/ISSUE_TEMPLATE/benchmark_result.yml`) and paste the JSON;
   a maintainer checks it with `submit.py check` and adds it. Only SculptForge results are listed: we don't run,
   test against or publish other sculpting applications' numbers or output.

The benchmarks page (`website/benchmarks/index.html`) reads `results.json` and shows one row per mesh size and
submission: frame time and lag percentiles per phase, hardware, version.

## The scene pack

A public benchmark made to be compared across computers: a download of our own sculpts, one command, one file back.

```
sculptforge --benchmark-pack bench-pack --out results.json
```

`bench-pack` is the unpacked folder from the [benchmarks page](../website/benchmarks/index.html) (source: `bench/pack`,
built by `python3 tools/benchmark/make_pack.py build`). It works the same on Linux, macOS and Windows, uses temporary
settings (none of your own settings or files are read or changed), writes no video unless you add
`--benchmark-video FILE`, and takes about 5 minutes (`--benchmark-seconds S` shortens each stroke).

**The pack** is `pack.json` (schema `sculptforge-bench-pack/1`: name, version, `stroke_set`, and the scenes) and the
sculpt files it names. Each scene is a project, its Parts merged, divided `divide` times (each divide makes four times the
triangles); the manifest states the triangle count it must come out at and the run refuses a scene that doesn't match, so
every computer sculpts the same mesh. Version 1 has one sculpt, our generated Creature Head (CC0, `tools/starter`), in three
sizes:

| Scene | Tier | Triangles | Free memory it needs |
|---|---|---|---|
| `creature-floor` | floor | 5.8 million | about 1 GB |
| `creature-standard` | standard | 23 million | about 3.5 GB |
| `creature-high` | high | 92 million | about 14 GB |

`creature-floor` is the **floor tier test**: the entry-level size every supported computer should sculpt on, whatever its
graphics. The tier is a label for what the scene is meant for; every scene runs on every computer that has the memory
(one that hasn't is left out and named in `skipped`, which is a normal result on a small machine; a scene that
won't build, or a pack that is damaged or missing, exits with code 1). To see what the entry-level tier does on a bigger
machine, `SF_HW_SIMULATE=floor sculptforge --benchmark-pack ...` runs with the entry-level budgets; the result says so
(`settings.hw_simulate`) and is listed as simulated.

**The strokes** (`settings.stroke_set` = `pack/1`) are proof mode's standard ones, on each scene in order: Clay at 25, 60 and
120 px, Move (80 px), Smooth (60 px), a 240 px Clay brush and an orbit, each stroke 6 seconds of scripted pointer
samples at 240 a second through the input handlers.

**The result** is a `sculptforge-benchmark/1` file (above) with these additions, written without indentation (it is pasted
into an issue form, which holds 65,536 characters):

- `hardware`: `cpu`, `logical_cores`, `ram_gb`, `os`, `gpu` (renderer and OpenGL version as one text), `gpu_name` (the
  renderer), `driver` (the OpenGL version string, which carries the driver release on Mesa and NVIDIA), `framebuffer` and
  `hw_tier` (the hardware tier SculptForge put the computer in: `Floor`, `Standard`, `High` or `Extreme`). All of it is
  read by the program; nothing is typed.
- `settings.scene` = `pack-1`, `settings.stroke_set`, and `settings.pack` = `{name, version, sha256}`; the hash is of
  `pack.json` followed by each scene's file, in the manifest's order (`make_pack.py hash DIR`). Results of an altered pack
  are not listed; `bench/pack/hashes.json` holds the published packs' hashes.
- `runs[]`: one per scene, `label` = the scene id, `tier`, `triangles`, `vertices`, `build_seconds`, `peak_ram_mb`,
  `gpu_buffers_mb` and `worst_stall_ms` (the slowest frame or pen lift of the whole scene). Each `phases[]` entry has
  `frame_ms` (p50, p95, p99, max, mean), `fps`, `lag_ms` and `lag_px` for the strokes, and `worst_stall_ms`.

**Listing it.** Open a *Benchmark pack result* issue ([`benchmark_pack_result.yml`](../.github/ISSUE_TEMPLATE/benchmark_pack_result.yml)),
type a name or handle and a description of the machine, and paste `results.json`. A maintainer runs

```
gh issue view N --json body -q .body | python3 tools/benchmark/submit.py issue - --issue N
```

which refuses a file that doesn't validate (wrong schema, a pack that isn't the published one, a scene that failed), a name or
machine with a link, an address or markup in it, or an unticked consent box; prints the summary and anything implausible for
a moderator to look at (frame times no display loop reaches, frames that don't match the seconds, simulated hardware); and adds
a compact entry (hardware, version, per-stroke numbers) to `website/benchmarks/results.json`. The file stores no more than
the hardware text, the timings and the two lines the submitter typed: no names of people but the one they chose, no addresses,
no paths. The benchmarks page lists them with sortable columns (hardware, tier, frame times, lag, slowest frame).

## Benchmark takes (`--benchmark-script`)

Proof mode's strokes are fixed; for clips of real sculpting at real speed (b-roll with its numbers), a **take** plays a
UI test script's input instead:

```
sculptforge --benchmark-script take.sfui [project.sfproj] --benchmark-video take.mp4 [--benchmark-out take.csv]
```

- The take is a `.sfui` script (the UI test format, `src/app/UiTest.cpp`): `stroke`, `pen_stroke`, `orbit`, `camera`,
  `zoom`, `key`, `click`, `brush_size`, `wait` and the other input steps, plus the scene's set-up commands
  (`run new_sphere`, `run ui_look`, `run subdivide`...). The project after it, if any, is opened first; with none the
  take sets up its own scene. `tests/takes/sphere.sfui` is a short example.
- It plays in **real time** in the app's own interactive loop (the one you sculpt in, `App::run`): each frame the
  script moves on by the wall clock's time since the last frame, never by a fixed step, so a slow frame is a jump
  in the clip as it is for a person. `stroke` sends its pointer samples at 240 a second (each frame, the samples
  since the last one), like proof mode; `pen_stroke` sends 4 a frame. A step's own end is checked once a frame, so
  waits are at least as long as written.
- The proof mode HUD (bottom left: version, commit, frame times over the last second, stroke lag, GPU) and the script's pointer
  are drawn on top, and the frames go to the MP4 the same way as proof mode's: read back through pixel buffers,
  encoded by ffmpeg on its own thread at a constant 30 fps (a frame repeats while the app is slower), so the video
  is as long as the take. `--benchmark-no-video` records none; `--benchmark-vsync` keeps vertical sync on.
- The CSV has one row per frame: `frame`, `t_s` (since the take started), `frame_ms`, `stroking` (1 while a stroke
  is held), and `lag_ms` / `lag_px` as defined above (blank when no dab is on screen to measure), then `card_ms`, the
  graphics card's timer over that frame, and `before_ms`, how much of it was the processor's before the 3D view was drawn:
  `card_ms` less `before_ms` is the card's own share at most (both blank when the timer gave no answer). Its default name
  is the video's with `.csv`; with neither given both go in the current folder as `sculptforge-take-<name>-<time>`.
  A summary is printed at the end (frame percentiles, the slowest frame, stroke lag).
- It waits for the start-up to settle (a second, and no background job running) before the clock starts, and keeps
  half a second after the script's last step so the clip ends on the result. Esc stops it early.

Local only: no ports, no IPC, no update check, and no files read but the take and the project. Steps a take can't
play in real time or that reach outside it are handled when it loads: `shot`, `snapshot`, `remember`, `print`,
`dump_shortcuts` and every `expect*` are skipped with a warning; `run` with anything but a scene set-up command,
`env`, `drop`, `choose_file`, `answer_dialog`, `restart`, the phone and AI client steps and the rest are refused
and the take doesn't start (exit code 1). Settings are isolated as for any benchmark. Exit code 0 when the take
played through and the video and CSV were written. The one exception is for the project's own tests: with the
environment variable `SF_TAKE_TESTS` set, `run` takes any command, those that read and write files too; a take
can't set it itself.

`ctest -R bench_take_sphere` plays `tests/takes/sphere.sfui` and checks the CSV (a row per frame, the strokes'
lag, frame times adding up to the wall clock within 5%, at least the script's length) and, with ffprobe, that the
video is as long as the take within 5%.
