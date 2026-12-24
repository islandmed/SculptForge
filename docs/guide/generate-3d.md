# Image and text to 3D

![The Generate 3D window with a sketch loaded and the Hugging Face service selected](images/generate-3d.jpg)

> **In short:**
> - Turn a picture or a written description into a 3D model you can sculpt.
> - Use free Hugging Face models, your own ComfyUI server, paid services or an offline blockout.
> - Generate for form, then remesh for topology.

SculptForge can turn a picture or a written description into a full 3D model that you can sculpt straight
away. This chapter covers the **Generate 3D** window, the services it can use (free Hugging Face models, your
own ComfyUI server, paid fal.ai or Meshy, your own command line, or an offline blockout) and the offline image
tools: relief, inflate and stamp.

## How it works

Generate for form, remesh for topology: one pass is never asked to deliver both.

1. You give SculptForge an image (a sketch, concept art, a photo of a figurine) or a short description.
2. The service you picked reconstructs complete meshes, front, back, limbs and all: up to three **candidates** at
   once, shown side by side as a shaded thumbnail over a flat black silhouette.
3. You pick the strongest form. It becomes a Part, exactly as generated.
4. **Result** is one choice, made before or after generating. **Sculpting base** (the default) rebuilds the pick at
   once as a clean, even mesh to sculpt on: a Voxel Remesh, then a Quad Remesh into clean quads of moderate density
   with one subdivision level that holds the detail; the model as generated stays as a hidden Part, to Project Detail
   from later. **Reference** keeps the pick exactly as generated, every triangle, at full fidelity.
