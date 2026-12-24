# The Blender bridge

SculptForge and the **SculptForge Bridge** add-on for Blender (`addons/blender/sculptforge_bridge`) exchange
meshes the way the Bridge does: through files in a shared folder, with each side polling the other's
list. User documentation: [docs/guide/blender.md](guide/blender.md).

Code: `src/io/BlenderBridge.h/.cpp` (folder, manifest, send/receive), `src/io/BlenderCommands.cpp`
(`blender_send`, `blender_receive`), `src/app/PanelBlender.cpp` (File > Blender, polling, heartbeat),
`addons/blender/sculptforge_bridge/exchange.py` (the add-on's bpy-free side: folder, manifest, Bridge file, faces) and
`__init__.py` (Blender UI, mesh <-> arrays). Tests: `tests/test_blender_bridge.cpp` (also `blender_splats_round_trip`),
`tests/blender/test_exchange.py` (numpy, against `sculptforge-cli`), `tests/blender/test_in_blender.py` (a real
Blender or the `bpy` wheel; CI), `tests/ui/blender_bridge.sfui`.

The add-on borrows ideas and the Bridge file conventions from [GoB](https://github.com/JoseConseco/GoB) (GPL), the
Blender exchange add-on by Daniel Grauer, JoseConseco and contributors; no GoB code is copied.

## Why files and Bridge files

- **No sockets**: nothing to configure, nothing listening, works in sandboxes that allow files, and a crash on one
  side leaves the other unaffected. Polling is a `stat` of one file a second.
- **Bridge files** (docs/bridge-format.md) already carry everything both sides keep per mesh: positions, triangles and quads,
  per-corner UVs, per-vertex vertex paint and mask, per-face face groups. SculptForge reads and writes it, and it is
  simple to write from Python with numpy. A second mesh format was not needed.

## The folder

`$SCULPTFORGE_BLENDER_EXCHANGE`, else `<app data>/blender`, where `<app data>` is SDL's pref path
(`~/.local/share/SculptForge/SculptForge`, honouring `XDG_DATA_HOME`; `%APPDATA%\SculptForge\SculptForge`;
`~/Library/Application Support/SculptForge/SculptForge`). The add-on computes the same path (and lets the user
override it in its preferences).

| Path | Written by | Contents |
|---|---|---|
| `to_sculptforge/manifest.json` + `r<rev>_<k>.<ext>` | the add-on | what Blender sent |
| `to_blender/manifest.json` + `r<rev>_<k>.<ext>` | SculptForge | what SculptForge sent |
| `app.json` | SculptForge, at start | `{"path": executable, "version": ..., "addon_version": ...}`: the AppImage (`$APPIMAGE`), the `.app` bundle, or the binary; `addon_version` is the add-on this SculptForge comes with |
| `addon.json` | the add-on (1.3.1+), at start when the folder exists and on every send | `{"version": add-on, "blender": Blender's version}` |
| `alive.json` | SculptForge, every 2 s once `to_sculptforge/` exists | `{"pid": ..., "time": unix seconds}`; removed on exit |

Writers write the Bridge files first, then the manifest through a temporary file and a rename, so a reader never
sees a half-written list. File names carry the revision, so a send never overwrites a file the other side may
still be reading; after writing the manifest the writer deletes its earlier files (ignoring files still open on
Windows).

## The manifest

```json
{
  "format": "sculptforge-bridge",
  "version": 1,
  "revision": 12,
  "sender": "blender",
  "sender_version": "4.2.3",
  "addon_version": "1.3.1",
  "time": 1761300000.5,
  "objects": [
    {"name": "Suzanne.001", "file": "r12_000.<ext>",
     "matrix_world": [[1, 0, 0, 0.5], [0, 1, 0, 0], [0, 0, 1, 2], [0, 0, 0, 1]]}
  ]
}
```

- `version` is 1, or 2 when SculptForge places an object by `matrix_world` or names an `instance_of`: add-ons before
  1.3.0 ignore both (every such object would land at the origin), and refuse a newer version with "update the add-on"
  (1.3.0 also refuses it: it reads version 1 only). The add-on writes 1 and reads up to 2 (1.3.1+).
- Versions: SculptForge names the add-on it comes with in `app.json` (`kBlenderAddonVersion`, kept equal to
  `blender_manifest.toml` by `build_addon.py --check`); the add-on writes its own in `addon.json` and in its manifests
  (`addon_version`). When the add-on is older (no `addon.json` after a send from Blender means older than 1.3.1), SculptForge
  adds a plain "install sculptforge_bridge.zip from this release" sentence to its send and receive messages and to
  **File > Blender**; the add-on shows the same in its panel, its preferences and its messages.
- `revision` is the previous manifest's plus one. A reader loads a manifest whose revision differs from the one
  it loaded last (not "greater": a deleted folder restarts at 1). It reads the revision once a
  second rather than trusting file times (Windows copies keep them; FAT and network drives store them coarsely).
- `name` is the exact Blender object name (UTF-8); the Bridge file's own name is GoB's ASCII escape of it. In SculptForge
  it is the Part's `bridgeName` (shared with the Bridge; saved in projects), so the next send updates the same object.
- `file` must be a plain file name in the same folder (`..`, `/`, `\` and `:` are refused).
- `matrix_world`: the object's matrix, rows as Blender prints them, Z-up. Blender -> SculptForge: the Bridge file
  holds the mesh in object space and SculptForge places it with `A * M * A^-1` where `A` maps Blender
  `(x, y, z)` to SculptForge `(x, z, -y)` (metres both). SculptForge -> Blender: a Part that was moved (a Linked Duplicate
  moved on its own, #94) goes in its own space with its matrix (`A^-1 * M * A`, any rotation, scale, even mirrored);
  the add-on sets it on a new object, and for an existing one puts the mesh into the object's own space with the
  inverse of its current `matrix_world`. A Part that was not moved has no matrix: its mesh is in world space and the add-on
  applies that inverse.
- `instance_of` (SculptForge -> Blender, optional): the name of the entry whose mesh this one shares: a Linked Duplicate.
  `file` is that entry's file (written once) and `matrix_world` places this copy; the add-on makes the object with the
  same mesh data (Blender's linked duplicate) or relinks the object of that name from an earlier send. An older add-on
  ignores the key and makes separate objects from the file, at the origin. The Part names go as the object names
  ("Cube link 1"); a Part linked to others is sent by its own name, never the shared mesh's Bridge name.
- `shapes` (optional, both directions): a file beside the Bridge file with the object's sculpt layers / shape keys. The Bridge
  file then holds the base shape (every layer at zero, the Basis). SculptForge -> Blender: the add-on turns it into shape
  keys (a Basis, then one key per layer with its name and weight; the 52 ARKit facial shapes keep their names); the offsets
  are world space. Blender -> SculptForge: one entry per shape key but the Basis, in the key list's order, each the key's
  points minus the Basis's (not relative to its "relative to" key), at the key's value; the offsets are in the object's own
  space like the Bridge file, and SculptForge applies the linear part of `matrix_world` to them as it does to the positions.
  SculptForge reads each entry as a sculpt layer with that name and weight. A file for another vertex count is skipped with
  a note. Layout (little endian):
  `"SFSHAPES"`, u32 version 1, u32 vertex count, u32 shape count, then per shape u32 name length, the UTF-8 name,
  f32 weight, u32 count N, u32[N] vertex indices, f32[3N] offsets in Blender's axes (metres). A shape with N = 0 is kept.
  Older add-ons ignore the field (and then get the base shape without the keys).
- `multires` (optional, both directions; older readers skip the key, so the version stays 1): `{levels, top, pure}`, Divide
  levels for Blender's Multires modifier. `file` then holds the **base** mesh and `top` / `pure` are Bridge files of the top
  level and of the same level without detail (the base subdivided smoothly `levels` times), all in the same space as `file`
  (SculptForge -> Blender: world space; Blender -> SculptForge: object space with `matrix_world`). Blender keeps one
  displacement field at its top level (lower levels are samples of it, on the limit surface), so the top level travels
  exactly and the lower ones are whatever each program derives. Each program numbers a subdivided mesh its own way
  (SculptForge: the coarse vertices, then one per edge, then one per polygon; Blender's Multires another order), so the
  receiver pairs the vertices of its own `pure` level with the sender's by position (nearest, within one mean edge length,
  all different) and checks that the faces then agree (`exchange.multires_pairing`, `blenderMultiresToMesh`); if not it
  keeps the base and says why. SculptForge sends this for stacks of smooth Catmull-Clark levels without sculpt layers
  (top level up to 4 million triangles: `src/io/BlenderMultires.h`); the add-on for a Multires modifier shown in the viewport
  on an object without shape keys, with **Modifiers: Keep live**. The add-on builds the modifier with `multires_subdivide`
  (Catmull-Clark) and sets the top level with `multires_reshape` from a copy in Blender's numbering.
- Version: readers refuse a manifest with a higher `version` and say which side to update.

- `splats` (optional, beside `objects`; older readers skip the key, so the version stays 1): Gaussian splat objects, each
  `{name, file, matrix_world}` with a standard 3DGS PLY (`f_dc_*`, `f_rest_*` channel-major, logit `opacity`, log
  `scale_*`, `rot_*` as w, x, y, z; SH up to degree 3). The PLY holds the splats **as they are in the object**, in
  both directions: nothing is rotated or baked, so view-dependent colour (spherical harmonics) keeps pointing the
  right way. SculptForge keeps one capture: the first entry is loaded, with `SplatCloud::transform` set to
  `A * matrix_world` (`splatPlacementFromBlender`: scale made uniform, rotation orthonormal), and it sends its capture
  back with `A^-1 * transform` as the matrix. So Flip / Turn 90 / Fit in SculptForge move the Blender object, not the data.

## Faces, winding and in-place updates

The add-on writes each Blender polygon as one Bridge file face: triangles and quads as they are, n-gons as the fan
`(0, i, i+1)`. For an object whose matrix has a negative determinant (mirrored), every polygon is written reversed,
so the faces point out once SculptForge applies the matrix; nothing on the SculptForge side knows about it.

SculptForge sends the faces back as it received them: imported quads stay paired (`Mesh::quadPartners`) and are
written as the same quads, possibly starting at another corner; triangles stay triangles (`blender_send` writes
quads only for meshes with kept quads, so an n-gon fan is never re-paired into a quad).

On receive the add-on triangulates the object's current mesh the same way (reversed again for a mirrored object)
and compares the face lists, each face rotated to start at its smallest vertex. Equal: only positions and
attributes are written, mapped back to Blender's loops through the triangulation (n-gons, edges and every other
attribute stay). Different: the mesh is rebuilt (`clear_geometry` keeps materials) from the received triangles and
quads, reversed back for a mirrored object.

## Attributes

| Blender | Bridge file / SculptForge |
|---|---|
| active UV map (per loop) | UVs per face corner (V flipped in the file, as GoB does) |
| active colour attribute, point or corner domain (`color_srgb`) | vertex paint (sRGB bytes; corner colours are averaged per vertex) |
| `.sculpt_mask` (float, point) | mask (1 = masked). A send without a mask section removes `.sculpt_mask` |
| `.sculpt_face_set` (int, face) | face group = face set - 1 (16-bit, renumbered if out of range) |

## Gaussian splats (Blender 5.3+)

Blender 5.3 (`projects.blender.org` PR 163102, design issue 159470) stores splats as a point cloud whose `type` is
`'GAUSSIAN_SPLAT'`, with the attributes `scale` (linear: the PLY's log already exponentiated), `rotation` (quaternion),
`radiance:base` (a float4: the band-0 coefficient `f_dc` and the linear opacity) and `radiance:sh_<k>` (a float3 per
further coefficient, in PLY order: the k-th of `f_rest` for red, green and blue). It imports PLY (the importer
recognises splats by `f_dc_*`, `opacity`, `scale_*`, `rot_*` and no faces), SPZ, glTF and USD, also on a viewport
drop, and has **no export**. The add-on therefore

- **receives** through `bpy.ops.wm.ply_import` (Blender's own decoding; identity axes, the matrix is set from the manifest)
  and swaps the data into an object of the same name, so its collections, materials and modifiers stay;
- **sends** by reading the attributes with `foreach_get` and writing the PLY itself (`splats.py`, numpy only);
- adds **File > Export > Gaussian Splats (.ply)** (world space by default: `splats.baked`; a turned splat keeps band 0
  only, like `SplatCloud::bakeTransform`) and a `FileHandler` for the compact `.splat` format on viewport drops;
- refuses cleanly on older Blenders (`splats_supported()` looks for the enum value): a message, no change.

Apply Transform on a splat object is wrong in Blender 5.3 (it does not update rotation and SH), which is one more
reason the placement travels as a matrix. Blender assumes sRGB splats. Tests: `test_exchange.py` (PLY, `.splat`, baking,
a round trip through `sculptforge-cli`), `test_in_blender.py` `test_splats` (import, attributes against the PLY, the
round trip through SculptForge, export, `.splat`), run against bpy 5.3.0 in CI; 4.2 and 5.2 check the refusal.

## Starting SculptForge

On send, the add-on treats SculptForge as running when `alive.json` is less than 6 seconds old. SculptForge beats
as soon as it starts (once `to_sculptforge/` exists), every 2 s after that, and right after its own Send to
Blender. On the very first send (when it creates `to_sculptforge/`) the add-on waits up to 2.5 s for a beat, and
within a minute of starting SculptForge itself up to 5 s, so a slow start never gets a second copy. Otherwise it starts SculptForge with `--blender` (macOS: `open -n <app> --args --blender`), found from
the add-on preference, `app.json`, `PATH`, then the usual install folders. `--blender` loads the pending send at
start; without it, a send that was already there when SculptForge started is not loaded by itself.

In Blender, automatic receiving starts after the session's first send (so opening another .blend file never pulls
in an old SculptForge send); **Receive** always loads the current one.

## Packaging

`addons/blender/build_addon.py --out DIR [--check]` writes `sculptforge_bridge-X.Y.Z.zip` (an
extension: `blender_manifest.toml` at the root) and `sculptforge_bridge-X.Y.Z-legacy.zip` (a `sculptforge_bridge/`
folder for **Add-ons > Install from Disk**), with fixed timestamps. CMake: `--target blender_addon`; ctest
`blender_addon_package` runs the checks. The release workflow (betas too) attaches both, plus `sculptforge_bridge.zip`
(version-less, for the website's link), under the add-on's own version: a stamped `--version` would no longer match
`kBlenderAddonVersion`, and `--check` refuses it.

## Classic sculpting keys in Sculpt Mode

`addons/blender/sculptforge_bridge/classic_keys.py`: the add-on preference `classic_keys` adds items to the add-on
keyconfig's "Sculpt" keymap (`key_table()`) and removes exactly those again (`disable()`, also on unregister).
Add-on keymap items take priority over Blender's own while they exist. Things that differ between versions,
found by running real Blender 4.2.23, 5.2.3 and 5.3.0 headless (CI runs the same three through the bpy wheel):

- The radial controls' unified size / strength are `tool_settings.unified_paint_settings` in 4.2 and per mode,
  `tool_settings.sculpt.unified_paint_settings`, in 5 (`_unified_path()`).
- Brushes: 4.3+ activates Essentials brush assets (`brush.asset_activate`); 4.2 sets the `builtin_brush.*` tool,
  which needs a 3D View, so without one (scripts) it assigns the brush with that `sculpt_tool`.
- `hasattr(bpy.ops.x, "y")` is always true; check operators with `get_rna_type()` and versions with
  `bpy.app.version`.
- `paint.hide_show`'s `area` items are `'OUTSIDE'` and `'Inside'` (sic): enum settings are matched ignoring case.
- `object.subdivision_set` doesn't add Multires in 5.2's Sculpt Mode, so Ctrl+D is our own operator
  (`multires_subdivide`).
- Headless Blender has no sculpt PBVH: `paint.mask_flood_fill` (used by Ctrl+W) crashes there, so the test only
  checks that operator's poll.

`tests/blender/test_in_blender.py` checks every item's operator and settings, the data paths in Sculpt Mode, the
brush picks, level step / Add Level and that turning the preference off or disabling the add-on leaves Blender's keymap as it
was. It also checks vector displacement maps both ways (see core/Vdm.h): SculptForge's exported EXR read by
Blender equals its .sfvdm row for row (Blender's pixels start at the bottom), and Blender's 32-bit ZIP / PIZ and
16-bit EXRs load in SculptForge unchanged.

To run it here (an M1 under Asahi Linux, x86-64 Blender under FEX): the official Linux tarballs run headless as
`muvm -- blender -b --factory-startup -noaudio --python-exit-code 1 --python tests/blender/test_in_blender.py --
--cli build/sculptforge-cli` (redirect the output to a file: muvm doesn't pass it through). The GUI doesn't start
there (no GL on the x86 side).