5. Every Part an AI made carries a provenance tag (provider, model, date, app version, pass): hover it in the Parts list. It is saved in
   projects and kept in glTF, USD and OBJ exports ([AI services and privacy](https://github.com/islandmed/SculptForge/blob/main/docs/ai-services.md#provenance-tag-on-ai-output)).

Nothing leaves your computer until you choose a hosted service and press **Generate 3D model**. For exactly
what is sent where, see [AI services and privacy](#privacy-and-model-licences) below.

## Open the Generate 3D window

Any of these opens it:

- Drop an image file (PNG, JPG, BMP, TGA, PSD or GIF) onto the SculptForge window. The image is loaded as the
  picture for the **From image** tab and the window opens.
- Open **Mesh > Generate 3D** and click **Generate 3D**.
- Press <kbd>F3</kbd>, type `generate` and press <kbd>Enter</kbd>.

The window has two tabs, **From image** and **From text**.

A picked model joins the scene as a new Part named **Generated**, placed beside your work. Only an untitled scene
you haven't touched (the starting sphere) is replaced by it.

## Generate from an image

1. On the **From image** tab, drop an image onto the box that says **Drop an image here** (or anywhere on the
   window), or click the box to choose a file. A preview and the image size appear; **Change image...** picks
   another. Dropping an image while **From text** shows switches to **From image**.
2. Pick a **Service**. The default is **Hugging Face - free models**.
3. Choose the service's **Model** and paste its key (see below). A key applies as soon as you paste it or press
   <kbd>Enter</kbd>: the panel says **Key saved (...)** with its last four characters, and **Remove key** takes it
   away. There is no separate Save step; the service and model you choose are kept for next time too.
4. The line above the button says where your image goes and who pays, for example "Sends to queue.fal.run.
   fal.ai bills your fal.ai key." Prices are on the service's own pricing page (fal.ai/pricing for fal.ai).
5. Click **Generate 3D model**. The first time for each service, the panel asks once: it shows what is sent, to
   which host and who pays, with **Allow and generate**, **Use local instead** and **Cancel**. See
   [Allowing a service](#allowing-a-service).
6. A progress bar shows the queue position and progress ("1 of 3 ready" with several candidates), the time so far.
   **Cancel** stops the job.

**Options** (folded under the button) holds what a first run doesn't need:

- **Model id** (fal.ai): any fal model id the list doesn't have.
- **Candidates** (1 to 3): how many shapes to make at once. Free and local services start at 3. Paid services
  (fal.ai, Meshy, Hyper3D, Tripo, Stability AI) start at 1, because each candidate is one generation billed to your key; above 1
  the window says how many are billed.
- **Remove flat background** (on by default) drops the flat plane a picture's background often becomes: a thin wall
  behind or a ground under the subject that covers most of the model's bounds. A relief or a coin on its own is
  kept. The status line says when a plane was removed. It also cuts a plain backdrop (a flat colour, a vignette, a
  rounded icon plate) out of the picture before it is sent, so the models don't build the backdrop too. A picture
  with a busy background gets the tip "Best results: a single object on a plain or transparent background."
- **The model you pick becomes**: **Sculpting base** or **Reference** (see below), with the remesh settings under
  **Advanced**.

### Allowing a service

Nothing goes to a service on someone else's computer until you allow it once. **Allow and generate** in the panel
remembers the service and starts the generation. You can also allow (or revoke) each service ahead of time in
**Edit > Preferences > AI > Online AI services**, with the **Allow** and **Revoke** buttons on each row. When an AI
tool you connected asks to generate, its **Allow this AI step?** dialog shows the same host and who pays, and **Allow
and generate** there allows the service as well. A script or AI tool that tries to send before then gets "Not sent:
... is not allowed yet", which names these buttons.

### Pick the strongest form

With more than one candidate, **Pick the strongest form** shows each one as a shaded thumbnail over its silhouette,
flat black on a light background. Judge the outline, not the detail: a strong silhouette sculpts well, and fine detail
is what you add next.

Click a picture or **Pick A** / **Pick B** / **Pick C**. If a service ignores the random seed and sends the same shape
twice, the window says "Same shape as A".

The others are discarded, unless **Keep the others as hidden Parts** is on: then they stay in the Parts list,
hidden ("Option A", "Option C"), in the same place as the pick, to compare or use later. **Discard all** drops every candidate. With one candidate there is nothing to
compare, so it lands at once.

### Result: sculpting base or reference

Generated meshes are uneven, often holey and full of overlapping pieces: good form, poor topology. Under **Result**
you choose, before or after generating, what the candidate you pick becomes:

- **Sculpting base: moderate density, clean quads** (the default). The moment you pick, the model is rebuilt as a
  Voxel Remesh, then a Quad Remesh into clean all-quad topology of about 32768 quads with one subdivision level
  projected onto the model so the detail survives: one click from form to topology. Step down to the quad cage with
  <kbd>Shift</kbd>+<kbd>D</kbd>. The model as generated stays as a hidden Part right below the base, named "Reference":
  divide the base, then click **Project Detail from the high-detail copy** to bring the fine detail back onto it. Undo
  goes back to the model as generated.
- **Reference: high fidelity**. The pick stays exactly as the service made it, every triangle, nothing rebuilt: sculpt
  on a base of your own and Project Detail from it, or export it as it is.

**Advanced** (under the Sculpting base choice) holds the remesh knobs: **Then Quad Remesh** (off: the even, watertight
triangle surface of the Voxel Remesh alone, about a second), **Resolution** (96 to 400, default 256: higher keeps more
detail; about resolution² / 2 quads) and **Keep a high-detail copy (hidden)**. **Use as sculpting base** does the remesh
again: after Undo, with another Resolution, or for a model you picked as a reference.

The status line reports the result, for example "Sculpting base ready: remeshed to 32768 quads (2 subdivision levels)".
Quad Remesh takes about 10 to 25 seconds on a typical model; the progress bar shows it and the window stays usable.

Every Part an AI made carries a **provenance tag**: hover it in the Parts list and the tooltip ends with
"AI: Hunyuan3D 2.1 (Tencent), Hugging Face, 2026-11-23, SculptForge 0.14.0 (sculpting base)". The tag names the public
provider and model only, never your own server, a file or a key; it follows Duplicate, Split and linked copies, is saved
in projects and kept in glTF, USD and OBJ exports; see
[AI services and privacy](https://github.com/islandmed/SculptForge/blob/main/docs/ai-services.md#provenance-tag-on-ai-output).

### Pictures that work well

- One character or object per image.
- A plain or transparent background. SculptForge crops the subject out of a transparent background, centres it
  on a square and scales it to at most 1024 pixels before sending it.
- The whole subject in frame, seen from the front or a three-quarter view.
- A clean concept turnaround pose works better than a busy illustration with scenery.

## Generate from text

1. On the **From text** tab, type one object into the box, for example "a stylised dragon head with curled
   horns" or "a cartoon fox sitting".
2. Pick **Hugging Face - free models**, **fal.ai**, **Meshy**, **Hyper3D**, **Tripo** or **ComfyUI - your server**. Text to 3D does
   not work with **My generator command** or **Offline blockout**.
3. Click **Generate 3D model**.

Which model runs depends on the service:

| Service | Text-to-3D model |
|---|---|
| Hugging Face | Hunyuan3D 2 mini Turbo (Tencent), or Hunyuan3D 2 if you chose it in **Model**. Any other choice uses Turbo |
| fal.ai | Rodin 2.5 (Hyper3D) when it is the chosen **Model** (Rodin 2.5 or Rodin 2.5 Fast), otherwise Hunyuan3D 3.1 Rapid (Tencent) |
| Meshy | Meshy's own text-to-3D model |
| Hyper3D Rodin (direct) | Rodin Gen-2.5 at the chosen **Tier** |
| Tripo (direct) | Tripo v3.1 (or v3.0), shape only |
| ComfyUI | The text workflow you choose (the bundled `text-to-3d` uses FLUX.1 schnell and Hunyuan3D 2.1) |

## Services

| Service | Cost and setup | Good for |
|---|---|---|
| **Hugging Face - free models** | Free, no account. A free token raises the daily allowance | Trying things out, personal work |
| **fal.ai - paid, your key** | Paid per generation, needs a fal.ai key | Reliable capacity, newer models |
| **Meshy - paid, your key** | Paid, needs a Meshy key | Meshy's own models |
| **ComfyUI - your server** | Free, runs on your own GPU or a studio server | Privacy, custom workflows, studios |
| **My generator command** | Free, any program you run locally | Your own model or a studio service |
| **Offline blockout (inflate silhouette)** | Free and instant, no network | Simple shapes, a quick start |

### Hugging Face (free)

This runs each model author's own public demo on Hugging Face's shared ZeroGPU hardware. Pick a **Model**:

| Model | Notes |
|---|---|
| Hunyuan3D 2.1 (Tencent) | The default. Detailed shapes, about 20 seconds, no token needed |
| TRELLIS.2 (Microsoft) | Best detail, MIT licence. Needs a Hugging Face PRO token (its free Space asks for more GPU time than a free account has); without one it stops and asks you to pick another model |
| Hunyuan3D 2 mini Turbo (Tencent) | The fastest, about 6 seconds |
| Hunyuan3D 2 (Tencent) | |
| Stable Fast 3D (Stability AI) | Quick and simple, removes the background itself |

If you never picked a model, SculptForge uses the default, so updates that change it reach you; a model you pick
(and save) is kept. If you pick TRELLIS.2 without a token, nothing is sent and no other model runs: Generate 3D stops and says
"TRELLIS.2 needs a Hugging Face PRO token (Edit > Preferences > AI). Pick another model, e.g. Hunyuan3D 2.1 or Stable Fast 3D."

The Hunyuan3D models' licence doesn't cover use in the European Union, the United Kingdom or South Korea. The
first time a Hunyuan3D model runs, a notice says so, and it stays in the **Model** picker's tooltip. See
[AI services](https://github.com/islandmed/SculptForge/blob/main/docs/ai-services.md) for each model's licence.

GPU time is rationed per person per day, there can be a queue at busy times, and a demo can be paused or
changed by its owner. To raise the allowance, create a free token with read access at
huggingface.co/settings/tokens and paste it into **HF token** or **Edit > Preferences > AI** (or set the `HF_TOKEN`
environment variable).
When the allowance runs out you see "Hugging Face's free GPU time is used up for now"; add a token, wait for
it to refill, or pick another model.

> **Warning:** The Hunyuan3D models are under the Tencent Hunyuan Community License, which does not cover use
> in the European Union, the United Kingdom or South Korea. If you work there, choose TRELLIS.2 (needs a Hugging Face PRO token),
> Stable Fast 3D or a paid service. Each model has its own licence; read it before using results commercially.

### Recommended models

Start from an image, then make it yours: a generated model is a starting point, and it lands as a clean base ready
for your brushes. The top of the Generate 3D window lists the models worth starting with, each with what one generation costs, a line
on what it is good at, and a **Get a key** button that opens the provider's own key page: **Tripo v3.1** (about
$0.20 a picture, $0.10 a description; about two minutes a picture: fast and good all-round), **Stability SPAR3D** (about $0.04: a rough shape in
seconds to sculpt over, pictures only), TRELLIS.2, Hunyuan3D 3.1 and Rodin 2.5 through fal.ai, and the free
Hugging Face models. Click one to choose it. All of it is optional and off with **Edit > Preferences > AI > Enable AI features**. The prices are the providers' list prices, read from their public pricing pages (the window shows the date) and can change;
every paid generation is billed to your own account with the provider. A free model whose Space is switched off or
slow to start says so there and is greyed out in the **Model** list, and Generate runs the first free model that is up.
When a paid service can't be reached, the free models take over if you have allowed them (see below).

### fal.ai, Meshy and Hyper3D (paid)

- **fal.ai**: choose a **Model** (TRELLIS.2, Hunyuan3D 3.1 Pro, Hunyuan3D 3.1 Rapid, Meshy 7.5, Meshy 6, Rodin 2.5 or
  Rodin 2.5 Fast) or type any fal model id into **Model id**. Rodin 2.5 (Hyper3D) works from an image or a
  description; SculptForge asks it for the shape only (GLB, no materials). Rodin 2.5 Fast is cheaper and
  low poly (up to about 20K triangles), fine as a blockout before remeshing. Paste your key from fal.ai/dashboard/keys into **API key**, or set
  `FAL_KEY`.
- **Meshy**: paste your key from meshy.ai (API settings) into **API key**, or set `MESHY_API_KEY`.
- **Hyper3D Rodin (direct)**: Rodin Gen-2.5 on Hyper3D's own service, from an image or a description. Choose
  a **Tier** (Extreme Low is the fastest; Extreme High costs more credits) and paste your key from the API
  dashboard at hyper3d.ai into **API key**: the key goes into the system keychain. It
  stays off until you add a key. Your image or description goes to Hyper3D (api.hyper3d.com) and nowhere else,
  and SculptForge asks for the shape only (GLB, no materials). Basic API access (Creator plans) covers Extreme
  Low and Low; the other tiers need Full access.

- **Tripo (direct)**: Tripo v3.1 on Tripo's own service, from an image or a description, asked for the shape only
  (the cheaper tier). Paste your key from developers.tripo3d.ai into **API key**: the key goes
  into the system keychain. It stays off until you add a key, and your image or description goes to Tripo
  (openapi.tripo3d.ai) and nowhere else.
- **Stability SPAR3D (direct)**: Stable Point Aware 3D on Stability AI's own service, from a picture only: a rough
  shape in a few seconds, to sculpt over. Paste your key from platform.stability.ai (Account > API keys) into
  **API key**; the key goes into the system keychain. It stays off until you add a key, and your picture goes to
  Stability AI (api.stability.ai) only when you click **Generate 3D model**, at most 1024 px. Powered by Stability AI.

Generations are billed to your account with that service. Errors such as "The API key was rejected", "Out of
credits on this account" or "Rate limited" come from the service.

### ComfyUI (your own server)

Runs any ComfyUI workflow on your own computer or a studio GPU server, with whatever models it has. Nothing is
sent anywhere else.

1. Start ComfyUI. It listens on `http://127.0.0.1:8188` by default. If SculptForge runs on another computer,
   start ComfyUI with `--listen` (only on a network you trust: ComfyUI has no login).
2. Install the models your workflow needs. The bundled Hunyuan3D 2.1 workflow needs
   `hunyuan_3d_v2.1.safetensors` in `ComfyUI/models/checkpoints`.
3. In **Generate 3D**, pick **ComfyUI - your server**, enter the **Server** address and click **Test
   connection**. A good answer looks like "Connected: ComfyUI 0.42.0 - NVIDIA GeForce RTX 4090 (24.0 GB)".
4. Choose a **Workflow**: a bundled one, or **Other file (API format)...** for your own.
5. Click **Generate 3D model**. The progress bar shows your place in ComfyUI's queue.

ComfyUI gets your picture in its own proportions (a wide picture stays wide, with a little empty margin around the
subject) at up to **Image size** 1024, 1536 or 2048 pixels on the longer side. The default is 1024; raise it if your
GPU has the memory to spare.

Bundled workflows:

| Workflow | Tab | Needs |
|---|---|---|
| `hunyuan3d-image-to-3d` | From image | The Hunyuan3D 2.1 checkpoint (7.4 GB) and a GPU with about 10 GB of memory |
| `text-to-3d` | From text | FLUX.1 schnell, BiRefNet and Hunyuan3D 2.1 (about 25 GB of downloads) and a GPU |
| `sculptforge-inflate` | From image | The ComfyUI-SculptForge node pack; no GPU. A quick blockout to check your setup |

Your own workflows must be saved in ComfyUI's **API format** (in ComfyUI: **Workflow > Export (API)**). To
tell SculptForge where the inputs go, give nodes these titles:

| Node title | What SculptForge does |
|---|---|
| `sf_image` | Puts the uploaded picture into this Load Image node. Without one, the first Load Image node is used |
| `sf_prompt` | Puts your description into this node's `text`, `prompt` or `string` input. Without one, the first CLIP Text Encode not titled "negative" is used |
| `sf_seed` | Sets the seed. Inputs named `seed` or `noise_seed` get it too |

SculptForge imports the first mesh file the workflow saves (Save GLB, Preview 3D and most 3D node packs work).
For error messages and their fixes, see [Troubleshooting](troubleshooting.md#comfyui-errors).

### My generator command

Runs any command line on your computer: a local open-source model, a studio service, or a script that calls a cloud
API. Type the command into the box. It must contain `{input}` (replaced with the image path) and `{output}` (replaced
with the path to write, ending in `.glb`).

Both are quoted for you, so don't add quotes. The command must write a GLB file to `{output}` and exit with status 0.

If the command exits with a non-zero code but still wrote a GLB that loads, SculptForge imports it and says so in the
status line ("Your generator exited with code 1 but wrote a mesh; it was imported."). If it wrote nothing usable, the
error names the exit code (or the signal that stopped it) and the last line the command wrote to its error output; the
last 20 lines go to the log (**Help > Copy log to clipboard**).

The box starts with a command that runs SculptForge's own silhouette inflation, which is a quick way to check
that the pipeline works:

```text
sculptforge-cli --set input={input} --set output={output} -c 'image_inflate path=$input subdivisions=2; export_glb path=$output'
```

A wrapper for your own model can be as small as this:

```python
# my_generator.py {input} {output}
import sys
image_path, output_path = sys.argv[1], sys.argv[2]
# load your model, run it on image_path, write a .glb to output_path
```

Keep API keys in environment variables that your script reads, not in the command line.

### Offline blockout

**Offline blockout (inflate silhouette)** inflates the outline of the picture into a rounded, closed mesh. It
is instant and needs no network, but it is a puffy blockout, not a reconstruction: fine for simple shapes, not
for characters.

## Your settings and keys

Generate 3D keeps what you choose (service, model, ComfyUI address, generator command) in your `ai.json` settings
file as you change it, so it is set the next time you start SculptForge. Keys and tokens go into the system keychain
the moment you paste them, never into `ai.json`; **Remove key** deletes one. See
[where settings live](troubleshooting.md#where-settings-live).

## Quick shapes from an image (offline)

The **From image** tab also has three offline tools under **Quick shapes (offline)**. They need no network and
run instantly. The same tools are in **Mesh > Generate 3D** as **Relief**, **Inflate** and **Stamp**.

| Tool | What it makes | Settings |
|---|---|---|
| **Silhouette blockout** > **Inflate** | A rounded, closed base mesh from the outline. Replaces the scene | **Thickness** (0.2 to 2, lower is flatter), **Detail** (64 to 384) |
| **Relief** > **Make relief** | A height-field relief: light areas rise. For logos, coins, emblems, height maps and texture photos. Replaces the scene | **Depth** (0.01 to 0.5 of the width), **Detail** (64 to 1024), **Dark is high** |
| **Stamp onto model** > **Stamp from this view** | Projects the image onto the current model from the current view as surface detail, into the active sculpt layer | **Depth** (0.001 to 0.1 of the model size), **Dark is high** |

> **Tip:** Stamp writes into the active sculpt layer, so add a layer first (**Tool > Layers**) if you want to
> dial the detail in and out afterwards. See [Layers and blend shapes](layers.md).

## After generating

Generated meshes are a starting point. A typical next pass:

1. Check the size of the remeshed result in the bar along the top (the triangle count). If the detail is too soft, divide once more
   (<kbd>Ctrl</kbd>+<kbd>D</kbd>) and **Project Detail from the high-detail copy**, or press **Use as sculpting base**
   again with a higher **Resolution** (under **Advanced**) after Undo. **Tool > Remesh** has Quad Remesh (first) and Voxel Remesh for
   another pass.
2. Turn on **X** symmetry if the subject is symmetrical, and sculpt the forms with Clay Block, Move and Sharp Crease ([Sculpting and brushes](sculpting.md)).
3. Save a project (<kbd>Ctrl</kbd>+<kbd>S</kbd>).

## From scripts and agents

The same services are available as commands, in the console, `sculptforge-cli`, Python and MCP agents:

```sh
# free, no token (Hunyuan3D 2.1 on Hugging Face, the default)
sculptforge-cli -c 'image_to_3d path=hero.png; export_glb path=hero.glb'

# TRELLIS.2, best detail, with a Hugging Face PRO token (without one it stops and asks you to pick another model)
HF_TOKEN=hf_... sculptforge-cli -c 'image_to_3d path=hero.png model=trellis-2; export_glb path=hero.glb'

# keep a flat background plane the service made (removed by default; remove_flat_background does it later)
sculptforge-cli -c 'image_to_3d path=hero.png remove_background=false; export_glb path=hero.glb'

# voxel remesh instead of the default Quad Remesh
sculptforge-cli -c 'image_to_3d path=hero.png remesh=voxel; export_glb path=hero.glb'

# fal.ai, keeping the raw (not remeshed) result
FAL_KEY=... sculptforge-cli -c 'image_to_3d path=hero.png service=fal model=fal-ai/trellis-2 remesh=false; export_glb path=hero.glb'

# text to 3D on your own ComfyUI, repeatable with a seed
sculptforge-cli -c 'text_to_3d prompt="a carved stone owl" service=comfyui url=http://gpu-box:8188 seed=42; export_usd path=owl.usdz'

# is the ComfyUI server up?
sculptforge-cli -c 'comfyui_check'

# offline tools
sculptforge-cli -c 'image_relief path=logo.png depth=0.08; export_stl path=logo.stl'
sculptforge-cli -c 'image_inflate path=sketch.png thickness=0.7; save_project path=blockout.sfproj'
```

| Command | Key parameters |
|---|---|
| `image_to_3d` | `path` (required), `service` (`huggingface`, `fal`, `meshy`, `comfyui`, `command`, `inflate`), `model`, `workflow`, `url`, `seed`, `remesh` (`quad`, the default; `voxel`; `false`), `resolution` (64 to 512, default 256), `levels` (quad: 0 to 2 subdivision levels, default 1) |
| `text_to_3d` | `prompt` (required), `service` (`huggingface`, `fal`, `meshy`, `comfyui`), `model`, `workflow`, `url`, `seed`, `remesh`, `resolution`, `levels` |
| `image_relief` | `path` (required), `depth` (default 0.12), `resolution` (default 384), `invert` |
| `image_inflate` | `path` (required), `thickness` (default 1), `resolution` (default 160), `subdivisions` (default 1) |
| `image_project` | `path` (required), `depth` (default 0.03), `invert`. Projects from the front (+Z) |
| `comfyui_check` | `url` |

Without `service=`, commands use the settings you saved in the app. See
[Scripting and automation](scripting.md).

## Privacy and model licences

- Your art is never uploaded or used for training. AI features run only when you use them and can be turned off. Off (**Edit > Preferences > AI**, or `SF_AI=off`) hides Generate 3D; Relief, Inflate and Stamp stay. See
  [Turning AI off](interface.md#turning-ai-off).
- SculptForge has no servers of its own and no telemetry. A hosted service receives only the prepared image
  (or your text) and your key or token, if any.
- The free Hugging Face option runs the model authors' own demos; SculptForge does not host or bundle any
  model.
- Each model has its own licence: TRELLIS.2 is MIT; Hunyuan3D models use the Tencent Hunyuan Community License
  (not for use in the EU, UK or South Korea); Stable Fast 3D uses the Stability AI Community License (free
  under US $1M annual revenue). Read the licence before commercial use.
- With ComfyUI, the picture goes only to the server address you entered.
- Before the first request to a hosted service (each Hugging Face Space family, fal.ai, Meshy, Hyper3D, Tripo, Stability AI, or a
  ComfyUI on another computer), the panel says what is sent, where, and who pays, and nothing goes until you press
  **Allow and generate** (or **Allow** in Edit > Preferences > AI). See [What leaves your computer](interface.md#what-leaves-your-computer).

The full table of what is sent where is in `docs/ai-services.md` in the SculptForge repository.

## See also

- [Sculpting and brushes](sculpting.md): refine the generated model
- [Subdivide, Remesh, Decimate and LODs](geometry.md): Quad Remesh and voxel remesh in detail
- [Gaussian splats](splats.md): start from a phone capture instead of a picture
- [Scripting and automation](scripting.md): batch generation from the command line
- [Troubleshooting](troubleshooting.md#ai-services): quota and connection messages
