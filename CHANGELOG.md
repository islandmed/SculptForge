# Changelog

All notable changes to SculptForge are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.16.28] - 2026-12-31

Android only (Google Play and the members' download). On Windows, macOS, Linux and iPad the newest version is 0.16.27.

### Changed
- **Android icon:** the app shows the SculptForge lion head, with a one-colour version for phones that tint their icons.

### Fixed
- Android: picking a project from the system's file list a second time no longer replaces what you saved in it since. Your
  saved version stays under **File > Open Recent**, the picked file opens beside it, and a line says so.
- Android: a model picked from **Recent** or **Downloads** in the system's file list opens. It was taken for a project
  before. A file of a kind SculptForge doesn't open, an empty one or one that can't be read now says that.

## [0.16.27] - 2026-12-28

### Fixed
- SculptForge could crash when you used the Cloth brush on a model of two million points or more after sculpting on a
  smaller one. Dark speckles from the same cause are gone too.

## [0.16.26] - 2026-12-26

### Changed
- **Membership screen, first sign-in:** a device the membership service refuses is now told to sign in again in a
  minute, and with a new code to sign in right there; the line no longer names Check again or Replace code, which that
  screen doesn't have. In every language.
- Each dab of a big brush on a dense mesh takes less work: the search tree under the brush is brought up to date from
  each corner once instead of three times a triangle. The list the brush search prepares while the app is idle holds
  what this needs; the two together take about 175 MB at 28 million triangles, and where memory is short the app does
  without. The result of each dab is the same.
- **Big brushes on very dense meshes** need less time for each dab. From about 1 million triangles up, the app
  prepares a list for the brush search in short steps while it is idle, for the active Part only and never with
  Dynamic topology on; until it is ready the brush searches as before. The list takes about 175 MB at 28 million
  triangles, and where memory is short the app does without. The result of each dab is the same either way.
- Still open on very heavy models (around 28 million triangles): the stroke can lag behind the pen, and quick strokes
  drawn one right after another can get fewer dabs than in 0.16.25. If you see that, draw a little slower: slower
  strokes get more dabs.
- The Sculpt Timeline notes a big stroke's points in one pass on all processor cores, instead of two passes on one.

### Fixed
- Some projects with damaged numbers in them open again instead of showing an empty view or closing the app: what
  can't be read goes back to the base shape, and a message says so. Keep a copy of the file before you save. Spikes
  that an earlier stroke left in a model stay.
- Switching **Backface culling** while the last dabs of a stroke are still being worked out no longer changes those
  dabs: it counts for the ones after it.
- On Linux with Wayland, strokes could go missing with pens that go on reporting a hover distance while they touch,
  such as the Wacom Intuos Pro. They should now all start. Checked with simulated pen events; we haven't tried this
  version with a real pen, so please tell us how it goes (#280, thanks @sashokbg).
- With Backface culling on, the pen no longer passes over a face that lies just behind one turned away from you.
- On models of more than two million points, moving a layer's weight or a face shape, or pressing Play on a layer,
  right after a stroke no longer disturbs the stroke.
- On a very dense model, undo and redo of a stroke that moved a large part of it are quicker: the picking tree was
  brought up to date on one processor core, now on all of them.
- On a very dense model, undo of a stroke that moved a large part of it is quicker for a second reason: the shading of
  the hollows was worked out several times over, now once.
- Esc while a stroke is still being finished keeps saying what it cancelled.

## [0.16.25] - 2026-12-24

### Added
- **Ctrl+Z undoes selections** in Polygon mode, in order with the edits. With symmetry on, **Merge** and **Collapse**
  mirror, and moved points stop at the middle. Edge **Extrude** previews while its Distance slider moves. Reported by
  chet9999 on Discord.

### Changed
- Fast Big Brushes is gone. It could change the shape of strokes with a big brush, above all fast ones. If you had it
  on, big brushes on very dense models are slower now.
- In Polygon mode, turning the gizmo off (Q) stays in the mode; Esc, the button or a brush leaves it.
- **Membership screen, signed in:** when the regular check of a stored member code gets no answer, the screen now says
  why in one line (no connection, too many tries, the service couldn't answer, or the service didn't accept this
  device with the code) with **Check again** (one try, then a minute's wait). A refusal that stays points to a new
  code under **Replace code**. In a build that sells the app, a membership that doesn't include it says so plainly,
  and while the answer is missing the screen speaks to yearly members and everyone else alike instead of asking all to
  wait.
- **Clay with a big brush on dense models is faster**: it needs less time for every dab.
- The first brush dab after opening a very dense model starts sooner.

### Fixed
- Apple silicon and other ARM machines: brushes now round their numbers the way they do on a PC.
- With Symmetry on one axis and Dynamic off, **Layer** drawn close to the middle line left a stepped line and zigzags
  on one half of the model only. They are gone, and the two halves come out alike. With Dynamic on, with several axes
  at once or with radial symmetry nothing changes yet. Where the two bands meet on the middle line a valley stays, as
  Layer never stacks its height: hardly any with the pen right beside the line; with the pen half a brush radius away,
  the middle is about half as high as the band. On steep forms such as a nose, the bands can come out up to a fifth
  lower close beside the middle line, the same on both halves.
- A stroke no longer gets lost when you switch on Polygon mode, Move, Edges or Quad Remesh Guides while a heavy model
  is still working on the stroke before it.
- The brush, picking and everything else that looks along a ray could **slip through the surface** between two faces
  and land on what lies behind: most often near the edges of a dense model seen from far away, where a dab could land
  on the far side. Such a ray is now worked out more exactly where it is close, so it no longer slips through between
  two faces. Baking and the surface tools use the same cure.
- Big brush strokes over an edge, or a second time over the same spot, keep their shape on dense models.
- Picking another Part while Solo is on (`part_select`, a click in the Parts list) now hands the solo to that Part
  instead of showing both. Duplicate, and appending a primitive or a one-object model, hand it to the new Part too;
  after a route that shows a second Part (a file with several objects, Linked Duplicate, Mirror Copy) the Solo label
  and Exit Solo stay while any Part is still hidden by Solo, and deleting the solo Part hands it to the next one (one
  undo brings back the Part before). New default key Alt+S for Solo (`part.solo`), shown in its tooltip and in the
  command search.
- On heavy models, a stroke still being finished stays where you drew it when you zoom, turn the view or change the
  brush size right after lifting the pen. The next stroke, drawn while the last one finishes, does too, and it keeps
  the brush you drew it with.
- On a very dense model the view comes back sooner after a stroke or an undo: the size line in Tool measured the whole
  model twice after every change, on one processor core. Now it measures it once, on all of them.
- Framing a very dense model (key F) no longer holds the view up: the ball it is fitted to is measured on all
  processor cores.
- **Clearing a mask** and undoing one holds the view up much less on a very dense model: every point of it was
  prepared for the graphics card again, though a mask moves none.
- On a very dense model the view comes back sooner when a big stroke ends: the last dabs' shading was worked out while
  the view waited, and those points were prepared for the graphics card twice.
- On a very dense model a stroke begins and ends a little sooner: the Parts panel no longer reads every triangle's
  face group again after a stroke that changed none, and the pen's touch no longer measures the model when there is
  nothing it could be hidden inside.
- On a very dense model the view comes back sooner after a stroke or an undo. The symmetry line and its note also
  follow a change of the mirror axes at once.

## [0.16.24] - 2026-12-24

### Added
- Automated tests for the UV packing options: defaults, limits, and how columns, rows and tiles work together. Thanks
  to @NoobPvPerL on GitHub (pull request 293).
- **Alpha library (slice 1)**: 249 alphas drawn by the app itself (deterministic, 1024 px, smooth float heights) in
  ten families (Basics, Skin, Scales, Fabric & Leather, Hard Surface, Nature, Ornament, Noise, Symbols, Roll Tiles).
  The Alpha list and the Library's Alpha tab group them under family headings; the filter finds a name or a family;
  right-click > **Add to favourites** (saved with the preferences). Each is made off the UI thread the first time a
  brush picks it, and only recently used ones are kept in memory. `brush_set_alpha name=` takes any of them by name.
  Family headings are translated; alpha names and their hover text are in English, like the other built-in alphas and
  brushes.
- **Gizmo scale modifiers**: Alt+drag a scale ball scales from the opposite side (the far end of what moves stays
  put); Ctrl+drag a scale ball clips flat along the gizmo axis (a plane comes in from that end, everything past it
  lands on it, the mask holds; Ctrl+Alt+drag from the far end); Ctrl+Shift+drag any scale handle inflates along the
  normals. Each is one undo step. Resting on a gizmo handle shows a tooltip with what Shift, Ctrl and Alt do there.
- **A Lit Sphere material per Part** (requested by members): the material picker and **Render > Materials** have a
  **Scene | This Part** toggle. **Scene** (the default) is the one material every Part shares, as before; **This
  Part** gives the active Part a Lit Sphere or Studio of its own (right-click any material: **Use for this Part only**
  / **Use for the whole scene**), the **Scene** tile puts it back, and **Material > This Part > Scene material** does
  the same. Hover previews the material on that Part alone. Search, the families, sorting and favourites work the same
  for a Part. Saved in the project (a custom Lit Sphere a Part uses travels inside it); setting a Part's material is
  one undo step (the scene's own material is not, as before); duplicates, split pieces, linked copies and what is made
  from the Part (a Boolean mesh, a merge, Extract, a baked or posed copy) keep it, and a merge of Parts with different
  materials says which one it has now; the Parts list tooltip names it. PBR viewport shading, vertex paint and Unlit
  work as before. Scripts, Python and the AI assistant: `part_material material=Chrome|studio|scene [index|name]`.
- | **Console copy** (thanks to a member on Discord): the log's lines can be selected (click, drag, Shift+click) and
  **Copy selection** / Ctrl+C put them on the clipboard; **Copy all** copies the whole log, errors and warnings
  included. Both are also in Search (F3). **Don't ask again until I quit** (thanks to a member on Discord) in the
  Delete Part, Merge Down, Merge Visible and Cancel Pose pop-ups skips that confirmation for the session; Cancel never
  switches it off. **Edit > Preferences > Interface** has **Ask before deleting Parts** and **Ask before merging
  Parts** to turn each off for good or back on.
- **Curve handles** (**Tool > Tube**, a Smooth curve or tube): select a point to see its two handles and drag one to
  bend the curve; **Auto handles** puts the curve's own back. **Resample** now also takes a typed number and keeps the
  shape of a smooth curve. **Push along curve** (under Brush along curve) moves the surface along the whole curve as
  one piece as you drag, with Surface normal or Screen plane and Taper ends (`tube_handle`, `curve_push`). Thanks
  Hameron and GABO on Discord. <!-- queue: 1568690495725633608 -->
- **Gizmo: turn it toward the pointer** (thanks _wacom on Discord): Alt+drag a Move arrow swings the gizmo's axes
  toward the pointer, the model and the pivot stay (Ctrl or Shift: 15 degree steps). A **Reset gizmo orientation**
  button shows in the Gizmo panel while the axes are turned, and the command is in Search. Resting on an arrow lists
  the key. <!-- queue: 1581101489139613766 --> <!-- queue: 1576309782669697115 -->
- **Gizmo pivot menu** (thanks tpqz.draw on Discord): **Pivot at** in the Gizmo panel puts the pivot at the Unmasked
  centre (the default), the Centre of mass, the centre of the masked zone or the centre of the mask border, remembered
  for the session. Each is a command in Search.
- **Primitives as brushes** (thanks _wacom on Discord): each Insert shape is a brush of its own (bottom shelf, keys,
  Search). An **Insert** bar shows while one is chosen: make a New Part (the default) or add to This Part (on
  whichever Part you press on, mirrored pair included, one undo step), the pivot choice, the mask choice and Done.
  <!-- queue: 1579653902649925742 -->
- **Library models where you want them** (thanks _wacom on Discord): Shift+drag a model or primitive onto the model
  and it stands on that spot, along the surface, mirrored with Symmetry; Shift+double-click or **Place on model**
  makes it an Insert brush. The `part_append` command takes a surface point (`x`, `y`, `z`, `nx`, `ny`, `nz`,
  `symmetry`), and `insert_primitive` / `insert_mesh` take `new_part=true`.
- **Insert: Conform, Sink depth and Variations**: the Insert bar bends a piece to hug the surface (**Conform**), sets
  how deep it sits (**Sink depth**), and lets a set place the next or a random item with a little random size and
  turn.
- **Through UVs** in the Noise window (Alpha type) tiles the alpha along the Part's UVs, and Fill layers have a new
  **Pattern** mask effect that does the same in the texture. The borders between UV islands are joined by the edges
  they share, so no seam shows. Thanks Hameron on Discord. <!-- queue: 1583090332437053500 -->
- **Keep curve** (Tool > Tube, on by default): **Bake** and **Tube from curve** leave the curve as a hidden Curve Part
  in a **Curves** folder, linked to the tube. Select the tube and press **Edit curve** to show it; move, add or resize
  its points or change the Shape, Ends, Taper, modifiers or resolution, and the tube is swept again from it (until you
  sculpt it; **Edit curve** then sweeps it again on purpose). **Back to the tube** hides the curve. Undo, redo, save
  and load carry the link. Commands `tube_edit_curve`, `tube_edit_curve_done`; `tube_bake` and `tube_from_curve` take
  `keep_curve`. Thanks _wacom on Discord. **Ring round model**: with Draw Tube on, <kbd>Shift</kbd>+drag a line across
  a model (or press **Ring round model** for touch and pen) and a plane through the line and your view slices it; the
  closed section, over the back and all the way round, becomes the curve or tube, just outside the skin. Command
  `tube_ring`. Thanks _wacom on Discord.
- **Tube spiral and subdivide** (Tool > Tube): **Spiral** groups Twist, Spin and Spread; **Along the tube** takes
  their values from the whole tube, its start and end, or each point (`tube_set along= twist_end= spin_end=
  spread_end=`, `tube_set_point twist= spin= spread=`); **Subdivide** halves the edges while the points stay editable
  (`tube_set subdiv=`). Thanks Artizmo on Discord.
- **Tube thickness, copy rotation and low-poly bake** (Tool > Tube): **Set radius** gives the selected points (or all
  of them) one exact radius beside the Thickness factor (`tube_set_point indices= radius=`); **Repeat along curve**
  has **Rotate X / Y / Z** for every copy and **Vary along curve** to ramp them from the start to the end of the curve
  (`rot_x`, `rot_y`, `rot_z`, `vary`, `rot_end_*`); **Bake low-poly quads** bakes the tube as Rings x Segments pure
  quads with one Face group per band (`tube_bake low_poly=true rings= segments=`). Thanks _wacom on Discord for all
  three.
- **Hide edge loop** and **Show edge loop** (**Tool > Visibility**): hide or bring back one loop of faces at a time,
  by pointing at an edge and pressing Ctrl+Shift+E (Ctrl+Alt+Shift+E to show), or by clicking the button and then
  edges. thanks Thiago on Discord <!-- queue: 1583626856555618444 -->
- **Noise: seamless alphas first**: the Noise window's Alpha list starts with the catalogue's alphas that repeat on
  every side, under their family names, with a search box; the older single-stamp patterns stay below under "Stamps
  (edges show when tiled)". Saved presets and the default are unchanged.
- UV Editor: **Unwrap all Parts** unwraps every Part that has no UVs (hidden ones too) with progress, Cancel and one
  undo step; **Redo Parts with UVs** redoes them all. Also `uv_unwrap all_parts=true`.
- The Parts list shows which Parts have UVs: a **UV** badge on the Part's picture, **Has UVs** / **No UVs** in the
  row's tooltip.
- A save never waits for ever: when a stroke has not finished after a minute, it says "Not saved: the last stroke is
  not finished" and writes nothing. As soon as the stroke moves on, the next save waits for it and saves.

### Changed
- Build checks: a website or docs change on top of an unfinished or failed check no longer counts as passed, the
  missing tests run with it; the hourly statistics start no check of their own. Nothing changes in the app.
- Build checks: a change to the user guide alone gets its short check again instead of a full one. Nothing changes in
  the app.
- Build checks: on macOS the video encoder's test runs on its own with a time limit, and repeating a failed test can
  no longer hang a whole check. Test setup only; nothing changes in the app.
- Build checks: the Windows packages of a branch can be built alone, to try them on a PC. Nothing changes in the app.
- Build checks: a changed test that only runs on one system starts the full check on every system again. Nothing
  changes in the app.
- Build checks: a test's settings on a second line of the build file no longer start the full check on every system.
  Nothing changes in the app.
- Build checks: a check of our own tools no longer runs on Windows, where it could time out on a busy build machine.
  Nothing changes in the app.
- Build checks: a change that needs every test spreads them over 8 machines, not 3, and is through sooner. Nothing
  changes in the app.
- Build checks: every Python tool and test script is now checked for Python 3.9 compatibility (the VFX packages run
  them on 3.9) before a change can merge. Test setup only; nothing changes in the app.
- Build checks: a targeted test run can bring back the pictures its UI tests take. Nothing changes in the app.
- Build checks: the test jobs are planned with fresh times, and by the parts of the app a change touches, so a long
  set of tests no longer runs into the time limit of one job. Nothing changes in the app.
- Build checks: three speed checks print their numbers on shared build machines and are judged on our own PC and Mac,
  as before every release. Nothing changes in the app.
- Tests: on Windows the voxel remesh nightly runs as two groups, each under the same time limit as before, and a rerun
  after a red case repeats only that case.
- Build checks: a trial build of the Windows packages leaves no public record and saves nothing. Nothing changes in
  the app.
- Known issue, **Fill layers with Noise**: after sculpting, the noise pattern can shift once, a few seconds after you
  open the project again. To settle it yourself: in Tool > Paint Layers, under Fill Layers, press the small Bake
  button on the Mesh Maps line after your last stroke, wait until it is done, then save. The pattern may shift at that
  moment; what you see then stays that way. To keep exactly the pattern you see now, press Flatten in Paint Layers
  before saving (the layers become one and hidden layers are thrown away, so do it in a copy).
- Ctrl+drag (and Duplicate on drag) copies only with the gizmo's move handles; Ctrl on a ring just turns.
- | My Panel's right-click entry now names the item it removes (thanks to a member on Discord), such as **Remove
  Create cube from My Panel**.
- Alt+drag a Move arrow now turns the gizmo toward the pointer; to move only the pivot, Alt+drag a square or the
  centre.
- **Insert pivot**: after an insert the Gizmo's pivot now lands at the foot of the new piece by default (the Insert
  bar's **Pivot** has Base, Clicked point and Centre); it replaces the **Pivot on the inserted piece** checkbox.
- Shift+double-click a model in the Library now makes it an Insert brush; **Append as Part** in its right-click menu
  still adds it beside the model.
- Build checks: the speed check of symmetry on a posed rig takes the best of five rounds, so a busy build machine no
  longer fails it. Nothing changes in the app.
- **Show SculptForge on Discord** is now on for new installs on macOS and Linux. The Windows installer has a box for
  it, ticked by default; silent installs, winget, Scoop and the portable zip leave it off (`/DISCORD=1` turns it on
  for a silent install). A saved setting is kept as it was, and nothing more is sent than before (the app, one word,
  the time).
- The performance check no longer suggests **Fast Big Brushes** for models above 5 million triangles. **Background
  Preview** is still suggested.
- Opening a very large model says first which file is opening, how big it is and that it can take a minute, so a
  window that stands still for a while is not a surprise.
- Build checks: the tests that save while strokes are still being placed take less time, and one of them also runs on
  macOS. Nothing changes in the app.
- **Deform > Smooth** takes longer on triangle models over about a million triangles: about 0.2 s for each step of the
  slider at 1.3 million triangles (it was under 0.1 s). That is the price of a rim that keeps its shape better.
- **Split groups** and **Split parts** (Tool > Parts): their hints now say that the split can't be undone.
- Automated UI tests that copy or paste now run one at a time, so tests sharing a display cannot take each other's
  clipboard. Nothing changes in the app.
- Build checks: a members' beta can be built from a branch of its own. Nothing changes in the app.
- Tests: a test over its time budget in a busy parallel run is always measured again alone before it counts, however
  many there are; three that are over alone too end the run as a real slowdown.
- Releases: a release now stops when a strict speed check (Smooth, quad remesh of a small mesh) is over its limit, or
  could not be measured on a quiet machine. It is checked on a Mac too; a Mac that can't be reached is reported as not
  run.
- Known issue: **Fast Big Brushes** (Preferences > Performance, off by default) can change the shape of strokes with a
  big brush, above all fast ones. If you have it on, please switch it off.

### Fixed
- Arch install and update instructions corrected.
- The install pages list winget: `winget install SculptForge.SculptForge` on Windows, then `winget upgrade`.
- A custom picture alpha was forgotten at the next start unless Sculpt > Brush > Save Brush Settings was pressed.
  Picking a picture (Load image..., the library's or a pack's) now keeps it for that brush at once together with its
  alpha options (Roll, angle, tiling), also when changed after the pick, and picking another alpha replaces it; the
  status line says "Alpha 'name' kept for this brush". Imported alphas stay in the Alpha list when you switch to
  another alpha, and a saved picture that can't load says so (both from earlier versions). Suggested in the 2026-12
  members session; reported by _wacom and Rand_Gogh.
- - **Alpha and material lists**: opening one puts the cursor in its search box, so typing searches instead of running
  shortcuts; one Esc still closes it.
- Android (comes with its next version): when the system closed the app's window with unsaved work, "Save changes?"
  waited where nobody could see it and the app lived on without a window, which the next start could run into. Now the
  work is saved, the app ends, and the next start restores it.
- A model added with **Append** could vanish: a print-size STL (196 mm is 0.196 units) sat inside the start sphere
  with nothing to see. The untouched start sphere now steps aside (hidden, not deleted); with your own work in the
  scene the new Part is shown alone. The view frames it, **Scale to fit** matches it to what was there, **Keep real
  size** (the size in the file) stays as it is, and one Undo takes the import back.
- **MCP `batch`**: a Part appended from a file (OBJ, STL, PLY, GLB, FBX, USD, a project) rolls back like a primitive
  when a later command fails, and so does everything after it, so a Boolean chain with cutters from files is all or
  nothing. Checkpoints made before such an append stay valid too. Showing, hiding, shading and folders of Parts, and
  Parts made by Forge Spheres, mannequins or Extract, also roll back. A command that can't be undone (a new scene, an
  open, merging or splitting Parts, splat edits, or a macro that holds one of these) is now refused before the batch
  runs anything: call it alone, or pass `stop_on_error: false` to run them all without a rollback (#266, reported by
  @SurrealByDesign).
- `checkpoint_restore` (MCP) refused with "the scene could not be restored exactly" when a Part's shading, folder or
  place in the list had changed since the checkpoint: those are not undo steps. The checkpoint now keeps them and puts
  them back; the reply says that undo and redo do not bring those changes back. The reply also names what reverses a
  restore: `redo` after going back (it said `undo`, which took an earlier step away too), `undo` after going forward.
- <kbd>Ctrl</kbd>+drag beside the model now clears the mask with the Blender keys, and with **Start strokes off the
  model** on.
- **Face Group brush**: a press that began beside the model (Lock camera on) or on another Part (Alt+drag) and reached
  the surface sculpted with the brush picked before. It now picks (Shift) or paints a face group like any other press.
- **Dynamic** with Smooth: a neck smoothed down to nothing now comes apart into two clean, closed pieces with Symmetry
  on too (X, Y, Z and radial), on the centre line or off it. Before, only Symmetry off cut it; with X on, the parts
  stayed joined by a long hair-thin strand however long you smoothed. Thanks tpqz.draw on Discord.
- **Fast Big Brushes** (Preferences > Performance, off by default): on a rough or thin model, a stroke whose dabs get
  smaller (a lighter pen, the model's edge) could leave the surface a little off from the same stroke placed dab by
  dab, its dabs tilted. Each group of dabs now measures the surface as finely as its smallest dab needs.
- A stroke begun while the previous one on a heavy mesh was still being worked out now comes out as drawn: a quick pen
  stroke is no longer lost, it keeps its own pressure and the keys held at its press (Alt, Shift, Ctrl), and what was
  drawn while it waited is never thinned.
- Shift+click on a Part's eye shows only that Part, like Alt+click (thanks tysoares on Discord); the eye's tooltip and
  the guide name both. Hiding or showing a Part (the eye, Alt+click, Solo, Unhide all, and the commands
  `part_visibility`, `part_solo`, `part_show_all`, `part_visibility_set`, also from the Command bar and MCP) is one
  undo step, like the eye column drag; Solo's memory of what was shown goes back with it. A Part named twice in
  `part_visibility_set` counts once. Undoing the delete of the active Part makes it the active Part again, and Redo
  takes it away again. After Undo took an added Part away, undoing and redoing an earlier step no longer loses it:
  Redo still brings it back.
- **Pop-ups closing under a hovering pen**: a click a tablet driver sends while the pen only hovers (a Wacom on macOS)
  closed the size and intensity pop-ups, the Quick Menu, the stroke popup and the radial menus, or confirmed a slider
  at once. A hovering pen's stray press no longer counts; the pen's own tap, a mouse click with the pen away, Esc and
  a pick work as before. For a tablet that still closes one, **popup-log.txt** (a file of that name in the settings
  folder, or the SF_POPUP_LOG variable) records the pen, key, focus and mouse events around an open pop-up and what
  closed it.
- Picking another Part while a quick remesh ran could remesh the Part you picked instead of the one you asked for. The
  same could happen after deleting its Part meanwhile, and with Remesh after each stroke.
- Undo twice and Redo twice after an edit and a new Part brought back the edit but not the Part.
- **Quad Remesh** no longer hands over a torn mesh as if all were well. At a high Target without Symmetry (a
  2M-triangle head to 200,000 quads and more) the result could come out in thousands of loose pieces with open edges.
  Each result is now counted against the sculpt (loose pieces, holes the model doesn't have, folds, poles, distance);
  a torn Quad Remesh 2 result goes to the Legacy method and the better of the two stays. When both are torn the Part
  is left exactly as it was and the Remesh panel says, in full under the Quad Remesh button, what happened and what
  helps (Symmetry, or a lower Target); it stays there until the next remesh. A small hole in both results is closed as
  before, and a result that only lost one thin tip or strand is handed over and a line under the Quad Remesh button
  says so, until the next remesh or Undo. The same goes for a small nick in the open edge of a model with an opening
  (a head's neck): handed over, and the line says to look along the rim. The Target itself is never changed for you. A
  whole result with far too many poles is redone the same way and the one with fewer poles stays. Under 50,000 quads a
  piece the result and the time are as before; the status line names loose pieces or leftover open edges if there are
  any. Where a result is redone, the remesh takes about the time of both methods.
- **Smooth** with Predictive Strokes and Draft Strokes on no longer draws a groove's walls into long strips (worst
  with a negative Falloff) (reported by chet9999).
- **Deform > Smooth** (and `deform_smooth`) on a model with long thin triangles, as Decimate leaves them on flat
  areas: each vertex was pulled toward far neighbours as hard as toward near ones, so the lightest Smooth moved the
  rim of an 80 mm print's base by up to 1 mm. Vertices inside a flat area now stay where they are. A full Smooth (100)
  still softens and roughens a sharp rim, less than before. Models with quads smooth as before.
- **SpaceMouse** (experimental): with some older models (a SpaceExplorer on Windows) the view kept moving at the last
  speed after the cap was let go. The device never says the cap is back at the centre, so a cap whose six axes have
  not changed at all for a third of a second now counts as let go (**Preferences > Input > SpaceMouse > Stop when the
  cap stops reporting**, on by default).
- Internal: the built-in UI test runner no longer crashes now and then when a test script sets a variable while
  background work runs. Nothing changes in normal use.
- Undo pressed while a model's first stroke was still being worked out was ignored (Ctrl+Z, the Undo button, a
  two-finger tap). It now waits for the stroke and takes it back.
- **Auto UV** on a very noisy scan could run for hours without a word. It now shows the stage, percent and time,
  Cancel stops the work at every stage (also over MCP, which gets progress too), and after 10 minutes it stops,
  changes nothing and says what to do next (**Decimate a copy**); **Run without time limit** switches the limit off
  for one run (`uv_auto time_limit=0`).
- **Windows N** editions: SculptForge starts again without the Media Feature Pack.
- A rare freeze when an unwrap ended, above all one stopped early: **Auto UV**, or a Part merge or remesh that carries
  a texture, could wait for ever for a helper thread that had missed its wake-up call.
- The Windows install command, `-Portable` too, also works in a Windows PowerShell that another program started from
  PowerShell 7: it stopped with an error there. Every download is still checked before it is installed.
- `micro_divide triangles=300000000` in a script, the console or an AI tool now means 300 million micro triangles, the
  same as `triangles=300`. It used to ask for far more than any computer can hold.
- Saving a heavy sculpt (2 million points and more) right after quick strokes could leave out the stroke drawn last,
  since 0.13.6: with two strokes still being placed when saving by button, menu, script or AI tool, with three or more
  also by Ctrl+S. Every save and export now waits for all strokes, and says so.
- The unsaved mark stays until the file has every stroke. It could say "saved" while the last ones were still being
  placed.
- The recovery copy is also written when the app goes to the background in the middle of a stroke, and closing asks
  while a new model's first stroke is still being placed.
- When another program holds a project file open, the old file stays as it was and the new one is kept beside it, with
  a message that names it. Since 0.12.15 the new one was copied over the old, which a full disk could cut short.
- Saving a project on a full disk says so and leaves no half file behind.

## [0.16.23] - 2026-12-22

### Added
- **Voxel Remesh Resolution** (Tool > Remesh) goes from 4 to 4096 (was 32 to 4096; `remesh resolution=` and the
  command bar `remesh 12` too). 4 to 16 make a small closed mesh to start a sculpt from. The slider has its own first
  stretch for 4 to 31, four buttons under it jump to **Coarse** (16), **Medium** (200), **Fine** (512) and **Very
  fine** (1024), Ctrl+click or a double-click types an exact value and **Medium** puts the default, 200, back. The
  triangle estimate under the slider and the memory line above 512 are unchanged. <!-- queue: 1583547652895801384 -->

### Changed
- Voxel Remesh on an open Part (one with holes or torn edges) closes wide gaps in proportion to the Resolution, so at
  Resolutions below 96 it closes wide gaps less than before and a Part no longer comes out as a box. The default
  Resolution is unchanged.
- Live mode: a file name without a folder now always means the project folder.

### Fixed
- The Windows install command (`irm .../install.ps1 | iex`) works in Windows PowerShell again: it stopped with "is not
  in SHA256SUMS.txt" because it read the checksum file as bytes. Every download is still checked before it is
  installed.
- Store builds: with the app bought and a monthly member signed in, Purchase and restore thanked the owner and, below
  it, still said "try it free or own it with one payment". An owner no longer sees that line, nor the ones asking to
  go online to keep the app unlocked.
- **Quad Remesh** with Symmetry at a high Target (a 2.8M-triangle sculpt to 1.4M quads) could leave holes or slits
  across the middle: where the layout missed the symmetry plane, the half's edge bit into the surface and the mirror
  image left a gap. Those bites are now closed at any size, in Quad Remesh 2 and the Legacy method; Legacy also no
  longer caps a whole half across the middle (an open neck at a fine Target). A model with openings of its own keeps
  those. Reported by rand_gogh on Discord.

### Security
- **Live mode** (Preferences > AI > Let AI tools control this window, off by default): an AI tool you had approved could
  read or replace files outside the project folder, and replace files inside it, without the app asking first. The app
  now works out the full path before it checks, asks and runs a command, asks before replacing a file or going outside
  the project folder and the files you picked, and asks when it isn't sure. Affects 0.11.4 to 0.16.22 with live mode
  turned on. We know of no case where this happened. If you use live mode, please update.

## [0.16.22] - 2026-12-22

### Added
- **Material library (slice 1)**: Lit Sphere materials are now made by a procedural generator (a small set of numbers
  per look, deterministic), and the built-in list grows from 8 to about 60 looks in eight families (Clay & sculpt,
  Skin, Wax gel & jade, Ceramic & plastic, Metals, Toon & ink, Reading aids, Stylised). The first eight keep their
  exact pixels so projects look the same. The Material list and the Library's Material tab gain a **Search looks**
  field, family headings and **Favourites** (right-click or hold a look > Add to favourites; saved with the
  preferences).

### Changed
- Nothing a user sees: a Google Play upload never sends waiting store changes for review unless a person typed that it
  may.
- Nothing a user sees: UI tests show a fixed release's What's New cards, so a new release's notes cannot break one;
  one test opens the cards of the release being built, at four window sizes.

### Fixed
- The Library has its close button again (the x at the right end of its header), and in the 2027 layout the Tool Shelf
  starts below the open Library instead of hiding under it.
- A **Parametric Head** project saved before **Sculpt It** now keeps its slider values: it reopens with the sliders
  live and where you left them. Before, the panel showed every slider at 0 and the first drag replaced your face.
  Heads saved by 0.16.17 to 0.16.21 have no stored values and open as ordinary meshes, so nothing overwrites them.

### Security
- The plugin sandbox engine is updated with upstream's security fixes (part of #281).

## [0.16.21] - 2026-12-21

### Added
- The 2027 bar's **More** holds **Dynamic** (dynamic topology) beside **Detail**, each with a star that puts it on the
  bar.

### Changed
- Nothing a desktop user sees: store builds ask the member sign-in service less often when you switch between apps.

### Fixed
- 2027 interface: **Add to the top shelf** put the item at the end of the tool row, behind its **Options** button, and
  the status line still said "Added to the shelf"; adding to the left shelf or the brush row, which this layout folds,
  landed out of sight too. An added item now goes where it shows, flashes, an item already there moves instead of
  being added twice, and the status line names the shelf (or the button it is under, or why it does not show).
- 2027 interface: **Solo** was hidden inside the **View** button; it is a button of its own on the view rail again.
- With the Blender or Maya keys, the Brush palette still said **Invert (Alt)** and the Add / Sub help said Alt flips a
  stroke; both now name Ctrl, the key those styles invert with.
- Android: your sculpt is saved the moment you switch away from the app and comes back as it was, even when Android
  closed the app meanwhile; coming back also checks your membership again.
- Store builds: buying the app shows right away, also when the store was being asked at that moment, and the open
  window says so.
- Nothing a desktop user sees: store builds keep saying "Not finished yet" when their purchase window is closed and
  opened again while the store's own window is open, and name the store without the English "the" in other languages.

## [0.16.20] - 2026-12-21

### Fixed
- **Menu sections kept in a side panel** (Mesh > Parts & Geometry): choosing one opens the panel if it was closed. It
  only flashed inside the closed panel before, so nothing seemed to happen.

## [0.16.19] - 2026-12-21

SculptForge now opens in a new interface, **2027**, for everyone. An existing install is switched once, on its first
start of this version. To go back, press **Back to my layout** beside **History** at the top of the 3D view (phones:
**More > Back to my layout**), or choose Classic in **Edit > Preferences > Interface**. Your own layout comes back
exactly as it was.

### Added
- **Blend across Parts** (Sculpt > Brush): Smooth and Dynamic strokes blend the active Part into the shown Parts it
  overlaps. Dynamic on: a stroke starting where another Part crosses the active one merges them into one Part (an
  exact union; the originals stay hidden, one Undo after the stroke brings them back), then remeshes and smooths
  across the seam. Dynamic off: Smooth fillets the active Part onto the other along the seam, about half the brush
  size wide, without merging. Off at first; saved with the preferences and the project.
- **Brush along curve** honours the Alpha palette's options: **Follow stroke direction** turns each stamp's top along
  the curve (off: the stamps keep one direction, up, laid on the surface), **Angle** turns them by a fixed amount
  either way and **Angle jitter** by a random amount per stamp. The jitter is seeded, so pressing Apply again, or a
  stroke that follows its moved curve, gives the same stamps. `curve_stroke` takes `alpha_follow` (default true, as
  before), `alpha_angle`, `alpha_jitter` and `alpha_seed`. **Whole stamps** (Tool > Tube > Brush along curve;
  `fit=true`) rounds the spacing to the nearest that puts a whole number of stamps over the curve end to end, each in
  its own equal share, so a stitch or rivet pattern starts and ends clean. The first stamp is now turned along the
  curve like the rest. Reported by Clarois3D on Discord.
- **Head from face (for AI and scripts, Experimental):** the `parametric_head_from_landmarks` command fits the
  Parametric Head to dense face points (from one or more pictures of the same face) and opens it still reshapeable.
  Everything runs on your computer. Only use pictures of yourself or of someone who agreed.
- **Pick your interface** on the first start: a new install shows one card with a real picture of **Classic** and of
  **2027** (2027 is highlighted and tagged Suggested). A click or a tap picks, Esc keeps the highlighted one, and
  nothing blocks sculpting; the "Where are you starting from?" question follows. A card left unanswered never changes
  the layout under the pen: somebody who has sculpted past it keeps the interface they are in. A line under the
  pictures says where to change it later. **Preferences > Interface** now has an **Interface** row in front of
  Language. Existing installs are not asked: they are switched to 2027 once, with the way back. Works on large and
  small screens.
- **2027 on phones** (upright and sideways): no shelves or edge lines; the bar (Brush, Size, Intensity, your own
  controls and **More**), a **Tools** sheet (families, Mask, the family's brushes, Library), **Undo / Redo / Frame /
  View** above the bar, and a **More** sheet (transform tools, stroke, alpha, material, symmetry, Dynamic, Tool panel,
  History). A transform tool shows **Done** in the bar. While the first start's question is up on a small phone, one
  row (Tools, Undo, Redo, Frame, View) stands in for the bar. Sheets close by **Close**, a tap outside or Back. Camera
  and sculpting gestures are unchanged.
- **Roll stroke** (Sculpt > Stroke, **More** on the bar and the stroke picker; `brush_alpha_options roll=true`): the
  brush's alpha is laid along the stroke as one continuous strip. Tiles one alpha length long (the brush's diameter)
  are laid end to end along the path, each turning with it (best on gentle curves: tight turns show steps at the
  joins), each starting where the last ended, across fast or slow input, Lazy Stroke and curved paths. Pressure sets
  the depth; **Roll stroke width follows pressure** narrows the strip while each tile keeps its length. Works with
  symmetry, Local symmetry, Dynamic topology and micro levels; each brush keeps its own Roll. In **Tube > Brush along
  curve** a **Roll stroke** tick puts one whole alpha on each stamp along the curve (`curve_stroke roll=true`; **Whole
  stamps** shares the curve out equally). New **Stitch Strip** alpha (a seam of slanted stitches that repeats from top
  to bottom) and the **Roll Stitch** brush in Cloth & Folds.
- **Two-key shortcuts** switch (Preferences > Input; the action is in Search (F3) and can have its own key): off, a
  key with an action of its own never waits for a second key; on (the default), a key that is part of a two-key
  shortcut waits the Two-key window as before, and a key that is in no two-key shortcut never waits. Saved in the
  preferences.
- **Both sides (average)** for **Make Symmetric** (Tool > Geometry > Symmetry), beside + to -, - to + and Last stroke:
  each point moves halfway to the spot where the other side mirrors it, then the result is copied across, so neither
  side wins. The two sides may have different topology; layers, face groups and paint come along as before. One undo
  step. Thanks tysoares on Discord.
- **Grow visible** is also on **Ctrl+Shift+X** (Classic and SculptForge keys; **Ctrl+]** still works). **Shrink
  visible** stays on **Ctrl+[**: Ctrl+Shift+S is Save As. Thanks tysoares on Discord.
- **More space** (Shift+Tab): the panels glide away and one slim bar stays, with **Show panels** to bring them back.
  **View > Panels** switches each panel on its own.
- **Benches always on screen**: a row at the end of the menu bar (after Help). The active Bench is an Ember pill with
  its name, the others are icons (name on hover), **+** makes a new one, right-click opens its menu, drag your own to
  reorder; Ctrl+number keys unchanged. The orange mode tag and the tool row's Sculpt / Paint pair go (the row says
  it). Below 1280 px, in More space and on a phone the row folds to the one pill with its list.
- **Pin your tools per Bench**: the right panel shows each Bench's own **Tool** sections, in your order. **All tools**
  at its foot has the rest, with a search and a star to pin. Right-click (long-press) a section for **Pin to this
  Bench**, hide or move, or drag its grip to reorder.
- **Frosted glass panels**: the 3D view behind **Tools** and the bar is softly blurred, so labels stay easy to read
  over your model. **Solid panels** in Preferences makes them opaque.
- The log (Help > Open log folder) says more when SculptForge ends badly: where a crash happened (address, thread, the
  program's build id for AppImage builds, whose backtrace has no names), a note when the program quits through
  `exit()` before closing, a `STALL` line with the main thread's stack when the window stops drawing for a while (a
  hang that ended in a Force Quit), and the last memory figures (`sculptforge-vitals.txt`, kept in the log) when it
  ended from outside with no note.
- **Back to my layout**: a labeled chip beside History while the 2027 look is on (on a phone in More), also in
  Preferences > Interface, Preferences > Saving & Layouts and Search (F3).
- **Extrude** (Polygon mode) has a **Close bottom** option, on by default: when the selection is a whole open patch (a
  plane, a sheet, a lid: every border edge is an open edge of the Part) the original faces stay behind the walls,
  turned to face outward, so the result is a closed solid instead of a hollow shell. A selection with a border on the
  surface, and **Individual**, are unchanged; untick it for the old open shell. `poly_op extrude closeBottom=false`
  does the same from scripts. Asked for by tpqz.draw on Discord.
- **Mirror Copy twin follows the Gizmo, or is posed apart**: with Follow ticked (the default) a Gizmo move, turn or
  scale of one copy moves its twin mirrored, live while you drag, as one undo step (Esc puts both back). Untick
  **Follow** (Tool > Parts, `part_mirror_follow follow=false`) and the copy and its Part are moved and turned each on
  their own while they stay one mesh, so a stroke on either shows on both. With **Symmetry > Local** every stroke
  still mirrors about the Part's own centre and axes, on either Part, for every brush, after a save and reopen.
  **Re-mirror** (`part_mirror_follow follow=true`) snaps the copy back to the mirrored place and follows again. One
  undo step each; projects keep it (an older version opens the pair following). Thanks tysoares on Discord.

### Changed
- **Brush along curve** stamps now keep one direction (up) unless the Alpha palette's **Follow stroke direction** is
  on; before, they always turned along the curve. Tick **Alpha > Follow stroke direction** to get the old look.
  Scripts (`curve_stroke`) still follow the curve unless `alpha_follow=false`.
- **2027 is the default.** A new install starts in it (the first-start card keeps Classic one click away). An existing
  install is switched once at its next start: the layout, My Panel, saved layout and shortcuts are kept, a copy of the
  settings stays beside them (ui.before-2027.json), and a note offers the way back. Whoever goes back stays in
  Classic. The lowest hardware tier and software OpenGL start with Solid panels. **Back to my layout** is now a small
  chip beside History instead of a large button. The **Bench** list is compact: one short line per Bench, only as wide
  as it needs, about a quarter of the view; the rest scrolls.
- **2027 on a tablet leaves the screen to your model.** The Library stays closed, **Tools** folds to a tab, and the
  bar is one row: Brush, Size, Intensity, your own controls and **More**. The model is framed clear of the panels,
  upright and sideways.
- Steadier checks for the Android build (nothing changes on the desktop).
- Nothing a user sees: UI tests can make strokes the way a hand moves a mouse or pen (seeded speed changes, tremor,
  uneven sample timing, overshoot or an abrupt stop, pen pressure ramps), and run a scenario for many seeds. Smooth,
  Crease, Tendril and Clay are swept for folds, spikes and stroke time on every change and for 200 seeds nightly.
- **More room for the model**: **Tools** are one column down the left (Build, Carve, Smooth, Move, Inflate, Trim,
  Detail, Mask), and the tool row and view buttons sit at the top of the right panel. Close the panel and they go back
  to the view.
- **One steady bar at the bottom**: Brush, Size, Intensity, your own controls and **More**, in one row that keeps its
  place. **More** holds the stroke, symmetry, falloff and surface settings; click the star to add any of them to the
  bar. A tray closes as soon as you sculpt, unless you tick **Keep open**. Drag a button along the bar to move it, or
  right-click (long-press) a control you added to move or remove it.
- **Calmer 2027 interface**: each control has one home, so the rows no longer repeat each other. **Calm layout** in
  Preferences turns this off for the full set.
- **Android (Google Play build):** Help and Preferences > Updates no longer offer "Check for updates", which can't
  work in a build that has no network access (the store updates the app). Preferences > Updates says so.
- Nothing a user sees: a test measures a stroke of Clay, Clay Slab, Clay Block and Clay Strip on flat ground, a wave,
  with Dynamic topology and on two shells of one Part, and keeps the four brushes apart.
- **Parametric Head comes first** - it now tops File > New from Starter Mesh and the Library's Starter list, and its
  Tool panel section sits under Parts.
- Nothing a user sees: UI test steps that click, double-click, drag or hover an item scroll it into view first (the
  nearest scrolling panel is wheeled, as a person would), and say where the item is and why it stayed hidden when it
  still is. A test no longer needs a wheel_item before a click when an earlier step left a long palette section open.

### Removed
- **redundant controls in the 2027 interface** (one home each; the menus and F3 keep every command): the second
  Library tile, the 1 2 3 layout chips (the Benches are the workspaces), the menu-row brush chip, the lone tool-row
  More with R (R sits beside X Y Z under More), Solo and the Mask overlay from the rail's View list. The long Parts
  section folds into labeled headers (Boolean, Array, Extract, Solidify, Panel strips, Project), one open at a time,
  the open one remembered.

### Fixed
- with every shelf hidden (Tab, or a saved layout) the 2027 interface showed no way back. A labeled **Show panels**
  tab now stays at the view's edge whenever a shelf is hidden, a Tool panel folded to its edge line gets a labeled
  **Tool** tab, and Tab opens a folded Tool panel together with the shelves.
- **Preferences > Performance**: **Keep Strokes Editable**, **Background Preview**, **Fast Upload** and **Fast Big
  Brushes** are checked against the scene and the free memory before they turn on, and again once a second while they
  are on. A scene too big for the memory leaves them off, with the reason on the status line ("Not turned on: ..."),
  or switches them off for now and back on when there is room. A setting you turn on is provisional until a session
  closes normally; if the next start finds the last session did not close, those settings are turned back off and a
  note says so (**The last start crashed**), with **Restore** (also in Preferences > Performance; one that no longer
  fits stays off and says why). A phone or tablet ending the app in the background is not taken for a crash.
- **Crease on the mirror line**: with symmetry on, a Crease stroke along the centre line cut its groove twice as deep
  as one beside it (the two mirror dabs sat on one spot and the second cut what the first had moved), which crumpled
  the seam before any Smooth. Dabs that meet on the mirror plane are now one dab, as Smooth's already were (part of
  #244).
- **2027 interface**: trying it could replace your saved Classic layout (custom shelves, My Panel, panel sizes) with
  the preview's, so turning it off and **Restore my saved layout** gave a standard layout. It now keeps your layout,
  your saved layout and where every window was, exactly, and puts all of it back when it goes off, also after a
  restart. **Save my layout** and **Restore my saved layout** inside 2027 use a slot of its own. **Undo last reset**
  no longer puts a Classic backup into the 2027 layout or the other way round.
- macOS trackpad zoom jumped too far in or out: a two-finger slide counted every bit of precise scroll (and the glide
  after lifting) as a full wheel notch, and the fingers drifting apart during the slide zoomed a second time. A slide
  now zooms in proportion to the distance scrolled, its glide fades within a quarter second and stops if it turns, and
  a touch is either a pinch or a slide, never both. A pinch follows the fingers' spread 1:1 and keeps the point under
  the pointer in place. A plain mouse wheel is unchanged.
- Polygon mode: after **Span**, one **Undo** now puts back the selection too (the edges you spanned between come back
  selected); before, they stayed as they were until a second Undo. **Redo** selects the new band again, for every
  Polygon mode operation. Thanks Rand_Gogh on Discord.
- **Predictive Strokes** on a slow computer: the stroke's head and the brush cursor are drawn where the pen is about
  to be, and when the pen stopped or its samples arrived late the guess could run ahead of the pen and then pull back
  (a jelly cursor). The guess is now held to the pen's last step and drops to the pen's own position as soon as it
  stops. Thanks chet9999 on Discord.
- **Dynamic topology with Smooth over a thin neck**: when Smooth thinned a bridge between two shapes to nothing, a
  ring of sliver triangles and knots stayed where it had been. Smooth now cuts the ring out and closes both ends, so
  the model ends in two clean closed pieces (Parts > Split parts then makes them separate Parts). Thanks tpqz.draw on
  Discord.
- **Brushes across two overlapping shells, again** (thanks to wacom on Discord, who found it still happening in
  0.16.17): Clay Block, Standard, Inflate, Clay and Clay Slab (Add and Alt) dragged across where two overlapping
  shells of one Part meet no longer take the hidden inside of the other shell into their plane or move it. The same
  now holds for big brushes on dense models (the fused strokes) and on Micro levels, which had no test for it, and for
  covered vertices whose covering skin lies outside the brush's circle.
- **My Panel** (the window on its key): it kept the height of its first frames, so a section folded in it left an
  empty band and one unfolded in it scrolled behind a scrollbar. It now fits what it holds again whenever that
  changes, until the window is resized by hand.
- **Search help** (Help menu, Ctrl+Shift+/) did nothing for a member on 0.16.17: a shortcut written with a punctuation
  key now also matches by where the key is (the character it has on a US keyboard), after the character it types, so a
  layout switched by Ctrl+Shift or a slash key that types another character still reaches it. A Ctrl+Shift press that
  has not moved gives way to a shortcut typed meanwhile, so the release no longer hides or shows anything.

## [0.16.17] - 2026-12-19

### Added
- **Eevee lighting options** (File > Render with... > Eevee > Lighting options): Exposure and View transform
  (Standard, Filmic, AgX); a World (Flat colour, Sky, Sunset, Overcast or Softboxes, built into the render so no image
  files are read) with colour or tint, strength and environment rotation; and up to 8 lights (Area, Sun or Point
  light) with on/off, angle, height, distance, power, size and colour, plus All lights and Turn all lights trims and
  Reset to look. Studio, Rim and Outdoor are starting points that fill these values. The values are saved in the
  project and the same keys (`exposure`, `view_transform`, `world`, `world_strength`, `world_colour`, `hdri_rotation`,
  `light_strength`, `light_angle`, `lights`) work in `render_bridge` from the app, sculptforge-cli and the AI
  assistant. The viewport's PBR and Lit Sphere settings are not read by this render. Asked for by a member.
- **Use viewport lighting** (File > Render with... > Eevee > Lighting options): copies the viewport's lighting into
  the Eevee options in one click. In PBR the viewport's environment comes along as a new World type, **HDRI** (its
  light, smoothed: no sharp reflections; any of the viewport's environments, `hdri=` in `render_bridge`), with its
  soft box as a real key light that casts the shadow; a Lit Sphere view becomes a soft key light and a flat world that
  match its image. ACES becomes Filmic, 0.7 EV brighter to match; shadow strength and softness, ambient occlusion and
  roughness are not read. Each Eevee light has a **Shadows** switch now (`shadow` in the `lights` list of
  `render_bridge`). **Studio clay**, a fourth Eevee Look (`look=studio_clay`), suggested by fxrtst on Discord: the
  viewport's Studio clay light (the Photo Studio environment's soft box as a soft key, a blue rim and a pale fill),
  with a Filmic view transform.
- **Gizmo outer ring** (All mode): the four even-scale tabs are now one thin ring all the way round the view ring.
  Drag it away from the pivot to grow, toward it to shrink (100% where you grab it); Shift snaps to 10%, one undo
  step, and it labels itself **Scale all** while it is lit.
- **Gizmo look** (Draw > Camera > Transform gizmo, and Look in the Gizmo panel): Handle size (70-160%), Line weight
  (50-200%), Opacity (30-100%), Fade while dragging (on, half) with its own level, and Reset gizmo look. They show
  live and are saved with the preferences.
- **Search help** at the top of the right-click QuickMenu and of **Help**
  (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>/</kbd>): plain words ("undo", "smaller brush", "make a hole", "export for 3D
  print", "lost my model") find menu items and commands, brushes and tools, their keys in the active key style, and
  the guide's sections. Up to eight answers, each with where it lives, its key, **Show me** (opens the panel and
  flashes the control), **Do it** (harmless one-step commands only) and **Open guide**. Works offline, in all ten
  languages (it also matches the English names); the console command `help_search query=...` returns the same rows as
  text.
- **Lighting presets** (Material > Viewport Shading): the viewport's whole lit look as one value (shading, environment
  and its rotation, exposure, tone map, roughness / metallic / cavity, shadows, ambient occlusion, the Lit Sphere and
  every added light). A list of looks with **Save as...**, **Rename**, **Delete** and **Reset to the look before**;
  moving over the list (or arrowing through it) shows each look before it is picked. **Studio clay** is built in: a
  soft, plasticine clay look under a soft key, a strong blue rim and a faint cool fill. Your own presets are kept in
  the preferences and exported / imported as a small JSON file (**Export yours...**, **Import presets...**). The new
  `lighting_preset` command does all of it for scripts and the assistant, with the same keys the project now writes as
  `render.lighting`. Studio clay lighting look, from fxrtst's shared setup on Discord.
- **Turntable video and GIF** (File > Export): the model turned once round, 360 degrees, into ONE file to post. MP4
  (H.264, 30 or 60 fps, 480 to 2160 px) or a GIF (25, 20 or 10 fps, up to 960 px, one palette so colours don't
  shimmer, repeats forever), 2 to 30 seconds, Wide, Square or Tall, a Dark, Light or (GIF and PNG frames) Transparent
  background, an even speed or ease in/out, from your view's tilt with the whole model framed. Every frame is drawn
  offline at an exact 360 / N degree step with the full mesh, and the last is one step short of the first, so it plays
  and loops without stutter. Shows the time so far with Stop, and says the file's size when done (it suggests a
  smaller size past 20 MB). An MP4 needs nothing installed on Windows, macOS and iPad (the system's own encoder); a
  GIF, and an MP4 on Linux, use ffmpeg, with the timelapse's steps to get it, or PNG frames now with the one command
  that makes the video.
- `turntable_video path=out.mp4|out.gif seconds= size= fps= shape= background= ease= frames_only=` for scripts and the
  AI assistant (`wait=true` waits in the app); `sculptforge-cli` draws it on the CPU with no window or GPU. The
  guide's Export chapter shows how to loop a GIF on social sites.
- **2027 preview** (Edit > Preferences > Experimental, off by default; the Classic look and layout are untouched and
  come back exactly when it is switched off). It brings the Ember look (graphite glass with ember for what is active,
  and a light variant), a **Tool Shelf** over the 3D view (Build, Carve, Smooth, Move, Inflate, Trim and Detail
  families with flyouts of the existing brushes, plus Mask and Library; click, or press and drag onto a brush) and a
  **Stroke Dock** (Raise / Lower, Size, Intensity, Falloff with a draggable curve, Detail with dynamic topology,
  symmetry). Each panel folds to a labeled pill that brings it back, and Clean view hides both. On a new install the
  Stroke Dock sits above the first-start question and the how-to line (on a short view it waits as its pill). The
  `ui_2027` command sets it for scripts.
- **Open links** in What's New (Help > What's New > Full release notes): a line about a control can end with a small
  link that names it (**Open Silhouette view**) that opens the panel holding the control and outlines it, the same as
  **Show me** in Search help. A control that no longer exists leaves the line as plain text. Notes name the control
  with a new `open:` key (changes/README.md).
- **Show brush normal line** (Edit > Preferences > Cursor, and a button in the right-click Quick Menu): on as before;
  off drops the short line out of the brush ring's centre and keeps the ring and the dot. Saved in the preferences.
  Thanks tysoares on Discord.
- **Boolean preview while dragging a cutter** (Tool > Parts > Boolean > Preview): moving, turning or scaling a cutter
  with the Transform gizmo shows the Boolean result following it during the drag (before, a whole Part dragged with
  the gizmo only updated the result on release). Results up to a moderate size follow the drag; on heavier scenes the
  cutter moves smoothly over the last result and the new one lands on release, so the drag never stutters. A cutter
  sunk inside the base shows faintly through it. The picked Subtract or Intersect Part is drawn see-through over the
  result (**See-through cutter**, on by default). Thanks tysoares on Discord. <!-- queue: 1583628216642572358 -->
- **Esc cancels a Gizmo drag**: pressing Esc while dragging any Transform gizmo handle puts what it moved back where
  it was, with no undo step.
- **Parametric Head** (Tool > Parametric Head; File > New from Starter Mesh; Library > Tool > Starter meshes): a
  realistic, closed human head (skin, eyes, teeth and tongue as Parts, all quads with UVs; eyes and mouth coloured)
  reshaped live by Masculine - Feminine, an Ancestry mix (African, Asian, European, Middle Eastern), a Strength
  (character) slider, 16 named expressions (Smile, Frown, Surprise, Wink Left...), 40 face-shape sliders, 16 mouth
  sliders and 8 eye sliders (both eyes alike, or one set per eye), with Random Face, Reset Face, Reset Expression,
  Sculpt It (two subdivision levels, ready for brushes) and Shape Again. Commands `new_parametric_head` and
  `parametric_head_shape`. Head model: GNM Head by Google, Apache-2.0 (1.7 MB, no network, no neural network at
  runtime).
- **My Panel > Settings** (a button under the panel): **Layout** Stacked (as before) or **Free grid** (drop a button
  on any cell with Alt, leave gaps, a section or control takes a row, **Button width** Narrow/Medium/Wide, **Close
  gaps**), and **The key opens it as** A window or **A popup** (at the cursor like the Quick Menu (Space): held, it
  closes when the key is let go; tapped, it closes after a click on a button, a click outside or Esc). Saved with the
  layout; panels saved before load as they were. Thanks tysoares on Discord.
- **My Panel on its key** is a window you can resize by its edges, in every case (it was fixed at 300 px wide, and its
  own window was resizable only when undocked). The size is kept with the layout; with none kept it still fits what it
  holds. The key brings up My Panel's own window when it is undocked.
- **OBJ import reads `usemtl` material zones** as face groups, in order of first use. A face with its own `g` group
  keeps that group; a file with one material adds no groups. Exporting writes the groups as `g` groups, which read
  back the same.
- **Mirror Copy** (Tool > Parts, right-click a Part > Mirror Copy, `part_mirror_copy`): a linked copy of the Part
  standing as its mirror image across the X, Y or Z plane, through the world's centre or the Part's own. It shares the
  mesh, so a stroke on either shows on both, and it keeps up with moves, turns and scale of either one (one undo step
  each; undo and redo keep the pair in step). It is drawn and exported as a true, outward-facing mirror image.
  **Apply** (`part_mirror_apply`) makes it real geometry. Projects keep the pair. Thanks tysoares on Discord.
- Local symmetry is documented as working with every brush (a test now covers the common ones), not only Insert.
- **Eye column gestures** (Parts panel): press an eye and drag down or up to set every row you pass to the same state
  in one undo step; Alt+click an eye shows only that Part (Solo from the eye) and again brings the others back; a long
  press with a finger or pen opens **Show only this / Show all**. New commands `part_visibility_set`; `part_solo`
  takes an optional Part. Thanks tysoares on Discord. <!-- queue: 1583636003820933210 -->
- **Smooth group borders** (Tool > Face Groups and Tool > Reshape; command `smooth_group_borders`, also in the command
  palette): relaxes all face group borders at once, the brush's Smooth face group borders only step applied to every
  border. Strength (1-100) and Iterations (1-100); border points slide along the surface and are snapped back onto it,
  so the mesh doesn't shrink. Points where three groups meet, inner points and open edges stay; the mask holds partly,
  hidden faces stay, points on an X, Y or Z mirror plane stay on it. One undo step. Requested by tysoares on Discord.
  <!-- queue: 1583628520662376720 -->
- **Make Symmetric direction** (Tool > Geometry > Symmetry): **+ to -** (as before, the default), **- to +**, or
  **Last stroke**, which copies the side you sculpted last onto the other (until you have sculpted the Part it keeps
  +). It applies to every axis that is on, is kept for the session, and is one undo step; the `mirror_and_weld`
  command gains `sides` (one + or - per axis). Thanks tysoares on Discord.
- **Tube and Curve: Sharp or Smooth per point** (Tool > Tube > **Sharp corner**, Shift+K, right-click a dot > Sharp
  corner, `tube_corner`): each control point is Smooth (the curve bends through it, as before) or Sharp (the curve is
  smooth up to it and leaves it in a new direction). The tube is mitred at a sharp point: its ring is the bisector of
  the two spans, stretched across the bend, so the width holds round the corner with no pinch or twist (round, square
  and the other profiles; rope and braid take the bisector without the stretch). Sharp points are square dots, smooth
  ones round. One undo step per toggle; saved in the project as an optional `sharp` list on the tube (older projects
  open unchanged, and an older SculptForge opens a project with corners as a smooth curve). Simplify, Fit Smooth and
  Resample keep the sharp points. Thanks tysoares on Discord.
- **2027 preview**: the View Figure (Sculpt > Draw & Tablet > Camera) sits beside the Tool Shelf instead of under it,
  open or folded to its Tools pill, at every window size, with Compact menus, on an iPad and in the left-handed
  layout; it goes back to the corner when the shelf is hidden or Clean view is on. Hiding the Stroke Dock brings back
  a Tool Shelf the dock had folded on a tight view. Double-clicking the Falloff curve resets it and a held press no
  longer drags it back; Clean view closes an open flyout.
- **Search help** (Help menu, Ctrl+Shift+/) also works on keyboard layouts where / is typed with Shift on another key
  (Russian, German...): a shortcut written with a punctuation key matches the character the key types, and menus and
  tooltips show the keys to press on your layout.
- **Anvil**, a built-in View Figure beside **Head**, **Planar head**, **Skull** and **Model** (Draw > Camera > View
  Figure): the horn is its front, with a flat face on top, a waist and a foot, made in SculptForge. Saved in the
  preferences like the others. <!-- queue: 1574335957002485801 -->
- **Right-click the View Figure** to pick Head, Planar head, Skull, Anvil or Model in one click, or to hide it: a
  labelled **Show View Figure** button then waits where it was for a few seconds, and **Show View Figure** is also in
  Search (F3) and under Draw > Camera > View Figure.
- **Grow visible / Shrink visible** (Tool > Visibility; Ctrl+] / Ctrl+[; commands `grow_visible` / `shrink_visible`):
  show or hide one ring of faces at the edge of the visible part per press, independent of the face groups (the
  existing **Grow by groups** / **Shrink by groups** step by whole groups). A quad's halves go together, the mirrored
  side follows when symmetry is on, only the active Part changes, one undo step per press, and Shrink refuses to hide
  everything. Thanks tysoares on Discord.

### Changed
- **Export timelapse** makes its MP4 with the system's own H.264 encoder on Windows 10/11 (Media Foundation; the
  graphics card's encoder when it has one) and macOS (AVFoundation): no ffmpeg to install. Linux, and a Windows "N"
  edition without the Media Feature Pack, use ffmpeg as before; `SF_VIDEO_ENCODER=ffmpeg` chooses ffmpeg everywhere.
- **Polygon mode symmetry, first slice**: the X, Y, Z and Local toggles now work in Polygon mode. Follow symmetry:
  Extrude, Inset, Bevel, Delete and Flip (also under Radial), and gizmo moves, turns and scales of the selection (X,
  Y, Z and Local only: a gizmo move says it does not follow Radial yet). Do not follow it yet: Edge loop, Span,
  Dissolve, Merge and Collapse are applied to the selection only, not its mirror image, and the status line starts
  with "Not mirrored (selection only)". On a mesh that isn't symmetric the elements without a mirror partner are
  counted in the status line. Requested by abhitar on Discord.
- **Polygon mode view**: a drag that starts on empty space orbits the view, as it does in sculpt mode (mouse, pen and
  fingers; Alt still pans, the right or middle button and Space navigate as before). A click on empty space still
  deselects, and a drag that starts on the model still selects. To box-select from empty space hold Shift (add) or
  Ctrl (remove), turn on Lock camera (Shift+L), or tick **Tool > Polygon > Box select from empty space** (remembered).
  Requested by abhitar on Discord.
- **Brush size in mm** is off by default: the Size sliders (top bar, Draw panel, Quick Menu, Size at cursor) and the
  brush readout show the pixels only ("Size 60 px"), also for existing profiles. **Edit > Preferences > Interface >
  Show brush size in mm**, or the right-click menu of a Size slider (the top bar's too), brings the mm back, in the
  unit picked under Units. With **World Size** on the mm always shows, since the size is kept in it. Hovering Size
  still says what the brush radius is on the model. Thanks tysoares on Discord.
- **Pose all Parts**: brush strokes on the Pose Mesh are carried over at **Apply Pose**: each Part moves by what the
  strokes moved the Pose Mesh at that spot, blended smoothly between its points, on top of the Gizmo moves, in the
  same one undo step (Ctrl+Z brings the pose back). Thanks to _wacom and ABHITAR on Discord.
- The **View Figure** turns smoothly at every size and display: it is drawn small while the view moves and sharp again
  a moment after it stops, so orbiting with it on costs next to nothing, even on a big, high-resolution screen. Its
  outline is drawn faster at large sizes too, with the same picture.
- **View Figure** (Draw > Camera) is shown by default for a new profile (a saved choice is kept), about 60% bigger and
  scales with Gizmo size. It is shaded per pixel (a bright upper-left key, a deep terminator, a soft ambient, a thin
  rim and outline) instead of per triangle. The head is a calm clay head from our own CC0 starter head with its big
  forms (brow, nose, jaw, chin, ears) pushed out and no eye or lip detail; the skull is made of flat planes. **Planar
  head** is an extra choice: a head hand-modelled from about three hundred flat planes, for those who read a head by
  its planes.
- **Hide / keep by rectangle, lasso or circle** (Ctrl+Shift drag): a face counts as inside when any part of it is
  under the shape, not only its centre, so a small shape on a big low-poly face no longer does nothing. **Tool >
  Visibility > Faces: Touching / Centre inside** picks the rule (Touching by default); `hide_rect` and `hide_lasso`
  take `touching`. Dense meshes barely change. Thanks tysoares on Discord.
- **Quad Remesh** options are shown once, in Tool > Remesh; Tool > Geometry has a labelled link to it (thanks tysoares
  on Discord). Guide, help text and all 10 languages updated.
- Dynamic topology and the topology refresh (<kbd>N</kbd>) spend less time per step on symmetric Parts (the same
  result).

### Fixed
- Export timelapse when ffmpeg isn't installed: instead of an error telling you to set SCULPTFORGE_FFMPEG, a dialog
  gives the steps for Windows, macOS or Linux (PowerShell's winget command, now `winget install -e --id Gyan.FFmpeg`,
  which no longer stops at "multiple packages found"), a **Copy command** button, **Pick ffmpeg** to choose an ffmpeg
  you already have (such as ffmpeg.exe in an unzipped download; SculptForge checks it is ffmpeg and remembers it, also
  for scan to splat videos) and **Check again**, which goes on with the export you chose. No restart needed.
- **My Panel** in a window of its own did not take a button dragged onto it from the main window: by the time the drag
  ended the main window had lost track of the pointer. It takes the drop where you let go now.
- **My Panel**: a right-click on a button or a section title listed **Remove from My Panel** once for every entry in
  the panel (and removed the first, not the one clicked). One entry, the right one.
- **My Panel** holding a script's panel: the panel's controls are now scoped by their place in it, so two scripts'
  panels with same-named buttons, sliders or check boxes (a preset called "0" in both) never share an ID, and the
  panel no longer drew the whole **Python scripts** list under itself. A test adds two scripts' panels with same-named
  controls to My Panel.
- **Pose all Parts**: brush strokes on the Pose Mesh made **Apply Pose** do nothing and **Cancel Pose** threw the
  whole pose away. Cancel Pose now asks first with **Keep posing** as the default, and both are one undo step: Ctrl+Z
  brings the Pose Mesh back with its whole history, Ctrl+Shift+Z applies or cancels again. Thanks to _wacom and
  ABHITAR on Discord.
- Appending, renaming and deleting a Part (part_append, part_rename, part_delete) are undo steps, so `undo` and `redo`
  work on them and an MCP `batch` holding them (a Boolean chain: append cutters, boolean_parts, rename) rolls back to
  the exact scene when a command fails instead of replying "ROLLBACK INCOMPLETE". Fixes #266, thanks @SurrealByDesign.
  The MCP instructions, the batch description and the scripting guide say which Part commands are still not undo
  steps.
- **A Part with a Boolean on showed no mask**: the Boolean preview drew its result without the active Part's mask, so
  masking such a Part looked like nothing happened (the mask was there and still held strokes back). The result now
  carries the mask, follows mask edits and a mask stroke on the base, and shows it in every shading mode as on any
  Part. Reported by tysoares on Discord (thanks tysoares on Discord).
- **Gizmo Ctrl+drag copy**: Ctrl+drag on a gizmo handle now copies whatever the stroke mode is (before: only Dots;
  Lasso, Rect, Circle and Polyline masks took the press), and on a Tube Part it copies the Part with its curve points
  and drags the copy (a click that moves nothing makes no copy). Off the handles Ctrl still masks. Thanks tysoares on
  Discord.
- Face Group > By normals (`facegroup_auto_by_normals`) compared each face with the first face of its group, so a
  smooth sphere or cylinder broke into vertical stripes and stair-stepped patches wherever it had turned the angle
  away from that face. It now joins two neighbouring faces whenever the fold between them is within the angle (region
  growing across edges), so smooth curvature never splits and only creases sharper than the angle do; a cube at 45
  degrees is still 6 groups. Reported by a member on Discord, thanks tysoares on Discord.
- **Spiky shards after Hide with Dynamic topology**: Dynamic merges triangles as it goes, so the surface holds fewer
  triangles than the layout the view was built for; Hide (or Show all, Isolate) then sent that layout's last triangles
  into a buffer sized for the smaller mesh, the graphics driver refused it, and the rest drew as long spiky triangles
  over the model (the mesh itself was fine; Undo, reopening, or any full redraw cleared it). The buffer now matches
  the layout. A UI test (dyntopo_hide) now fails on any graphics-driver error after Dynamic strokes and a hide. Part
  of #244, thanks @cheteron.
- **Brushes across two overlapping shells** (thanks to wacom on Discord): a Clay Slab (Alt, subtract) stroke, and
  Clay, Flatten and the other plane brushes, that crossed from one shell of a merged Part into another one overlapping
  it pinched and left wavy ridges at the seam, and the building ones pulled the hidden inside of the other shell up
  through the skin. The brush now works on the surface it can see: what lies inside the other shell, facing you but
  covered, no longer tilts the brush's plane, sets its cut depth, or moves.
- **Resized side panels snapped back**: a tray dragged between Compact and Full jumped to 240 or 480 px when released,
  and the left shelf to one of three widths; both now keep the width you let go at, saved with the layout (thanks
  tysoares on Discord). **Left-handed layout**: the tray's resize handle dragged backwards (left became right); it now
  follows the panel's side (thanks tysoares on Discord).
- **Gizmo Move drag**: the gizmo and its pivot now travel with the Part (or the selection, or a Tube's points) during
  the drag instead of staying behind and jumping on release. Turning and scaling still happen about the pivot, which
  stays put; a pivot you placed yourself (Alt+drag, Alt+click) is still yours, and undo and redo put the gizmo back
  and forward as before. Thanks tysoares on Discord.
- **Smooth** on a very dense model, Dynamic topology off, handles deep narrow grooves better: after a Crease at 70 to
  90 percent Intensity it leaves far fewer knots and zigzags, and much less stretching (reported by cheteron on
  GitHub). Some clean, evenly remeshed grooves still need more work.
- **Tendril** with Dynamic off: a long pull (a few brush widths on a dense Part) folded thousands of triangles over
  their neighbours where it pinched, and a pull across an earlier one folded more (#204). The pull now refines the
  stretched trail as it goes, only where it stretched past the Part's own detail; a short pull changes no triangles,
  and the whole pull is one undo step. Not done yet: a pull that stops abruptly on a dense Part can still leave a
  handful of tiny folded triangles at its tip; the per-step cost of the refinement is also still being brought down.
- **Wireframe in perspective**: with the orbit pivot close to the camera and the model far behind it (after a pan or a
  pivot set on a near surface), the wireframe looked like it leaked (lines of the back of the model showing through,
  front lines dropping out); the lines now keep their place in front of the surface at any distance. Orthographic
  views are unchanged. Thanks tysoares on Discord.

## [0.16.16] - 2026-12-18

### Added
- **First-moves hint**: a new install shows one line along the bottom of the 3D view, "Sculpt: drag on the model.
  Turn: right-drag. Zoom: wheel. Move: Alt+drag. Undo: Ctrl+Z.", in the words of the input in use (Blender and Maya
  keys, fingers). It waits for the welcome and the first-run notes, hides while a stroke is in hand, and goes away for
  good once you have turned and zoomed the view by hand. Edit > Preferences > Hints lists it ("How to turn, zoom and
  undo") and brings it back. In all 10 languages. The welcome now offers **Start from a head** and **More starter
  meshes** right under the lesson and the quick tour, above the look and the keys, so it no longer sits below the fold
  on an iPad.
- **Calm first start**: a new install no longer opens the welcome. It opens on the scene with the brush ready; the
  machine note and the other first-start cards wait until the first moves (turn, zoom) are learned (or ten minutes of
  use); a card not yet shown at quit comes at the next start. One non-blocking bar, once, asks "Where are you starting
  from?": **New to sculpting** (also Esc, the close, or no answer for two minutes) keeps the how-to line and its **New
  here? Your first sculpt (10 min)** button; **I've sculpted before** hides the line and offers **Classic sculpting
  keys**, **Blender keys** or keep the current keys (never switched silently). The answer is kept in ui.json and
  changes in Edit > Preferences > Interface > Starting point. The welcome is now **Help > Getting started**. A new
  install also starts with three soft lights (key, fill, rim) and the Clay brush, which lays a readable ridge where
  Standard raised a faint one; an existing install keeps its look and brush. In all 10 languages.
- **Save chip** in the top bar on iPad and other touch layouts: a labelled **Save** button with the state (an orange
  dot: unsaved changes; a check, "Saved": everything saved), and an arrow (or a long press) for **Save As...** and
  **Save Snapshot**. Before, Save was only in the File menu, two taps down. It keeps its place in a narrow top bar, in
  landscape and portrait: the version, the tier chip, Turbo and the layout numbers give way first, then the last menus
  go behind >>. Ctrl+S and the File menu are unchanged.
- The Blender add-on (1.3.1) and SculptForge tell each other their versions: when the add-on is older than the one
  SculptForge comes with, **File > Blender**, Send to Blender and Receive from Blender say so in plain words, and so
  do the add-on's panel, its preferences (which now show the add-on and Blender versions) and its messages, with how
  to install the new `sculptforge_bridge.zip`. A send that places Parts by their transform (moved Parts, Linked
  Duplicates) is refused by an add-on before 1.3.0 with "update the add-on" instead of stacking the objects at the
  origin. Beta builds carry the add-on under its own version (1.3.1), plus `sculptforge_bridge.zip`.
- **Show symmetry line** (View menu, and under the symmetry buttons in Sculpt > Symmetry & Gizmo; `symmetry_line
  on=true|false` in the command language): a thin line in the axis's colour where each Symmetry plane (X, Y, Z; with
  Local, the Part's own) cuts the active Part, so you see where strokes mirror (a plane seen from the side is a line,
  from a corner a square). Off by default, saved in the preferences. Requested by the_grass_trainer on Discord. <!--
  queue: 1583005119950098513 -->

### Fixed
- Opening one of SculptForge's recovery copies (**Autosave**, **Autosave (previous session)**, an AI-replaced scene)
  now gives untitled work: **Save** asks for a name, so what you save is no longer replaced by a later autosave.
- **Send to Blender** (and the Maya, 3ds Max and Bridge sends) lost the transform of moved Parts: the Linked
  Duplicates of a Part all arrived at the origin, on top of the first. Blender now gets each Part where it is: Linked
  Duplicates are one shared mesh (Blender's linked duplicates, "Cube link 1" and so on keep their names), each with
  its own location, rotation and scale; a moved Part comes with its matrix. Sending back keeps the Parts' transforms.
- **Eevee Studio render washed out**: the Studio look lit a Part with far too much light and a bright world, so a
  mid-grey surface came out near white, shadows were filled in and different sculpts all looked alike. Studio, Rim and
  Outdoor now use a calibrated exposure (a mid-grey Part renders mid-grey, with readable shadows and no orange cast
  beyond the Part's own paint). Reported by a member.
- The timeline strip was a clock and "0/0" with no word; it now reads **History** (and its folded tab too). The brush
  **Size** readout reads "Size 60 px, 36.2 mm", and hovering it explains that the mm is the brush radius on the model
  under the cursor, in the model's own units; it says so even where the shelf is too narrow to print the mm.
- **Welcome back** after a crash: closing SculptForge without answering the card no longer drops your recovered work.
  The next start offers it again, and no later autosave writes over it until you choose **Restore my work** or **Start
  fresh**. What's New after an update no longer takes the card's place.
- Dark specks and lines over a model while orbiting, gone at rest (seen after a Quad Remesh): a model's thin parts
  kept their full detail in the lighter view used while the view moves, and the seams between them and the lighter
  parts around them opened into small cracks. The lighter view now never mixes the two: where a thin part is in view,
  the model draws in full detail (or its motion view) while it moves (reported by rand_gogh on Discord).
- **Remesh unhid the Part**: Remesh after each stroke (and Quick Remesh, the Voxel Remesh button and Quad Remesh)
  rebuilt the surface with every face shown again, so a Hide Outside came undone after the first stroke. Hidden faces
  now carry across every remesh (each new face is hidden when the old surface nearest it was; face groups still follow
  Keep Face Groups). Voxel Remesh and Quad Remesh no longer ask to unhide first (@cheteron, part of #244).
- **Smooth** with Dynamic topology off on a very dense model could turn the walls of a narrow groove or slot (made by
  Crease, finer than Smooth's reach) over each other, leaving a jagged knot or a zigzag along its floor and rough slot
  edges, anywhere on the model and not only on the mirror line. Smooth now keeps such a groove's walls from crossing
  and never turns a triangle over (reported by cheteron on GitHub).
- **Smooth** left a deep, narrow fold (a skin crease, a slot) as it was on a very dense model when the fold lay in a
  band of much finer triangles, while the same fold on a smaller piece of the model smoothed. The fold now comes down
  over a few strokes. On a very deep fold a hairline or a few specks can remain along the old line; another stroke
  softens the hairline.
- **Smooth** was twice as strong along the mirror line (Symmetry on) as on the rest of the model, because the mirrored
  copy of a dab on the line smoothed the same surface a second time; strokes there now smooth exactly as they do with
  Symmetry off, also with Connected only ticked (reported by chet9999 on Discord).
- **Smooth keeps volume** on a dense model could make the bottom of a narrow V-shaped groove (where two tubes meet, a
  skin fold) sharper than it was, most of all along the mirror line; the groove now softens as it does with the plain
  Smooth (reported by chet9999 on Discord).
- **Smooth** with Dynamic topology off did nothing on a very dense model whose surface is faceted or finely grooved,
  when the brush was large (the same strokes with Dynamic on smoothed it): such a surface now relaxes under any brush
  size (reported by chet9999 on Discord).
- **Parts list** (Tool > Parts): a click on a Part you can see no longer scrolls the list (it used to centre the
  clicked row). A Part chosen from outside the list (a click on the model, Alt+click, a key) scrolls the list only as
  far as it takes to show its row. (reported by the_grass_trainer on Discord)
- **Quad Remesh** on a Part that looks closed but whose halves share no points (a split seam, an unwelded import): the
  two halves were remeshed as two open pieces and the result had a gap along the seam, with or without Fill Holes
  First. The doubled points of the seam are now joined first (nothing else moves; the status line says so). And a
  closed model that still comes out with open edges is no longer handed back open: the holes are capped, else the
  Legacy method's closed result is used, else the Part stays as it was and the status line says why. (reported by
  the_grass_trainer on Discord)
- **Parts list**: a Linked Duplicate's link badge (the chain and its count) now sits on the Part's thumbnail instead
  of at the end of its name, where it printed over the last letters ("Sphere 2 link" read as garbled text with a "+1"
  after it); names keep the whole name column. Merge Down and Linked Duplicate themselves add no extra piece (checked
  by a test).
- Pulling a folded panel open by its edge line could open it wider than it was before the fold (the left shelf at its
  widest wherever the pull ended) while a click brought it back at its own size. A pull now opens it at the size it
  had; pull again from the open edge to resize it.
- Folding the left brush shelf with its edge line and opening it again made the brush tiles and the colour picker come
  back smaller, and smaller again on every cycle: the fold's easing squeezed the shelf's width, and the shrink-to-fit
  ran on those frames and never grew back. The right shelf folded and opened the same way (reported by tristratos on
  GitHub, #278).
- **Silhouette view** in Japanese: opening the window no longer fails on two checkboxes with the same ID ("Flip" and
  "Invert" both read 反転). A new test opens every palette and panel in all 10 languages and refuses two items that
  share an ID.

### Changed
- **Signed-in devices:** SculptForge now works on 2 devices per account (it was 3). On a third device, it lists the
  two (model and the day each was last used) so you can sign one out; nothing is signed out unless you pick it.

## [0.16.15] - 2026-12-16

### Added
- **`save_image`** in `sculptforge-cli`: writes a PNG of the visible Parts, drawn on the CPU (no window, display or
  GPU), the same picture as the headless MCP server's `viewport_image`, with its size, view, framing and zoom options.
  For example `sculptforge-cli -c 'open path=bust.sfproj; save_image path=bust.png preset=front'`.
- **Spacing** in Tool > Tube > Brush along curve: how far apart the stamps are, in brush radii (the same value as
  `curve_stroke`'s `spacing`). Left at the start, the brush's own spacing is used, as before; 2 puts one stamp after
  another edge to edge, so a stitch, rivet or scale alpha repeats along the curve instead of blurring into one band.
  The guide's Tube chapter says how Width and Spacing make a pattern and that the stamps turn with the curve. Reported
  by Clarois3D on Discord.
- **Switch** (Tool > Morph): swaps the surface with the stored Morph Target (suggested in the 2026-12 members
  session): the surface becomes the stored shape and the target becomes the shape it was. Whole Part, positions only
  (the mask and hidden faces hold nothing back, so Switch again returns exactly), one undo step, works with the Morph
  brush afterward. Greyed with a line saying why when there is no target or it was stored on a different mesh. Command
  `morph_switch` for scripts and the AI assistant. <!-- queue: 1579662357058289827 -->
- **Silhouette view** (View > Silhouette view, the `silhouette` command, bindable and shelf-able): a floating,
  resizable window with the visible Parts as a flat dark outline on a light ground, from the view you work in (it
  follows an orbit) or from a saved view you pick; Flip and Invert. It redraws only when the view's direction or lens,
  the scene or the window's size change, not while a stroke or another edit drag runs (it catches up when you let go),
  and costs nothing while closed. Saved views (View > Views): the ... button (or a right-click) renames one, sets it
  to the current view or deletes it; keys 1-9 go to the 1st to 9th where the key style leaves them free (the Classic
  keys 1-8, the Blender keys 1-9; on the SculptForge keys the digits pick brushes); new 3/4 view; the `saved_view`
  command. Lens: the field of view in degrees beside the mm, a 24 mm preset, the `lens` command. Projects keep the
  same fields: older projects open, newer ones open in older versions. On touch screens the close button of floating
  windows is drawn once, not twice. Requested by Hameron on Discord.
- **Meshy 7.5** in the fal.ai model list (Generate 3D). Meshy models on fal.ai (7.5 and 6) now skip texturing, as the
  direct Meshy service already did: SculptForge sculpts the shape, so you save the texturing time and credits.
  Suggested by @ChenZiHong-Gavin (#277).
- **Pose all Parts**: an adjustable **Pose Mesh detail** above the button sets how detailed the Pose Mesh is (the same
  value as `figure_pose_begin triangles=N`).

### Changed
- **Move with Front faces only**: pulled a long way (more than about a brush radius) while Front faces only is holding
  part of the surface still, Move now says so in the status line, not only at the press: the held band stretches into
  a lip and the hint tells how to pull the surface fully (turn the option off). Reported by a member.
- The start-up update check is skipped in automated runs (benchmarks, scripts and tools that start SculptForge with a
  temporary settings folder). A feed named with `SF_UPDATE_FEED` or by a studio is still read, and a normal start
  checks once a day as before.

### Fixed
- Phones and tablets: on the membership screen the on-screen keyboard no longer covers the member-code box. The screen
  stays above the keyboard, a **Paste** button sits by the box, and a code copied with the words around it is taken.
- **Dynamic topology on thin walls** (#244, thanks @cheteron): raising the detail on a thin, low-detail surface (for
  example Smooth at a high Detail) no longer folds the new triangles through each other along the rim. Sharp edges
  stay where they are and flat faces stay flat. A knot already in a model is not removed by this.
- **Render with Eevee** (File > Render with...): the cursor no longer lags while the Render window is open (the window
  checked that your Blender was unchanged by reading the whole program every frame; it now does that once and again
  only when the file changes). The window's contents no longer spill past its edge and can't be scrolled out of reach,
  and the window stays on the screen (a position that left it is pulled back, and none is saved). The render now asks
  Blender to read your vertex paint colors, uses them as the material's color, and is shown with the Standard view
  transform instead of Blender's washed-out default. (reported by a member)
- Phones and tablets: the **Got it** button on the first-run card is no longer cut off on dense screens.
- **Pose Mesh Gizmo**: in Pose all Parts the Gizmo stays where you put it while you mask and sculpt on the Pose Mesh
  (reported by _wacom on Discord). It used to jump to the new mask's centre, or to the world origin when nothing was
  left unmasked, so it had to be placed and turned again after every mask step. Outside a pose it follows the mask as
  before.
- Dark patches/specks while orbiting after a Quad Remesh: on a fast graphics card the view used a budget meant for
  brushes instead of the one measured for the card, so a big Part switched to its lighter coarse view on every orbit
  and back to full detail at rest. The view now uses the measured budget (Preferences > Performance, View budget),
  still lowered when frames get slow; slower machines keep the coarse view while orbiting as before. And in the coarse
  view, back faces (a sheet's underside, inside a sleeve or visor) were lit while the view moved and dark at rest;
  they now shade as at full detail (reported by rand_gogh on Discord).
- **Smooth** did little, or left a rough, knotted patch, on a thin dense mesh such as an Extract shell after Voxel
  Remesh (Resolution about 200) with Dynamic topology off. It now smooths these.

### Security
- **Member sign-in**: replacing a member code now ends the sign-in on every device that used the old one at its next
  check (before: up to 14 days later). A signed-out device can no longer sign others out, and a refund or dispute in
  the current period counts even after a later charge. A membership now works on 2 devices (was 3); those already
  signed in on 3 keep them.

## [0.16.14] - 2026-12-14

### Added
- **Eevee (Blender)** in File > Render with... (`render_bridge backend=eevee`): choose your Blender once (**Choose
  Blender...** or **Use Found**; you confirm the program before it ever runs, and it asks again if the file changes),
  then **Hero Still** (one PNG) or **Turntable** (2 to 120 frames, default 36) with the **Studio**, **Rim** or
  **Outdoor** look. Width up to 4096 pixels, Match view as before. The window shows the frame a turntable is on,
  **Stop** ends a render, **Back to Renderers** returns to the Hydra list.
- Eevee runs Blender headless from a job folder SculptForge writes (your scene as USD, a data-only job file and our
  own render script), with Blender's factory settings and a cleaned environment; only the PNG files it writes are read
  back, and no `.blend` is opened or saved. No Blender stays running, there is no connection to it. A studio policy
  `"render": {"bridge": "never"}` turns it off with the rest of the render bridge.
- `sculptforge-cli` renders Eevee stills and turntables with `render_bridge backend=eevee mode=still|turntable
  look=studio|rim|outdoor frames=N` (`--blender PATH` names the Blender for that run; the commands take no program
  path).
- **Website in your language**: the home page and every page its header, footer and menu lead to (the guide and legal
  pages aside) now come in German, Spanish, French, Italian, Brazilian Portuguese, Japanese, Korean, Russian and
  Simplified and Traditional Chinese. A first visit opens in your browser's language, and the language menu in the
  header switches at any time.

### Changed
- **Generate 3D** is simpler to set up: a key applies when you paste it or press Enter and shows **Key saved (...)**
  with **Remove key** (no **Save settings** step; the service and model are kept as you choose them); an image drops
  onto a labelled drop zone or anywhere on the window; the line above **Generate 3D model** says which host it sends
  to and who bills it; the first-time confirm is one **Allow and generate** button that says what is sent, where, and
  who pays; Model id, Candidates, Remove flat background and the result choice are folded under **Options**; progress
  shows the time so far.
- **Preferences > AI > Online AI services** has **Allow** beside each service, not only **Revoke**.
- A Part made by an AI tool's **image_to_3d** is named **Generated**, as the Generate 3D panel names it.
- A dense model's coarse view while the view moves no longer collapses to a few big flat facets when no coarse level
  fits the frame budget: it takes the finest level near the cheapest one instead of the coarsest. This is a possible
  cause of a model flickering between a coarse faceted look and the smooth one after Quad Remesh (reported by
  rand_gogh on Discord; tell us if it still flickers).
- Phones and iPad: the File menu leaves out the desktop bridges (Blender, Maya, 3ds Max, ArtCraft, Bridge, Send to
  Unreal, Watch USD file, Render with, Capture from phone), and the iPad has no Quit row.

### Fixed
- An AI tool's **Allow this AI step?** for Generate 3D or the AI Brush now shows the host and who pays, and its Allow
  also allows that service, so the step is no longer refused right after you allowed it. The refusal a script gets
  names the exact buttons that allow the service.
- On a new phone the one-time **Tap to show the tools** bubble no longer covers a window you open while it shows
  (Generate 3D's Model list).
- **Android**: the window's bottom edge now respects the system navigation bar (3-button and gesture), so a menu or
  panel's last rows are no longer under it.
- **Android and iPad**: palette headers, Controls and the User Guide no longer show the desktop "Open in its own
  window" button (a touch app has one window); the Reference images section no longer says to drop images on the
  window.
- **Android and iPad**: the Bench chip beside the title (Sculpt, Paint...) has an outline and a bold arrow on a finger
  layout, so it reads as the button that switches Benches.
- **Android**: a phone whose screen is set to its highest resolution (a Galaxy Ultra at QHD+, 480 logical px wide) is
  a phone again, with the folded shelves and the phone tour hints, not the tablet layout.
- **Welcome back** in the iPad and Android store versions: after a crash, the recovery card now works on the app's
  first screen. **Restore my work** loads the sculpt for **Save As...** and export, **Later** keeps it for next time,
  and the autosave is not deleted or written over while sculpting is locked.
- **Smooth on a spike**: with Smooth keeps volume on (or Alt held), a sharp spike on a low-poly mesh barely moved
  under the brush; it now rounds off as fast as the plain smooth does, while the rest of the form keeps its volume.
  Plain Smooth and dense meshes are unchanged. Reported by chet9999 on Discord.
- iPad and Android: buttons and lines cut off on small phones, and in some languages, now wrap and show in full.
- Phones and small tablets: the File menu (and every menu with sections) no longer starts past the left edge of the
  screen. Its sections are tabs above it, rows are 48 dp tall, and it stops above the brush row so a tap outside
  closes it.
- Android: Back closes an open menu or list, then the cards, before it leaves the app. Before, it left the menu open
  and sent the app to the background.
- Phones and iPad: **Save As** and every export ask for the file's name in a sheet at the top of the screen (the
  keyboard never covers it). It shows the folder, offers Replace when the name is taken, and Back or Cancel closes it.
  Before, it saved as "Untitled-<number>" without asking.
- Phones: the bottom brush row keeps 72 dp tiles once it scrolls anyway, so names read in full instead of "Clay
  Bl...". The compact timeline drops its extra buttons on a narrow screen instead of drawing them over its step count
  (Hide stays).
- Touch: a finger swipe on an open menu or the brush row scrolls it, even when it starts on a row or a tile, and fires
  nothing. Before, the row under the finger ran (a swipe from Save As opened an export) and a long menu scrolled only
  by its thin bar. A tap outside an open menu closes the menu and nothing else: it neither picks the brush tile under
  it nor folds the brush row.

## [0.16.13] - 2026-12-12

### Changed
- Repo tooling only: a patch release of already-landed shell, UI, strings or docs fixes can be cut as a hotfix from
  the last tag (scripts/release.sh --hotfix), with every gate except the PC suite, and is merged into main afterwards.
  No app change.
- A project's copy of a brush you already have is now tagged "project (older copy)" in the Library, with a tip saying
  yours is kept, and the status bar names the exact copy it made (for example "Mine (project 2)").
- When a brush's saved picture (alpha) can't be loaded any more because the image moved or was deleted, the status bar
  says so and that Save Brush Settings keeps the picture you pick next. It used to stay silent.

### Fixed
- **iPad after minimising**: coming back to the app in landscape no longer draws it in the portrait shape (top-left,
  black band to the right, the 3D view cut off). The check that puts the view back to the window's size never ran (it
  looked for the window as the view's parent).
- **Tube point indices**: a very large index typed into a tube point command (for example `4294967297`) is now refused
  with the "indices must be from 0 to N" message instead of wrapping around into a valid point.

## [0.16.12] - 2026-12-12

### Fixed
- **iPad**: after the app was minimised and brought back, the picture could stay at the portrait shape in the top-left
  of a landscape screen (black band on the right, the 3D view cut off at the bottom). The view is now put back to the
  window's own size on every frame and event, and the layout follows it.

## [0.16.11] - 2026-12-12

### Changed
- **iPad and Android: AI features hidden for now**: AI Brush, Generate 3D and Community brushes need a network
  connection these apps don't have yet, so they are hidden there instead of failing with "could not reach the
  service"; **Preferences > AI** says so.
- **Hide all panels** (Shift+Tab, View > Hide all panels): a clean workspace with every shelf, tray and edge grabber
  out of sight and the menu bar still there; the same key, Tab or View > Show all panels brings everything back
  exactly as it was, each shelf with its own folded state. A note says so the first time. Not kept for the next start.
  Desktop only.

### Fixed
- Choosing an alpha in the Alpha picker, a stroke in the Stroke picker, or Load image... left the menu open until a
  click outside or Esc. A choice now closes its menu.
- **iPad: typing no longer makes panels open and close**: each letter typed in a text field (a Library search, a
  rename) restarted the on-screen keyboard and moved the whole screen, so the panels laid themselves out again with
  every key. The keyboard now stays up while you type, nothing moves, and a floating window whose field the keyboard
  would cover moves up just enough to stay in view.
- **iPad: an Apple Pencil tap on a text field brings the keyboard** (it waited for handwriting that the field could
  not take).
- **Eyedropper** (Color shelf): on a touch screen the colour change was easy to miss. Press the model and drag: the
  paint colour (the swatch) and a loupe above your finger show the colour under it live, and letting go on the model
  takes it ("Picked #RRGGBB"). Letting go off the model, Esc, or the button again puts the old colour back.
- **Fill Holes** no longer puts back a duplicate triangle for every loose triangle in a Part. A loose triangle (three
  open edges of its own) was "capped" with the same triangle turned round, so Find Problems then showed duplicate
  triangles, **Fix all** deleted them, Fill Holes made them again, and so on round and round on a scanned or generated
  model. Fill Holes now leaves a loose triangle alone and says so ("1 loose triangle left (a cap would only repeat
  it)"), and Find Problems > Holes > Fix reports the same ones as loose sheets or fins.

## [0.16.10] - 2026-12-12

### Changed
- **Edges**: one solid line per panel. Every shelf, tray and the Library now draws the same plain line on its edge
  toward the model; where two panels share an edge (a shelf and its tray, the top shelf and the Library), a small gap
  keeps their two halves apart. Click it to open or close the panel, drag it to resize, as before.
- **Android and tablet top bars**: the full-screen app no longer draws the desktop minimise and close buttons (there
  is no window to minimise or close). The tool row under it keeps room for its readouts (Size in px and in the model's
  unit, Intensity) and, when the window is still too narrow, the last items (Add / Sub, Dynamic, symmetry) fold behind
  a labeled **More** button instead of being cut off. The brush shelf fades at an edge that has more brushes to scroll
  to.
- Repo tooling only: the mode-matrix UI test clears splats between cases (Sculpt to Splats had left its cloud in the
  document and slowed every later case 3x on software-GL runners) and runs as eight shards instead of four. No app
  change.

### Fixed
- A project's copy of a brush you already have now keeps its "NAME (project)" label whole when the name is long or
  uses non-English letters (it no longer cuts a letter in half), and opening the same project again no longer adds
  another "(project)" copy of a brush that is already there.
- **First-start hint on phones**: the one-time "Tap to show the tools" bubble slides clear of the corner axes and the
  view's name ("Front view") instead of covering them.
- **Boolean** orbit: with Preview on, turning the view with a drag that starts over a cut now turns about the surface
  you see there (the floor of the cut). It used to turn about the middle of the model, so the cut seemed to swing
  away; the same goes for Alt+middle click "centre on the pointer". A picked cutter, Preview off and a shown cutter
  work as before.
- **Edges**: a panel alone on its edge now has a line along the whole edge, not half of it (the brushes shelf when the
  Library lives at the top, a side shelf with an empty tray). With the Timeline at the bottom (or the top) of the
  model, the line stays on the shelf's own edge under the Timeline and its tab instead of floating above them, and a
  click on the Timeline or its tab is still the Timeline's. (Reported by ebarranco)
- **Quad Remesh** from the console, a script or an AI tool (the `qremesh` command) no longer freezes the window for
  the whole run: on a big Part (about 600k triangles) it took minutes with the window not answering, and quitting it
  then left nothing in the log. It now runs in the background like the Quad Remesh button, with progress, **Cancel**
  and the status line, and the Part stays as it was when it fails or is cancelled. A failure inside the remesh (no
  memory, a failed check) is reported as an error instead of ending the app, and the log now says when a command has
  held the window for more than 10 seconds ("still running after N s").
- **Welcome window on iPad and Android**: it waits for the first-start screens, then its X, Close and Membership
  buttons work with a tap (they were covered and did nothing).

## [0.16.9] - 2026-12-11

### Added
- **Draw Tube > Points** turns the view when you drag and places a point when you click (Lock view brings back
  drag-to-place). Requested by _wacom on Discord.
- **Curve points**: Select all, Grow and Shrink (Tool > Tube), a Ctrl+Shift+drag loop that selects the points inside
  it, and **Keep on surface** (off at first) that holds a curve's points on the other Parts while the gizmo or a
  dragged dot moves them. Requested by _wacom on Discord.
- **Repeat along curve**: Edit the source Part, Edit the curve and Select the result in Tool > Tube, and a line that
  says which Part is which. Requested by _wacom on Discord.
- **Tube**: Thickness scales the radius of the selected points (or every point) by one factor, keeping the differences
  between them (command tube_set_point with indices and radius_scale); a Curve Part shows the tube it will make while
  you move its points or hold Thickness. Requested by _wacom on Discord.
- **Repeat along curve**: the Size and Size at the end sliders drag down to 0.01 (logarithmic) instead of stopping at
  0.1; typing still goes up to 100. Requested by _wacom on Discord.

### Fixed
- **Draw Tube > Freehand**: the stroke just drawn is now the selected Part, so the Shape sliders update it live and
  Repeat along curve is there at once, as Points style always did (it used to stay unselected until you picked it in
  Parts). Requested by _wacom on Discord.
- **Library strip on phones**: with the Library open on a phone held upright, the left shelf and the right rail now
  start below the strip, so the Standard tile, Undo/Redo, Dots and Frame stay reachable. Held sideways there is no
  room for them under the strip: both side shelves fold while the Library is open (their edge lines stay, and pressing
  one closes the Library and brings the shelf back), and closing the Library restores what was open. Desktop and
  tablet layouts are unchanged.
- **Brush picker header**: on a tablet held upright, or any narrow window, the Sort button sits first in the header
  and keeps its full label; the "Type a letter..." hint is the part that is cut.

## [0.16.8] - 2026-12-11

### Changed
- **Edges**: every shelf, tray and the Library now has the same thin line on its edge toward the model, open or
  folded, with no boxes on top. Click (or tap) it to open or close that panel; drag it to resize the panel, which
  settles on its nearest size when you let go and folds when dragged small enough. A folded side shelf and its tray
  share one edge: the upper half, a solid line, brings the shelf back, the lower half, a dotted line, the tray. The
  top edge carries the top shelf (left half) and the closed Library (right half). The Library's close button and its
  1-4 row buttons are gone: its edge closes it, and dragging the edge sets the rows and thumbnail size together (Rows
  stays in Preferences > Library). On tablets and phones the line is a little wider and takes a finger anywhere near
  it (44 pt on iPad, 48 dp on Android), the orange pills are gone, and a swipe in from the very edge of the screen is
  left to the system (Back, Home) instead of opening a shelf. (Suggested by ebarranco)
- **Menu size follows the screen**: the Aa chip beside the model is gone. Automatic now picks the size from the
  display: compact on 720p and 768p screens, standard at 1080p, larger at 1440p and on a 4K screen at 100 % system
  scaling. Menu size stays in Preferences > Interface (also the Menu size search); a size you chose before is kept.
- Development checks: a failing guard in the automatic pre-merge test run now reports which check failed, and code
  changes are checked on Windows and macOS before they are accepted.

### Fixed
- A custom brush you tuned no longer goes back to older values when you open an older project. Projects keep a copy of
  your brushes; opening one used to put its copy over your brush of the same name, so the sliders (Auto smooth,
  Hardness, Tip sharpness...) looked reset after a restart, and the next slider touch saved the old values over your
  brush. Now your brush wins, the project's copy is added next to it as "NAME (project)", and the status bar says so.
  A brush the project carries that you don't have still arrives as before, and an identical copy adds nothing. Brushes
  already overwritten this way can't be brought back: tune them again.
- The Sculpt Timeline strip (and its tab) no longer draws over a floating window: it covered the User Guide's title,
  back and forward buttons, search box and "Open in browser" so they looked cut and dimmed. Floating windows now
  always open and stay above the strip, whichever was shown first.

## [0.16.7] - 2026-12-11

### Added
- **Mask the original** (Append > Insert on the model): the mask setting there is now one choice, Mask nothing, Mask
  the inserted piece (the option from before) or Mask the original. With Mask the original the model that was there is
  masked and the new piece (and its mirrored copy) is not, so you can sculpt it, split it or give it a face group at
  once. The model's own mask is replaced; Undo brings it back. A saved preference: an earlier setting with Mask the
  inserted piece on stays on. The `insert_primitive` and `insert_mesh` commands take `mask_original=true`. (Requested
  by _wacom)
- **Pivot on the inserted piece** (Append menu, beside Place at origin): after Insert on the model the Gizmo's pivot,
  and the rotation about it, sits at the centre of the new piece. Off at first, so nothing changes until you turn it
  on. Undo puts the previous pivot back. In the Classic setup the row shows with Show newer menu rows (once on, it
  stays). (Requested by _wacom)
- **Quad Remesh**: **Target Quads** goes down to 16 (it stopped at 100), for very simple blockout meshes. A box or a
  ball takes 16 quads; a head or creature blockout needs about 70 for a clean layout, so a lower number is raised
  until it holds and the status line says so. The **50%** button and scripts (`qremesh`) take the same floor.
  Requested by _wacom on Discord (shipped in 0.16.5 without a CHANGELOG entry).

### Changed
- Google Play listing wording updated.
- The GitHub new-issue page now links to the Get involved page (members, creators, referrals, ideas) first.
- **Android**: a release that reaches Google Play no longer stops for want of its store release-notes file; the notes
  are made from the release's own changelog, and every release now carries that file.

### Fixed
- **Boolean**: a piece you insert into a Part (Append > Insert on the model, or a Part joined to another) where a
  cutter meets it no longer turns the whole result into a blocky voxel surface. The piece and the Part it overlaps are
  united exactly first, so the preview and Make Boolean Mesh stay exact and keep the Part's own resolution, with the
  preview on or off and the cutter shown or hidden. Only a Part that is open, or one single shell that folds through
  itself, still falls back to voxels, as before.
- **Boolean** result framing: with Preview on and one cutter selected, the other cutters now stay out of Frame (F) and
  the orbit's bounds too (selecting one cutter used to bring every cutter back, so a far one still pulled the view off
  the result). The selected cutter still counts; select the base and all of them are left out.
- A custom brush's tile on the shelf no longer turns into a picture. Use a brush for the first time while an image
  alpha is on (a photo or an "Alpha from viewport" capture) and the brush strokes with that alpha as before, but its
  tile now stays the clay ball instead of showing the picture. A brush's tile still shows an alpha you pick for that
  brush.
- **macOS with a drawing tablet plugged in:** the app and its start-up window no longer ignore mouse clicks for
  seconds after opening (until the tablet was unplugged and plugged back in). A click the tablet's driver tags as a
  tablet event now counts as a mouse click when no pen has come into range yet. Thanks @RutKTK (#275).
- **Smooth** is as strong on a very dense mesh as on a light one: one dab smooths about the same distance at 100,000
  and at 10 million triangles (it used to do less and less as the edges got shorter, so Intensity 100 barely moved a
  dense sculpt). Meshes the brush already smoothed well are unchanged.

## [0.16.6] - 2026-12-11

### Changed
- **Panel handles stay out of your way**: the handle of an open shelf or bar on either side is now a faint hairline on
  the edge of the model, and a folded shelf or Tool panel leaves the same hairline; move the pointer to that edge and
  a thin grabber (about 10 px, the panel's own colour a shade lighter, never your accent colour) fades in, and a click
  or a pull toward the middle of the model brings the panel back. The first time you fold a panel the grabber stays up
  for a moment to show where it is. No words are drawn on the model, and dragging a tray's edge no longer draws dashed
  snap lines across the window (it still snaps).

### Fixed
- **Boolean** cutters stay out of your way while you work on the base: with Preview on, the cutter Parts (Subtract,
  Intersect) are no longer drawn on top of the base when it is sculpted (the view used to switch to the raw Parts
  while a heavy base was being edited, so big grey slabs covered the result), and Frame and orbiting turn about the
  base's own bounds, not the cutters' (a cutter sticking out beyond the base pulled the view off it). Select a cutter,
  or turn Preview off, and they show again.
- **Duplicate Part** (the Parts panel, its row menu, **Duplicate folder**) is one undo step now: Ctrl+Z takes the copy
  (or every copy of a several-Part or folder duplicate, and the new folder) away and puts the active Part back,
  Ctrl+Shift+Z brings it back. Duplicate Part did not undo before.

## [0.16.5] - 2026-12-10

### Added
- **Dissolve** (Tool > Polygon, `poly_op op=dissolve`): the selected edges go and the faces on both sides become one;
  a whole selected edge loop merges the strip it ran through, and the points left with only two edges go with it, so a
  quad mesh stays quads. A merged face with more than four sides is cut into quads (and one triangle for an odd
  count). Open borders, UV seams, edges between a hidden and a shown face and edges that would leave a face with a
  hole are left alone and counted in the status line. One undo step; face groups, UVs, creases, paint and mask carry
  over.
- **Merge** and **Collapse** (Tool > Polygon, `poly_op op=merge` / `op=collapse`) for points, edges and faces: Merge
  welds all the selected points into one point at their centre, Collapse shrinks each connected group (every selected
  edge, every run of selected faces) to its own centre. Faces left with fewer than three corners go; a weld that would
  double an edge or pinch the model is refused with the reason. The merged point takes the average mask and paint.
- **Gizmo axes in Polygon mode**: with a selection, the Transform gizmo's axes follow the selection's average normal
  (Y along it) for points, edges and faces, so Move, Scale and Rotate work along an angled or curved surface. The
  **World** and **Surface** buttons in Tool > Transform > Pivot switch it (Surface is the default in Polygon mode;
  saved with the project). Alt+click on the model still places a surface frame as before.
- **Auto Face group** (Tool > Polygon, `poly_op auto_group=true`): one checkbox that gives the faces every Polygon
  operation makes (Extrude walls, Inset rim, Bevel faces, Span band) one new face group of their own, the same way for
  all of them; the per-operation Rim group and New face group boxes are then on. Off by default, saved in the
  preferences.
- **Collapse tabs**: each shelf (tool strip, left shelf, right rail, brush row) shows a finger-sized tab on its inner
  edge, on every platform and layout; a tap folds the shelf, and its pill on the canvas edge brings it back. The
  choice is kept on this device. On a phone or a tablet held upright the left and right shelves open over the model
  instead of pushing it aside, so it never jumps. A new install on a phone starts with the left shelf and right rail
  folded (held sideways: all four shelves) and shows "Tap to show the tools" once.
- **Menu size** (Preferences > Interface, the Aa chip, the search): a 70-130 % multiplier on the UI scale (a phone's
  top is 110 %), Compact / Normal / Large presets, a slider applied when it is let go and Reset; saved in the
  preferences (menuSize, written only when it is not 100 %). The tabs and pills of every shelf use the accent colour;
  the left shelf's pill carries a brush, the right rail's a hand and the tray's a panel, so they are told apart at a
  glance; no pill or tab covers the History strip's buttons.
- **Drag-resize snaps**: a tray's width (Compact 240 or Full 480 logical px), a bottom sheet's height (Compact 154 or
  Full, UiLayout sheetStep, written only when Compact) and the left shelf's width (default, middle or widest) snap on
  release; below Compact a tray or sheet folds. The grips are five dots, dashed lines mark the snap points while
  dragging.
- **Fold animation, edge swipe and the second hint**: a shelf, tray or sheet folding or opening eases over 0.16 s
  (UiPrefs reduceMotion off; a window resize or a drag is not animated); on a touch layout a finger landing within 14
  logical px of the window's side and sliding 24 px inward opens the side shelf folded there (a tap on the pill is
  unchanged); the first stroke on a phone with the tools folded shows "Swipe in from the edge to show the tools" for
  six seconds, once (UiLayout sculptHintSeen, written only when set; a person who folded or opened a shelf themselves
  never sees it).

### Changed
- **Boolean** on Parts the exact method can't run on (the voxel fallback): a Part that is damaged (a point at infinity
  or not a number) or far too big or too far away for a voxel grid now stops with "the voxel grid would be too big"
  instead of working with wrong cell counts.
- **Brush tiles**: the brush, stroke, alpha, material and mask-brush pickers' tiles are 56 px (48 px on a 360 px
  phone), down from 64, so a picker's six columns fit a 360 px phone with the sixth clear of the scrollbar. The bottom
  shelf's tile size (Preferences > Interface > Shelf tiles) is unchanged.
- **Touch layouts (Android tablets and phones)**: on a new install the right tray starts folded away; its edge is a
  handle (30 px wide on a tablet held sideways; on a phone or an upright tablet a pill with an arrow floats over the
  canvas edge, so no width is lost) that opens it, a palette asked for from the menu bar opens it, and the layout
  keeps the choice. A layout saved before keeps its tray as it was.
- **Tool sheet on an upright tablet or phone**: the bottom sheet that holds the right tray now puts its palettes in a
  centred block at most 420 px wide instead of stretching every button across the screen.
- **Command line**: `sculptforge --portable-selftest` also writes its report to the file named by the
  `SF_SELFTEST_OUT` environment variable, for scripts that cannot read the Windows program's output (it has no
  console).

### Fixed
- **Quick tour** on a phone: after the waiting bar's Next, **Show me** on the next stop opened the palette over the
  bar; the bar now stays on top, so Back to the tour is always in reach.
- **Boolean** Subtract and Intersect on Parts the exact method can't run on (the result is made with the voxel
  fallback): a Part that sticks out of the other's bounding box, for example cubes cut into the side of a shirt, took
  away only a thin skin around its edges instead of its whole volume; Subtract now removes what overlaps and Intersect
  keeps it.
- A Part drawn see-through with X-Ray no longer counts as the model: a left-drag (mouse or pen) that starts on it
  turns the view again instead of waiting for a stroke, and a rotation that starts on it never moves the orbit pivot
  onto it (the pivot stays on the active Part seen through it). With Lock camera on (Shift+L), a rotation that starts
  over any Part that isn't the active one counts as the background too, so a reference model can stay visible without
  shifting the pivot. Requested by arkfromgd, _wacom and Fenix.
- **Voxel Remesh** of a Part made by merging Parts whose shells overlap (a shoulder pushed into a chest, a duplicate
  nudged a little, then Merge down) leaves far fewer pits, pepper-like specks and holes along the crossings: the union
  of the overlapping volumes is the solid, so the result is one closed surface, with or without Keep Face Groups, at
  any Resolution (a faint ripple of under a voxel can remain where two surfaces cross at a shallow angle).

## [0.16.4] - 2026-12-09

### Added
- **Duplicate several Parts or a folder** (Tool > Parts): Ctrl+click Parts in the list (or right-click a Part >
  **Duplicate together**, for touch and pen), then **Duplicate** or Ctrl+Shift+D copies them all, each right under its
  source. Right-click a folder > **Duplicate folder** copies its Parts into a new folder named after it, in the same
  order. Scripts: `part_duplicate indices=1,3` and `part_duplicate folder=Eyes`. <!-- queue: 1580112955503284366 -->
  <!-- queue: 1580114443675639828 --> <!-- queue: 1580286930598232155 --> <!-- queue: 1580312251964072097 -->
- **Gizmo: Ctrl+drag a handle to duplicate** (Tool > Gizmo): the unmasked part (everything, when nothing is masked) is
  copied inside the same Part as a loose shell in a new face group; the original stays put and masked, the copy stays
  active and follows the drag. A click that moves nothing makes no copy. **Duplicate on drag** in the Gizmo panel does
  the same for every drag, for touch and pen. Not for Parts with subdivision levels, paint layers, Tubes, Forge
  Spheres or a rig. Script: `duplicate_unmasked`.
- **Ctrl+W again re-rolls the colour** (Tool > Face Groups): with nothing masked and nothing else done since, Ctrl+W
  gives the group it just made another colour, one undo step each press; the old meaning (everything visible into one
  group) is unchanged otherwise. Script: `facegroup_reroll group=N`.
- **Grow / Shrink by groups** (Tool > Visibility): with part of the model hidden (for example one group isolated),
  **Grow by groups** shows every whole face group that touches the shown part, one ring a press; **Shrink by groups**
  hides the shown groups that touch the hidden part, taking back what Grow added (refused when it would hide
  everything). One undo step each. Scripts: `facegroup_grow_visible`, `facegroup_shrink_visible`.

### Changed
- **Android**: the app gives its freed memory back to the system when it goes to the background and when Android asks
  apps to trim, so a big sculpt that was undone, closed or replaced no longer keeps its memory while you are in
  another app.

### Fixed
- **Select Lasso and Select Rectangle** (Tool > Visibility) judged each triangle on its own, so their border could cut
  a quad along its diagonal; a quad is now kept or hidden as a whole, by the centre of its four corners, as Face
  groups > From mask takes it.
- **Move** with X symmetry and **Front faces only** (also with Auto-masking Back faces at a high Curve, 4.00) no
  longer freezes the app and fills the memory. Where the brush and its mirror reached the same surface that faced away
  from you, the weights were so small that the mirror rule's arithmetic ended in NaN, and the next grab never finished
  (requested by _wacom on Discord).
- **Scan to splat** on Windows: the downloaded COLMAP no longer stops with "no Qt platform plugin could be
  initialized". Finding the camera positions now falls back to the processor at once when COLMAP can't use the
  graphics card, runs COLMAP with its own plugin folder, and a failure that comes from COLMAP's graphics support is
  named as that instead of "too few overlapping views", with the last lines of its log.

## [0.16.3] - 2026-12-09

### Added
- **Insert in the brush picker and the Brush palette**: an **Insert** group with each shape (Sphere, Cube, Cylinder,
  Cone, Torus, Capsule, Pipe, Quad Sphere), **Insert set...** (right-click for a folder) and every built-in set. A
  tile starts Insert on the model, as under Tool > Parts > Append > Insert on the model; any brush picked afterwards
  stops it. Typing `kitbash` in the picker, or `insert` or `kitbash` in the Brush palette's filter, finds the tiles
  (in the picker `insert` still picks Inflate: I N are its classic keys).
- **Three built-in insert sets**, all designed for SculptForge (no outside meshes): **Eyes** (round, slit, lidded,
  stalk, bulging and compound eyes), **Ears and fins** (pointed, round, cat and bat ears, a frill and a dorsal fin)
  and **Hard-surface bits** (hex bolt, rivet, gear, pipe elbow, vent and piston). Each piece is a clean, closed mesh
  of nearly all quads.
- **A note when Symmetry is on and the active Part sits off the mirror plane** (a Part appended beside the model,
  say): a few seconds over the view, once per Part, with a **Center on origin** button. **Edit > Preferences > Hints**
  turns it off.
- **Where people come from** on the unlisted stats page (`tools/where-stats.py` keeps `website/stats/where.json`):
  site visits by country, referrer domain and campaign tag, download clicks by platform, and the app's daily update
  checks by country. Aggregate counts only, no IPs or personal data.
- **Still Render** (Render > Materials > Still Render; the Render Bench). Frames of the scene are added up in linear
  light, each moved by a sub-pixel jitter (clean anti-aliasing) and, with Depth of field, to another point of the lens
  round the model's centre. Soft shadows come from the active environment: each frame takes 1 to 8 directions sampled
  in proportion to the light they bring (a window or a sun is sampled often, a dim floor seldom) and compares the
  frame's depth with a shadow map from each; with Lit Sphere shading the key light is sampled over a small cone
  instead. **Match view brightness** (on) lifts the picture by the light the shadows took on average, measured on the
  first frame, so a still is not a dimmed view; the brightest highlights keep most of their punch where the light
  reaches. Size and shape follow Save Render's choices. A progress window shows the running image with Stop, **Save
  PNG** and **Save EXR** (linear light, half floats); **Turntable...** renders up to 360 stills at a lower sample
  count (and without depth of field) into a folder. On demand only. It uses OpenGL 3.3 / OpenGL ES 3.2 like the view,
  on every platform; a phone or tablet stops at 64 samples and 2 lights a frame. Commands `still_render`,
  `still_render_stop`, `still_render_save`; headless `--render out.png --still-samples N` (`out.exr` for an EXR,
  `--still-lights`, `--still-dof`).
- **Apply Displacement Map** (Tool > Reshape, `displace_map`): the active Part moves along its normals by (texel -
  midlevel) x strength from a height map sampled through its UVs, as one undo step. 8- and 16-bit PNG, half and float
  EXR, and TIFF (uncompressed, LZW, Deflate or PackBits; strips or tiles; 8, 16 and 32 bit; BigTIFF); UDIM sets with
  one map per tile (`<UDIM>` or a tile number in the name); the mask holds and hidden faces stay; a vertex on a UV
  seam takes the mean of its corners. A mesh with too few triangles for the map is warned about with the number it
  needs, and a Subdivide first button.
- **16K and 32K images**: maps are read at their own bit depth in tiles with no full float copy (16K, 16-bit: 512 MB),
  and one that doesn't fit the free memory is refused with the size it needs. Sculpt > Alpha > Load image now takes
  images up to 32768 px a side (they were scaled to 2048): the brush samples the full image while the picker and the
  GPU use a smaller copy. TIFF alphas load too.

### Changed
- Repo tooling only: an iPad TestFlight run waiting for approval no longer holds up other iPad CI runs. No app change.
- **After a crash**, the next start opens a calm **Welcome back** card instead of a plain question: what happened in
  plain words, which project was saved (its name, when and a small picture of it), a big **Restore my work** and a
  quiet **Start fresh** that keeps the autosave until you next save or quit. **Details** shows the version, graphics
  card, memory and the last thing SculptForge did; **Show log folder**, **Copy log**, **Report it** and **Ask on
  Discord** sit beside it. Nothing is sent anywhere. On a phone or an upright tablet the card fills the screen inside
  its safe area with buttons a finger tall, and Reduce motion turns its fade off. A crash now leaves a short summary
  in the log: what stopped SculptForge, the last thing it did, your graphics card and driver, and the memory in use.
- **Founding Members** are now our first 100 yearly members (the first 25 joined before this rule and keep theirs).
  The membership card and Help > About say so, in every language; Monthly stays a full membership with every perk.
- **Quick tour** (**Help > Quick tour** and the guide's Quick tour chapter): refreshed for what shipped since 0.12 and
  now twelve stops, with new pictures. The last stop says what the guide already did: members get each release about
  two weeks early, starting with SculptForge 2027. **Show me** on a Tool section a Bench had hidden shows the section
  again on that Bench.
- A note in `changes/` that tells users something now carries `tour: <slide id>` or `tour: none (reason)`;
  `tools/release/check_tour.py` (test `tour_check`, and every release's preflight) refuses one without it, so a
  feature cannot ship without the tour being asked.
- Repo tooling and the unlisted maintainer stats page only: the hourly download-stats run also keeps SourceForge's
  daily downloads, countries and operating systems, and the stats page shows them next to the GitHub numbers. No app
  change.
- **Quick tour** and the welcome's Quick tour button have a new look: the picture is larger with a glowing ring on the
  panel each stop is about and the rest softly dimmed, a bigger title, progress dots, round buttons (Show me is the
  one filled button) and a short fade between stops (instant with Reduce motion). On a phone the buttons are a finger
  tall in one full-width row.
- The crash note's memory line is now read with plain file reads only while SculptForge is crashing (the page size is
  looked up once at start).
- The membership card and its small member card now say "nothing in the desktop app is ever paywalled" and "every
  desktop release stays free", in every language: the promise covers the desktop app.
- The studio guide and the Support page no longer say "there are no exclusive or secret features"; they say what stays
  private (a studio's assets, settings and network).
- The Studios page FAQ now says features a studio asks for stay in its private build, general improvements may later
  reach everyone, anything specific to the studio stays private, and we never name a studio or its requests publicly
  without its written OK. The line "no exclusive or secret features" is gone.

### Fixed
- Alt (subtract) now flips a running stroke at once: press Alt in the middle of a stroke and the brush cuts a groove
  instead of raising a bump, let go and it adds again, with a mouse or a pen. With Lock camera on, an Alt drag that
  starts beside the model waits for the surface instead of panning. A left-drag that begins over another visible Part,
  or just off the active one, no longer turns or pans the view: the stroke waits and sculpts once it reaches the
  active Part.
- **First-start pop-ups** no longer pile on top of each other (the welcome covered the "Tuned for your machine" card,
  the big mesh tip sat over the quick tour offer on a phone held sideways). They come one after another (welcome,
  language, quick tour offer, tier card, new look, big mesh tip, then the membership cards), each a beat after the one
  before it is closed, inside the safe area and clear of the middle of the view. The quick tour note's "No thanks" is
  reachable on a phone held upright (it ran off the right edge). On touch screens the "Tuned for your machine" card
  keeps its "Turned on" list for Preferences > Performance on touch screens, their text is about a quarter larger on
  tablets, their width is at least 60 % of the screen's short side, every button is at least 44 pt, and on a tablet
  held upright the welcome, the membership card, What's New and the appeal card are a centred sheet (they were a 12 px
  strip). The membership card's price lines wrap instead of running off the edge on a phone.
- The release page says which fixed-name downloads (`sculptforge_maya.zip`, `SculptForge-macos.dmg` and the rest) are
  the same file as the versioned one, so it is clear which is latest. Fixes #265.
- **Surface distance** (Move, Elastic Grab): pulling a lip no longer stretches a pinched seam along its rim. The turn
  onto the wall behind a lip is now charged along the wall, not where the turn rises, so the weights come down over
  the wall's length instead of in the few edges of the rim; at the worst an edge grows under 5 times at any brush size
  (6 to 21 times at a half-radius drag before, growing with the brush). The wall below a fifth of the brush radius,
  the other lip and the grabbed point behave as before; spheres and curves no tighter than the brush measure as
  before. Requested by _wacom.
- A damaged EXR file could crash the app when opened as a brush alpha, a Lit Sphere image, a Vector Displacement or a
  render still. These files are now refused with a message, and two small memory leaks on unreadable EXR files are
  gone.
- **Repeat along curve with Symmetry X**: the copies were laid on one curve only and the mirror curve kept the bare
  tube; now both sides carry the copies (the mirror side is the exact mirror image), live while you edit the curve, on
  undo and when you switch Symmetry X off, and a curve on the plane still gets one row.
- **Turn / Twist along** tooltips and guide: Turn is per copy and Twist along is the total over the curve; a positive
  number turns clockwise looking along the curve, a negative one the other way (the turning itself was right; it is
  now covered by a test).

## [0.16.2] - 2026-12-08

### Added
- **Insert preview** (Parts > Append > Insert on the model > Show a preview): with a shape, a copy of a Part, a file
  or a set item chosen, a translucent ghost of it follows the pointer over the surface, standing along the surface
  normal like the real drop. Press and drag and it grows and turns with the drag, mirrored copies included when
  Symmetry is on. It is only drawn: nothing is inserted until you let go, and Esc drops the drag and leaves the model
  untouched. On by default; untick Show a preview to turn it off (saved in the preferences). Requested by _wacom.
- **Portrait on the iPad** (all four orientations; the window follows the turn without losing the model, the view, the
  undo history or an open tray, and a stroke in flight ends as a lift would). On an upright window narrower than 1280
  logical px (an iPad, a tablet or a phone held upright) an open tray is a **sheet along the bottom**, full width,
  with a handle strip to tap closed; the 3D view keeps at least 55 % of the height. The iPad's home indicator band
  stays clear of the controls.
- **Phones held upright get the bottom sheet too**: a tray opens along the bottom on a phone-sized window (an Android
  phone, or any window 390 px wide and up), and the 3D view keeps more than half of the height.
- **SourceForge Rising Star project**: SourceForge named SculptForge a Rising Star project. **Help > About
  SculptForge** shows SourceForge's badge and the words "SourceForge Rising Star project" under the License row; a
  click opens the project's page on SourceForge. The line stays in About (the badge is also on the website).
- **SpaceMouse probe for macOS** (`SculptForge --hid-probe [vid:pid]`; reported by @fenixpoints): for ten seconds it
  listens to a SpaceMouse's raw input reports (shared, read only: the device is never taken from its driver and
  nothing is sent to it) beside what the system's joystick interface says about the same device, and prints a short
  text to paste into a report: the devices macOS lists, whether they could be listened to, how many reports of each
  kind arrived, the first few in full with the six axes and buttons read from them. It tells a SpaceMouse that macOS
  hides while its driver runs from one SculptForge reads wrongly. Other systems say it is not available. Guide:
  Navigation > SpaceMouse.
- **16K textures (opt-in).** The Texture Image size and the Bake size now go up to **16K** (texture_create size=16k,
  bake size=16k, uv_auto resolution up to 16384). It is offered where the graphics card allows 16384 texels, the video
  memory budget is about 6 GB or more and the free memory covers the texture's copies (Base + layers + the undo copy:
  1 GiB each at 16K); otherwise the size is greyed with the reason ("16K textures need about 6 GB of video memory
  ..."). With 16K chosen the panel says what it is for: "16K is for detail: small and medium brushes stay smooth, big
  brushes slow down". Nothing changes for projects at 8K and below. **Big files stream**: a PNG import is decoded row
  by row into the texture, the PNG export writes row by row with a progress bar and Cancel, bakes write their maps
  (PNG, 16-bit PNG, float EXR) row by row, and project files encode and decode a texture layer without a second
  whole-image copy. While you paint on a texture of 8K or more the mipmaps are left until the stroke ends (so a stroke
  costs the same as on a small texture); the view shows the newest paint at once (it filters without mipmaps
  meanwhile) and settles when you lift the pen.

### Changed
- Repo tooling only: the CI apt fallback now switches the runner images' mirror list (deb822 mirror+file sources),
  cuts each attempt to 4 minutes and shows the failed apt output. No app change.
- Repo tooling only: a push to main no longer cancels a running iPad TestFlight dispatch (two dispatches queue), and
  the workflow check enforces it. No app change.
- Repo tooling only: the iPad simulator's test run no longer fails on wall-clock ratios, and T0 checks that every
  timing assert in the tests honours it. No app change.
- Repo tooling only: Play release notes, the Play upload check and the first-release steps. No app change.
- Repo tooling only: the iPad TestFlight step no longer fails when Apple adds a build to the Core team group by
  itself. No app change.
- The membership screen and gate of the store builds now also run on the App Store's subscription (StoreKit 2), next
  to Google Play's: the same rules (free trial, cancel ends access at the end of the paid period, refund ends it at
  the next check, 14 days offline), who counts as a member decided in one unit-tested function. Restore, Manage
  Subscription and the subscription terms are on the screen. The App Store build also takes the member code from the
  welcome mail (the same sign-in as Android's, Keychain and a Secure Enclave device key). Desktop and Android builds
  are unchanged.
- Repo tooling only: the 2K, 8K and 16K texture frame-time benches carry the ui label, so the package and nightly runs
  skip them (they need a window). No app change.

### Fixed
- The Benches are easy to find in the Classic layout: the Render palette lists every Bench with Bench tabs, New, Reset
  and Save, and the Bench note in the title strip opens the list and can show the tabs. Reported by fxrtst.
- **iPad: the app draws nothing while its window is minimised.** The first swipe up (the card shrinks to the app
  switcher) now stops drawing and saves the sculpt at once, like going to the background; the app draws again when you
  come back. After that save, the next start brings the sculpt back without asking "SculptForge did not close
  normally" (iPadOS ends apps without a clean quit); after a real crash the question stays.
- **macOS: Ctrl+click works again.** Ctrl+click on the mask tile now opens the Mask Pen / Lasso / Rectangle / Circle
  picker, and Ctrl+drag draws the mask rectangle instead of zooming the view. The app was turning a Ctrl+left click
  into a right click on a Mac. Cmd+click did and still does the same as Ctrl; a real right click and the trackpad's
  two-finger click are unchanged. Reported by Fenix.
- **Ctrl brush picker**: the Mask brushes flyout (Ctrl+click the Brush tile, or Ctrl+B) no longer cuts off the fifth
  tile, **Polyline Mask**. The flyout now sizes itself from its tiles and wraps to a second row in a narrow window,
  and the tile names wrap onto two lines so **Lasso Mask**, **Rectangle Mask** and **Circle Mask** read in full.
  Reported by ionselat.
- **Move with symmetry** pulls the surface under the brush by exactly the drag. With a symmetry on and a brush wide
  enough to reach its mirror (or a radial copy), each copy's pull was added to the other's, so the point under the
  brush followed the drag by up to double on the symmetry plane (and by 0.8 to 1.3 times off it). Where the copies
  overlap each now takes its share, the mirrored side still moves as the original does, and Live Move's preview does
  the same. Strokes without symmetry, or whose mirror is out of reach, are unchanged. Present since at least 0.10.6.
  Reported by _wacom.
- On a phone-sized touch window (390 x 844, 360 x 780, or a phone held sideways) the membership card, What's New and
  the launch card were laid out for a wider window: their X and buttons ran off the screen, and the small cards at the
  bottom were a narrow strip with "Not now" out of reach. They are now a single scrolling column with the buttons
  pinned along the bottom, all inside the window and at least 44 px. The close X on touch screens is drawn bigger (24
  px across at 150 %); mouse layouts are unchanged.
- On a phone, the look tiles in the welcome window shrink a long name to fit instead of cutting it off, and a tooltip
  or brush ring no longer stays on screen where a finger lifted.
- On a phone-sized touch window (390 x 844, 360 x 780, or held sideways) the welcome window shrank its text to about a
  third of the touch size (about 7 px) to fit a desktop layout; its rows now wrap, its buttons are at least 44 px and
  the text keeps the touch UI scale. The footer's Close lines up with its neighbours on tablets, and "Not now" on the
  small membership cards has an outline on a phone.
- **Surface distance** (Move, Elastic Grab): a grab on the outer lip no longer pulls the recessed wall behind it. The
  surface's turn away from the grabbed point now counts as distance, so the falloff stops at a lip's rim or a tight
  fold (spheres and curves no tighter than the brush measure as before). The press starts from the triangle under the
  cursor, not the nearest point, so where two lips touch the grab takes the lip you pressed on from any angle. Move's
  grabbed point follows the drag in full with a big brush near the silhouette (Front faces only) and with X symmetry
  (the mirror's brush reaching over the point no longer adds its mirrored move). Elastic Grab's Front faces only is
  taken once at the press. Nothing changes with Surface distance off. Requested by _wacom.
- On a touch screen (iPad, Android) the close X of the welcome window and of the first-run cards was too small to hit
  with a finger (the welcome window's own X took only the middle of an icon-sized square). Every dismiss control now
  has at least a 44 px hit area on touch layouts; mouse layouts are unchanged.

## [0.16.1] - 2026-12-07

### Added
- **Arrows outside** (Transform > Gizmo, shown in All mode): the Transform gizmo's move arrows can stand outside the
  rings at each axis end instead of inside them. Off by default, so the gizmo looks as before; saved in the
  preferences. What you grab follows what is drawn, in perspective and in the Front / Side / Top views. Requested by
  Fenix.
- **Symmetry follows bind pose** (Parts list > Skeleton; requested by Hameron): on a Part with a skeleton that is
  posed, X, Y, Z and Local symmetry (and Radial) work in the bind pose the mesh was modelled in. Each dab goes back
  through the skin to the bind pose, is mirrored there, and goes forward through the skin of the matching place, so
  sculpting one arm mirrors onto the other in any pose, and the chest of a leaning figure mirrors to the matching
  place; brush directions and stamps turn with the bones. The cursor's mirror dots show where the copy lands. Unrigged
  Parts, the bind pose itself and a dab the bind pose can't follow (nothing within reach, fingers touching) mirror
  exactly as before; unticking the checkbox restores the world-plane mirror.

### Changed
- Test fixes only (Mac updater replace-flow test, member sign-in service test); the app is unchanged. The disk-image
  setup of the Mac updater test retries and prints the tool's own output on a failure, and an APK-link test no longer
  fails 1 run in 16 by chance.
- Test selection (tools/test/affected.py): a missing site-readers module prints a warning on stderr instead of
  silently mapping a website/ change to its own area only. Nothing a user sees changes.
- Test selection (tools/test/impacted.py): a changed website/ file now runs every test whose source names it
  (tests/*.cpp, tests/ui/*.sfui, the scripts a test runs), including a path built at run time from a header's URL, and
  the unit cases of those tests' areas (a site-area change used to run only the site cases), plus the public-email
  check. Nothing a user sees changes.

### Fixed
- SpaceMouse (#110, thanks @fenixpoints): the device report called a SpaceMouse "in use" when SculptForge had only
  opened it, even while 3Dconnexion's driver held its input and no motion arrived. It now says "opened by
  SculptForge", and on macOS and Windows Preferences and the guide (Navigation > SpaceMouse) say what to do when the
  cap stays still. Reading the cap alongside the driver is not possible yet.
- **Alpha picker**: an image loaded with **Load image...** stays in the list after you pick another alpha (it used to
  disappear, and only came back when you loaded the file again). Loaded images are kept in your settings, so they are
  there after a restart too, until you remove one with right-click > **Remove from list** (the image file itself is
  not touched). Reported by _wacom.
- A Part with a skeleton lost it on **Subdivide** and could not be posed at another subdivision level (the skeleton
  waited until you were back on the original mesh). The skin weights now follow Subdivide, Add Level, Lower Level and
  Higher Level (each new point blends the weights of the points it comes from), and Undo and Redo bring back the skin
  that fits.
- **Export timelapse** frames the whole model in every frame. The turntable used the live view's camera and the
  model's bounds at the one step you were on, so a history where the model moves or grows (a Part moved part-way, a
  big sculpt) came out as empty frames or a close-up of a flat patch. It is now fitted to the bounds of the whole
  history, one distance and one centre for the whole video, whatever the live view (zoom, orthographic, roll, pan).
  Reported by Fenix.
- In-app update: the new version no longer hands over to the old one that is still closing, so Restart to update works
  again (reported on Linux).

### Security
- The plugin sandbox engine is updated with upstream's security fixes (#262).

## [0.16.0] - 2026-12-07

### Added
- **Open from ArtCraft / Send to ArtCraft** (File > ArtCraft): a models folder (kept in `artcraft.json`, never read
  before the user picks it; the dialog starts at `~/Artcraft/downloads` as a suggestion only) is listed for `.glb`,
  `.gltf` and `.obj`, one folder level deep, newest first, at most 200 files; links and files over 200 MB (256 MB OBJ)
  are refused. A picked file is read once, checked (a well-formed GLB, no external file references in a GLB or glTF, a
  text OBJ) and imported from a private copy, so it cannot change between check and import. Clean up: Fix mesh
  problems, Remesh to an even surface (Voxel Remesh 200), optional Quad Remesh, centre on the origin, scale to a new
  sphere's size, drop to the floor. A licence reminder shows after each import. Send writes a GLB (UVs made first for
  a Part with none up to 300,000 triangles) into a send folder, never over an earlier file, and shows the folder.
  Guide: Working with ArtCraft.
- **Benches** (View > Bench tabs): a layout per stage of a job (Sculpt, Paint, Pose, Topology, Render), each with its
  own trays, shelves and short list of Tool sections, switched from tabs under the menu bar or Ctrl+1..5. Switching
  never touches the model, brush, mask, camera or Undo. Make your own (a copy, or one with every tool), rename, reset
  (with Undo last reset), hide a section on a Bench (right-click its header), and share one as a .sfbench file. Phones
  and short windows get one Bench button in the menu bar. New installs start on Sculpt with a short Tool list;
  existing layouts stay exactly as they are until the tabs are turned on. Nothing is removed: the Mesh menu and F3
  keep every section.
- **Android: member sign-in**: members who joined on the website sign in on Android with the member code from their
  welcome mail (Help > Membership). The app checks the membership with SculptForge's sign-in service and keeps a
  signed pass that lasts up to two weeks, so a phone or tablet offline for a while keeps working; a cancelled
  membership stays on until the end of the period paid for. One membership works on 3 devices; on a 4th, the app lists
  them so you can sign one out. Your own files always open, save and export. The Android build for members is
  downloaded from the members' page of the website with the same code; there is still no public `.apk`. Design:
  `docs/design/member-signin.md`.
- **Eyedropper** button under Fill (left shelf and Paint menu, #258, thanks @kcwalker-sudo): it arms the colour pick,
  and the next tap, pen touch or click on the model takes the colour there as the paint colour, then the button lets
  go and the brush is as before. Needs no hover or key, so it works on Android and iPad; the C key still picks over
  the model with a mouse. Esc cancels it, and a tap beside the model keeps it armed.
- **Drag Parts to reorder** (Tool > Parts): drag a row between two others and it lands there (a line shows where, and
  the tooltip says what the drop will do), above or below, across folder edges (between a folder's Parts it joins the
  folder, between Parts outside folders it leaves it); a drop on a folder's header still puts it inside. One undo
  step. On a touch screen or with the pen, hold the row for half a second, then drag. Requested by fxrtst.
- **Pose with a skeleton** (Parts list > Skeleton; requested by Hameron): USD import reads UsdSkel skeletons (joints,
  bind and rest transforms) and skin bindings (`skel:skeleton`, `primvars:skel:jointIndices` / `jointWeights` with
  their `elementSize`, `skel:joints`, `geomBindTransform`); damaged rigs are skipped with a warning and the mesh still
  opens. A Part with a skeleton shows its joints; **Pose joints** picks a joint with a click and turns it with the
  gizmo (linear blend skinning, up to four weights per point, only the branch's points move), X symmetry mirrors by
  joint name, every Part bound to the same skeleton follows as one undo step. **Reset pose** (exactly the bind pose),
  **Rest pose**, **Save pose...** / **Load pose...** (JSON presets), **Apply as Part** (the posed mesh as a new Part),
  **Remove skeleton**; the pose is saved in the project. Scripts and AI tools: `skeleton_info`, `skeleton_pose`,
  `skeleton_reset`, `skeleton_rest`, `skeleton_apply`, `skeleton_remove`, `skeleton_pose_save`, `skeleton_pose_load`.
  Exporting skeletons and weights (USD, glTF, FBX skins) comes in a later release.
- **Surface distance** (Sculpt > Brush, off at first): Move and Elastic Grab measure the falloff along the surface
  from the point you grab instead of through space. A grab on the lower lip no longer carries the upper lip that lies
  inside the brush circle (or the other side of a fold), on one connected mesh where Connected only cannot tell them
  apart. The reach is fixed when you press, so a long drag keeps to the patch it took hold of. Saved with the
  preferences, the project and brush files. Requested by _wacom.
- **Polyline Mask** (Tool > Masking, the Ctrl brush picker, the stroke popup): Ctrl+click points, click the first
  point or press Enter to close the polygon and mask inside it (Ctrl+Alt unmasks), with the symmetry, Mask Strength,
  Front faces only and Visible surface only a Lasso Mask uses. It shares the Cut Polyline's clicks and overlay;
  Backspace now takes back the last point of a Cut Polyline too.

### Changed
- UI test harness (src/app/UiTest.cpp, tests/ui/clear_status.sfui): a `clear_status` step empties the top bar's
  message, so store and guide screenshots show no cut-off status text. Nothing a user sees changes.
- **Android: Google Play only**: the site, the README and the guide now say Android is coming to Google Play for
  members (7-day free trial, then Member at $5 a month or $48 a year), with no `.apk` download and no link until the
  Play listing is public. The release script publishes no `.apk` (the switch `SF_APK_PUBLISH=1` brings it back for the
  members' release only); the build and signing jobs are unchanged. Windows, macOS and Linux are unchanged and free
  for everyone.
- Test selection (tools/test/impacted.py): a changed website/ file now runs every test whose source names it
  (tests/*.cpp, tests/ui/*.sfui, the scripts a test runs), including a path built at run time from a header's URL,
  plus the public-email check. Nothing a user sees changes.

### Removed
- **Public Android `.apk` downloads and the F-Droid plan**: the `.apk` files are no longer on the releases, and the
  F-Droid metadata (`packaging/fdroid`) is gone with no F-Droid submission planned, because an F-Droid build is made
  from the public source and would ship without the membership gate. The reproducible-build check stays.

### Fixed
- **Append > Cone** no longer shows a dark, flipped-looking patch at the tip: half of the triangles around the tip
  were facing inward, so the tip's shading pointed sideways. They now face out like the rest of the side, with Quad
  caps on or off and at any segment or ring count (#259). Reported by @B15CU14.
- **Elastic Grab** reached well past the brush circle (a pull still moved the surface 1.5 radii out and left 8% of the
  drag at the circle's edge): it now ends at the circle, like Move, with the same inner shape and the Squash bulge
  kept inside it. Reported by _wacom.

### Security
- **Member sign-in service** (`services/member-worker`): signed answers (Ed25519), passes bound to the device (a key
  kept in the Android Keystore signs each check), no passwords or accounts, the code never stored on the service (only
  its hash), no request logs, rate limits keyed by a daily-salted hash of the address. The app sends only the code, a
  hash of a random install id and its version, over HTTPS with the system's certificate authorities, and nothing else.
- **Member sign-in (Android)**: a signed refusal ends a pass only when it carries that member's own opaque id (the
  service adds it once the device has proved its key); a refusal for an unknown code applies only while no pass is
  held, so an answer replayed on the network can no longer lock a member out. The sign-in and enrol public keys are
  set.

## [0.15.9] - 2026-12-06

### Added
- **Android**: the Google Play build also produces a native debug symbols zip (so Play can read crash reports), and
  the store changelog never contains angle brackets (Play refuses them).
- **Forge Notes** (File > Export Forge Notes..., File > Import Forge Notes...): a self-contained `notes.html` (WebGL,
  no libraries, works offline from a folder, an email attachment or any web host; its Content Security Policy runs
  only its own code and allows no connections) with the decimated preview model, turntable stills, the artist's title,
  name, logo and notes, and an optional earlier version for a before / after wipe. The reviewer draws pen lines on the
  surface (pen pressure, smoothing and taper), arrows, circles, text callouts and pins with comment threads, saves
  camera views, measures, and downloads `forge-notes.json`. Importing it shows the markup as an overlay with a Forge
  Notes panel (views, pins with threads and Resolved saved back to the file, markup list) and Play notes (arrow keys
  step). Script and AI tool: `export_forge_notes`. See the guide's Forge Notes chapter.

### Changed
- Nothing a user sees: the UI-test runner gets two steps (remember_min, remember_max) and three Windows CI timing
  flakes (the Geometry rollout frame bound, the Auto-masking idle wait) are fixed in the tests.

### Fixed
- **Gizmo All mode** in the orthographic Front / Side / Top views: the axis pointing at the viewer lost its move arrow
  and scale ball, and the two edge-on rings could not be picked at all (also in scenes with Boolean preview Parts).
  The axis at the viewer now has its arrow and ball on a screen diagonal (drag along it to move or scale along the
  view); an edge-on ring has a grab dot at each end of its line, and dragging a dot along its line turns about it. The
  Rotate tool's edge-on rings turn the same way in an exact axis view, and Move and Scale keep the arrow (and ball) of
  the axis at the viewer the same way.
- USD import: a damaged file with an impossible face count is now rejected safely.
- **UV seams** marked in the UV Editor are kept by **Make Symmetric** and **Mirror** (they vanished, or landed on the
  wrong edges). Seams on the kept side stay, the other side gets their mirror image, and a seam on the centre line
  stays. Edge creases and pinned corners ride along too. Reported by tpqz.draw.

## [0.15.8] - 2026-12-06

### Added
- **Android**: Google Play releases are built from the release tag, signed with the upload key and put on Play by an
  approved workflow, so no one signs or uploads by hand.
- **Android**: the store listing now has its feature graphic and the changelog for version code 15006
  (`fastlane/metadata/android/en-US/`).
- **Tube**: Cut with tube (also `tube_cut`) makes a Tube Part a Boolean Subtract cutter of the Part it lies on, so the
  cut follows every edit of the tube; the tube stays editable (Result > Subtract still cuts once, as before).
- **Panel strips** (Tool > Parts > Extract, under Solidify; `panel_strips` for scripts, Python and MCP): a region of
  the surface, a face group, the masked area or the strip of faces the mask's edge runs through, is cut along its
  border with a gap (a groove of quads), the panel inside it is pushed out of the surface or sunk into it by a depth
  with walls round it, and its visible edge is bevelled (the top of the wall out, the foot of it when sunk in) with a
  chosen number of segments; **Edge Smooth** turns the staircase edge a mask leaves on a triangle mesh into a smooth
  outline. The edge flow follows the border, the result is watertight when the Part is, and face groups, UVs, vertex
  paint and the mask stay on their faces. In place (one undo step) or as a closed solid, a new Part (**As new Part**;
  the Part is left as it is). The view shows the panel live while a slider is held: only the region's own faces are
  rebuilt (on a worker), so the drag costs what the panel costs, not what the Part does. A gap or a bevel too big for
  the region or the wall is held back and the status line says so. Sizes are fractions of the Part's largest side.
- **SculptForge on Google Play is for members**: the Play build (`scripts/android-build.sh --play`) sells the Member
  subscription inside the app through Google Play Billing, with a 7-day free trial. A first screen explains the trial,
  the price after it and how to cancel in Google Play; it sells the monthly and yearly plans at Play's prices,
  restores purchases, and keeps your own files at hand (Open, Save As, Export). Sculpting starts the moment the trial
  or subscription is on, and a membership that ends closes the app again only at the next start or return to the
  front, never mid-session, with "Your membership has ended" and the plans to subscribe again. Each purchase is
  checked on the device before it counts; a membership is remembered for two weeks when Play can't be reached. Help >
  Membership, the top bar's heart and Preferences > Membership show it. The Play build still has no internet
  permission and never shows or names the website's membership. F-Droid and the desktop builds have no billing code;
  nothing changes there.

### Changed
- **Android**: the Google Play listing text now says free to download with a 7-day trial, then Member, and keeps open
  source as a plain fact.

### Fixed
- **Boolean keeps quads**: the result of a Boolean (Make Boolean Mesh, Boolean of two Parts, with or without a Blend)
  kept its quads only by luck of the triangle order, so a model sent to Blender or saved as OBJ, FBX or USD came out
  with scattered triangles among the quads. Every quad of a Part that the cut doesn't touch is now one quad in the
  result (Fixes #256, reported by @infinder).
- **glTF / GLB import**: the material's base colour was ignored. A PNG or JPEG `baseColorTexture` (embedded in the
  file, a `data:` image, or a file beside the `.gltf`) is now the Part's colour texture on its UVs, `baseColorFactor`
  multiplies it (or becomes the vertex colour when there is no image), and a model saved from SculptForge as GLB comes
  back with its texture. Images are read only from the model's folder, never the network; a damaged, unsupported or
  oversized image (8192 pixels on a side, 64 million pixels in all) is skipped and the model still opens.
- **AI scene replace note fits the status line**: after an AI tool replaced your scene, the status line "Previous
  scene kept: File > Recover AI-replaced scene" was cut off ("Previous scene ke..."); it now reads "Previous scene
  kept (File menu)" in every language, and a short status message (up to about 40 characters) gets the room it needs
  by dropping the least important status chip first. The File menu item keeps its name.
- | **Auto UV keeps quads whole**: an island border could run along the diagonal of a quad, so after Auto UV some
  quads (about 1 in 200 on a sphere) were written as two triangles by OBJ, FBX and the Blender link, and showed as
  faint diagonal streaks in the wireframe. Both halves of every quad now stay in one island, so every quad keeps one
  UV per corner and exports as a quad; the island count and the packing are the same as before (Refs #256, reported by
  @infinder).

## [0.15.7] - 2026-12-05

### Added
- **Android store builds**: `scripts/android-build.sh --store` (F-Droid) and `--play` (an Android App Bundle for
  Google Play) build the app with no update check, no payment links and no permissions at all, from sources on disk
  without downloading anything (`--deps`). F-Droid metadata and the store listing text are in `packaging/fdroid` and
  `fastlane/`; the audit, the signing design and the Play answers are in `docs/design/android-stores.md`. Android
  builds are no longer published here; SculptForge for Android is coming to Google Play for members.
- **Learn SculptForge** lesson series in the guide (lessons 1 and 2, with UI tests that drive each lesson) and the
  guide page **Coming from another sculpting app** (setup, familiar gestures, where tasks live, what differs).
- **Live mode reconnect**: when the link to an AI tool drops while both sides keep running, the same AI tool
  reconnects on its next step within 10 minutes without the Approve dialog. It gets one try; Disconnect, turning Live
  mode off, a new approval or quitting ends it, and a restarted AI tool asks again. The status line says "AI tool
  reconnected" and the audit log notes each reconnect (Requested by Ohmio).
- **Allow for this session** on the Allow this AI step? dialog, for sculpt and edit steps only (starting a new scene
  over unsaved changes): that kind of step stops asking until the AI tool disconnects, and the scene it replaces is
  kept first (File > Recover AI-replaced scene opens the latest of the last 3; three per connection, the fourth asks
  again). The AI connected badge lists each one with Revoke. Exports, deleting, files outside the project, overwrites,
  saving over the project, scripts, plugins and the network always ask; nothing is saved to the project or the
  settings (Requested by Ohmio).
- **Cutter presets** (**Tool > Parts**, the **Add cutter...** button under the Boolean row): a rounded slot, a
  countersunk hole, a chamfered pocket, a cylinder bore and a panel groove, our own shapes, each one closed solid.
  Pick one and click or drag on the model: it is added as a Part set to **Subtract**, its middle on the surface point
  and its up along the surface normal, so the cut shows in the Boolean preview at once; the Part you clicked on
  becomes the base (Add) when nothing had a Boolean yet. **Size** and **Depth** are written in the Preferences' unit
  (mm by default; the status line reads the result back); a drag spans the cutter, its long side running from where
  you press to where you let go. **Save active Part as cutter...** keeps a Part as your own cutter (a .obj in the
  Library's Cutters folder) listed under **Your cutters** and placed at any size. Scripts, Python and MCP:
  `cutter_list`, `cutter_preset`, `cutter_save`.
- **Bridge curves** (Tool > Tube): a strip of quads between two Curve or Tube Parts, with Rows across, an optional
  Thickness (a closed, watertight solid) and Follow surface for curves on a model. It rebuilds while either curve is
  edited (dragging a point, the Gizmo, undo, redo) until it is sculpted or baked (Bake strip); Flip strip turns the
  front over. Saved in projects. AI tools and scripts get `curve_bridge`, `curve_bridge_set` and `curve_bridge_bake`.
- **Brush along curve** (Tool > Tube, with the model selected and a Curve or Tube Part in the scene): the current
  brush is applied along the curve onto the surface under it, as wide as the curve is thick there times **Width**
  (Ctrl+drag a dot to widen or narrow the stroke there); **Follow thickness** lets a tapered curve fade the stroke.
  Moving the curve's points and pressing **Apply again** puts back the last stroke from that curve and strokes the new
  line, as one undo step, while the surface is still as that stroke left it. `curve_stroke` does the same from scripts
  and AI assistants.
- **Stroke follows curve** (Tool > Tube > Brush along curve, on to begin with): letting go of a dragged dot of a curve
  (or of the Transform gizmo on its points) makes the last stroke from that curve again along the new line a moment
  later, with the same brush and settings, on the Part it was made on; the move and the new stroke are one undo step,
  and it keeps following after an undo. `curve_reapply` does the same from scripts and AI assistants.
- **Hide curve after apply** (Tool > Tube > Brush along curve, on to begin with): a curve whose stroke is still on the
  surface isn't drawn up close, where it would cover the stroke; zoomed far out it shows where the stroke runs, and
  selected its dots and line still show.
- **Repeat along curve** (Tool > Tube) keeps its copies following the curve while its points are edited (moved,
  resized, inserted, deleted, undone), and its sliders retune them live; **Stop following** keeps them as they are.
  New controls: **Twist along**, **Size**, **Size at the end** (a taper), **Follow thickness** (copies sized by the
  curve's point radii) and **Stand on surface** (the copies' thinnest side leans to the surface normal, so stitches
  lie flat on a curved model and rivets stand up). Commands `tube_repeat` (new arguments `end_scale`, `follow_radius`,
  `twist`, `surface`, `live`), `tube_repeat_set`, `tube_repeat_stop`.
- **Mannequins** (**Library > Tool > Mannequins**, <kbd>F3</kbd> *mannequin*, **Tool > Forge Spheres >
  Mannequins...**; requested by nana on Discord): seven ready-made figures modelled from general proportion rules,
  each a Forge Sphere Part with named joints: Adult Body (Neutral, 7.5 heads), (Male, 7.75) and (Female, 7.25), Hand,
  Head, Four-legged Animal and Bird. A figure is added beside what is shown, as tall as it. **Pose** mode (Tool >
  Forge Spheres): drag a joint to turn it about its parent with its whole branch (link lengths kept), Shift+drag to
  twist it, drag the root to move the figure; Symmetry (X) poses the twin mirrored. Starter poses (bodies: A-pose,
  T-pose, Standing, Sitting, Walking; hand: Open, Fist, Point), **Save Pose** to the library's Poses folder (a small
  .sfpose file) and **Apply Pose**; a pose stores joint directions, so it fits every figure of its kind. **Make Mesh**
  makes the posed figure a watertight, sculptable Part. Projects keep the joint names. Scripts, Python and MCP:
  `mannequin_insert`, `mannequin_list`, `pose_set`, `pose_save`.
- **Reset to default** (right-click any slider or drag number, Classic and SculptForge layouts): the menu puts the
  control back to its standard value, the one the setting has when the app starts. Controls with no single standard
  value (a Part's own setting) have no menu. (Requested by _wacom)
- **Mask the inserted piece** (Append > Insert on the model): the inserted piece, and its mirrored copy with symmetry
  on, arrives masked. A saved preference, off at first; the `insert_primitive` and `insert_mesh` commands take
  `mask=true`. (Requested by kammcorder)
- **Visible surface only for Lasso, Rectangle and Circle Mask** (Tool > Masking): the shape skips the surface the
  model covers along the view, as the Mask Pen does. Off at first, so a shape still goes through the whole model; kept
  between sessions, and the cross under the cursor while Ctrl is held says "Visible surface only" when it is on
  ("Through the model" for a moment when it is off). The brush's own Visible surface only (Sculpt > Brush) no longer
  decides it; a saved preference that had it on keeps the shapes on. (Requested by _wacom)
- **Export button** in the Tool panel, beside Open, Save and Import: a list of the export formats (OBJ, STL, GLB, LOD
  chain, USD, FBX, FBX for Unreal), each asking where to save. (Requested by Fenix)
- **Undo note for taking a palette out of its tray**: the click on the tray icon shows "Material left the tray" with
  an Undo button at the bottom of the 3D view; Undo puts the palette back in the same place. (Requested by Fenix)

### Changed
- **Android**: the native libraries are linked for 16 KB memory pages (Google Play requires it for Android 15 targets;
  recent phones can run with 16 KB pages).
- **Boolean**: sculpting the base of a scene whose preview can't follow every stroke sculpts the shown result directly
  (the cuts stay in view; the exact result comes when you let go), where it showed the bare Parts until the release. A
  new result on a 5M-triangle scene comes in with a frame of about 0.1 s, was 0.4 to 0.5 s (Apple M1 Pro): meshes over
  2M triangles build the levels drawn while the view moves on another thread.
- Nothing a user sees: the splat training UI test (tests/ui/splat_train.sfui) and its 1440 and 2880 px variants take
  turns (a CMake resource lock), because they shared one capture folder and wiped each other's checkpoints when ctest
  ran them in parallel.
- Nothing a user sees: the build configure fails when a UI test script that names a fixed ui-shots/ folder runs as
  several ctest entries (size variants) without being listed for a shared lock (SF_UI_SHARED_DIR_SCRIPTS), so two
  variants can no longer share a capture folder unnoticed.

### Fixed
- **Interface too large on Android tablets** (reported by sabrjenpho_xyz on Discord): Automatic multiplied the
  screen's scale by 1.5 on every Android device, so a 12.1-inch 2560 x 1600 tablet in landscape got a 1067 x 667
  window that overflowed, and there was no obvious way to make it smaller. On a big tablet (short side 720 dp or more)
  Automatic now keeps the short side near 800 logical pixels (never below 1.2 times the screen's scale), so landscape
  shows both trays; phones and small tablets are unchanged. The welcome's line about members now wraps instead of
  being cut off on a tablet or phone. **Interface size** on the welcome (**Smaller**, **Larger**, **Automatic**, live)
  and **Interface size...** in the **Edit** section of the **Edit** menu open the UI scale slider where it is easy to
  find; both show on Android only.
- Generate 3D with your own ComfyUI workflow squared the picture before sending it, which changed a wide or tall
  piece's proportions. It now keeps the picture's own proportions (padded, never cropped or stretched), and a new
  Image size setting lets it go up to 2048 px (1024 as before by default) (Reported by Ohmio).
- **Move with Front faces only** now says why a grab won't follow the pen: where the surface under the cursor is held
  still because the surface round it faces away from you (the wall of a slit, an edge turned side-on), a note on the
  viewport and the status line tells you the first time, once per brush a session, and that turning **Front faces
  only** off pulls it fully (Reported by _wacom on Discord).
- **Elastic Grab ignored Connected only**: with it on, the brush still pulled any other piece of the model that lay
  inside its radius (the other half of a sphere split in two, a few hundredths away). It now moves only the surface
  joined to the point you grab, as Move does, and leaves the rest bit for bit where it was (Reported by _wacom on
  Discord).
- **Splat from a phone-link video**: a video sent from the phone link needed ffmpeg on the computer, which Windows and
  macOS don't have; the phone page now sends JPEG frames (5 a second, at most 240) instead, and the video itself only
  when that phone's browser can't read it.
- **Polygon mode**: undoing an Extrude could crash the app (the Polygon tray read the selection of the mesh before the
  undo).
- **Splat training from video**: starting a video without ffmpeg only said "install it". A window now names the
  command for this computer (Windows: winget install Gyan.FFmpeg, macOS: brew install ffmpeg, Linux: your
  distribution's package) with Copy command, Check again and Use a folder of photos instead; the guide no longer says
  ffmpeg is usually installed.

## [0.15.6] - 2026-12-05

### Added
- **Boolean blend** (Tool > Parts, the **Blend** slider under the Boolean row): each Part below the base gets a soft
  fillet of that radius (scene units, 0 = sharp) where it meets what the Parts above it made, the way distance-field
  modellers round a merge or a cut. An Add fills the crease, a Subtract or Intersect rounds the rim. The preview
  follows the slider; **Make Boolean Mesh** refines the faces along the seam and moves them onto the rounded surface,
  and leaves everything farther than the radius from the seam bit for bit as it was (face groups, vertex paint and UVs
  included); the result stays watertight. The voxel fallback blends the same way. Saved in projects with the Part's
  Boolean; a duplicate keeps it. `part_boolean` and `boolean_parts` take `blend` (scripts, Python, MCP). A blend on
  big Parts works in the background (progress in the Boolean row and the status bar) and **Cancel** leaves the Parts
  as they are; a radius from a damaged project or a script is capped (finite, and at most the Parts' bounding
  diagonal). Requested on Discord.
- **Fingers navigate, pen sculpts** (Preferences > Input): on a desktop touch screen, one finger on the 3D view orbits
  it (it no longer sculpts), two fingers pan, pinch and twist as before, a two-finger tap undoes, and fingers that
  land beside the pen's hand are ignored; the pen sculpts as ever. On by default once a pen has been used on the
  computer, off until then and on Android, where a finger sculpts; the setting overrides either way.
- **Viewport shading for AI tools**: `viewport_shading` (Lit Sphere or PBR, environment, exposure, tone map) is on the
  tool list an AI tool reads before it connects, not only after (Reported by Ohmio).

### Changed
- **Boolean**: cutters that don't reach each other are cut in one go, and each cut works only where the Parts meet.
  The preview on a 1M-triangle sculpt with 30 cutters updates in 0.14 s, was 3.2 s; with 10 cutters 0.08 s, was 1.06 s
  (Apple M1 Pro). Where runs are too slow to follow an edit, the last result stays and the cutter being moved or
  sculpted is drawn as it is over it (a 5M-triangle scene: the slowest frame while dragging a cutter is 13 ms, was 0.4
  s); sculpting the base of such a scene shows the Parts as they are until you let go, as before.
- **Boolean**: Make Boolean Mesh and the preview are about twice as fast where shapes touch or lie flush (plates on a
  face, cutters ending on a face): touching points are classified in one run, and the clean-up of needle-thin
  triangles works only around them. A scene of a box with 30 flush plates, pipes, holes and slots: Make Boolean Mesh
  353 ms, was 629 ms (measured on an Apple M1 Pro).

### Fixed
- **Boolean**: Union, Subtract and Intersect left zero-area triangles when the Parts lined up exactly (a cutter ending
  on a vertex ring, a peak or raised lettering touching the surface at existing vertices); the touching points are now
  one point, so the result is clean without a tiny offset. Reported by fnord23.
- Fill Holes found no holes ("the Part has no holes") on a torn shell with triangles wound the other way here and
  there, such as a face made from an image: those triangles broke every border loop. It now follows the open edges
  whichever way their triangles run and closes every loop. Open edges it can't loop (edges of more than two triangles)
  are counted in the status line instead of "no holes" (Reported by Fenix).
- **AI tools in Live mode**: a tool that ran for minutes (a big export) could end with "AI tool disconnected": while
  the window worked, the link didn't answer the AI tool's pings or tell it the call was still running. It now answers
  at once, sends progress for calls that ask for it, and drops a call the AI tool cancelled before it started
  (Reported by Ohmio).
- **Fill with material channels**: `paint_fill` on a Part painted into a texture wrote the base colour only. It now
  also fills the channels `paint_material` set (metallic, roughness, height...) on the active layer, with the same
  strength and mask, in one undo step (Reported by Ohmio).
- **AI pictures**: the headless MCP server's viewport_image and view_closeup now show a Part set to Flat shading
  faceted, as the viewport draws it, so fine engraving can be checked by eye. Fixes #254. Reported by @fnord23.
- `sculptforge-cli --schema` now lists the same tools as the MCP server's tool list: `viewport_image`, `view_closeup`,
  `batch` and the checkpoint tools were missing from it, and it listed pack and plugin management tools the server
  hides from agents. Both now come from one table (reported by @fnord23).
- | **Second start**: opening SculptForge while it is already running started a second copy, which asked to Restore
  the first one's Autosave. It now brings the running window to the front and opens the file it was given, if any (a
  lock file in the settings folder; no network port). If the running copy is stuck, the second start says so.
  **Texture baked from vertex paint** looked twice as dark: the vertex colours multiply the texture on screen and in
  glTF. New **Ignore vertex colour** (Tool > Texture Image, `texture_ignore_vertex_color`) leaves them out wherever
  the Part has a texture; off is as before, saved in the project. **Auto UV** gave "Auto UV produced no charts" on
  clean closed meshes in small scene units (a sphere of radius 0.01 at 89,000 triangles; dense scans were hit at
  843,000 and 4.5 million): the unwrapper's tolerances are absolute, so the model is now handed over at a fixed size.
  (Reported by Ohmio.)

## [0.15.5] - 2026-12-04

### Added
- **3ds Max bridge**: `integrations/max/sculptforge_max.py` (one Python file, pymxs, 3ds Max 2022 or newer: a
  SculptForge menu and macros to send the selected meshes, get what SculptForge sends back, and watch for it) and
  **File > 3ds Max** (Send to 3ds Max, Get from 3ds Max, Get automatically, Exchange folder...). The Maya bridge's
  folder design: one folder chosen in both apps, OBJ files with quads and UVs and a strictly checked manifest, no
  ports, nothing in the folder is run, off until a folder is chosen. Each object replaces the mesh of the Max node of
  the same name (transform, parent, material and modifiers stay; the whole Get is one undo step), new objects become
  Editable Polys; 3ds Max's Z-up is turned to Y-up and back. Commands `max_send` / `max_receive`. The folder protocol
  is now shared with the Maya bridge (`io/FolderBridge`), unchanged for Maya. Guide: Working with 3ds Max.

### Changed
- In the SculptForge input style, the first **Ctrl**+drag on the background that zooms (nothing masked) shows a note
  that **Rectangle Mask** or the Classic sculpting keys draw a mask rectangle.
- **Polygon mode and symmetry**: Polygon's operations and gizmo moves of a selection don't read symmetry, so the
  top-bar X / Y / Z, R and Local toggles used to do nothing there without saying so. They are now greyed out in
  Polygon mode, with the tooltip "Symmetry doesn't apply in Polygon mode yet (operations and gizmo moves)", and work
  again when you leave it (their on / off state is kept). The guide's Polygon page says so. Reported by rand_gogh.
- Voxel Remesh and Quick Remesh help and the guide no longer say they always seal an open Part: gaps under about a
  voxel close, wider gaps stay open, so run **Fill Holes** (or **Solidify** for a flat shell) first.

### Fixed
- Brush Lab with **Refine the selected brush** ticked could overwrite the selected brush (a Scraper) when the reply
  used its name, losing the original. The reply is now stored as "NAME (refined)" (a number for any other taken name)
  and the original stays; the MCP brush_ai command does the same.
- The Mask brush and the sculpt brushes with **View falloff** and **Back faces** both on took every vertex in the
  brush's cylinder through the model, including surface hidden behind it; they now skip what other surface covers
  along the view, the **Visible surface only** test. View falloff alone still reaches through.
- **Quad Remesh with symmetry no longer leaves a chain of poles along the mirror seam.** On a quad sphere the seam
  kept a row of valence-3/5 vertices (140 poles at 5k quads where the sphere needs 8), and a real model's centreline
  showed pinched quads. Thanks @SonicBlue555.
- Opening a tray section below an open one (Parts, then Garments or Geometry) no longer scrolls the tray past the
  section you clicked. Its header stays where you clicked it, or at the top of the tray when the closed section above
  was longer than the scroll. Shift+click is unchanged.
- **Voxel Remesh of a scan with flipped faces**: where a scanned or generated model has patches of faces turned inside
  out (common on torn scans), the remesh came out in square stair steps over those patches instead of following the
  surface, worse at higher Resolutions. The remesh now reads those faces the right way round, so the whole surface
  comes out smooth. Reported by Fenix.

## [0.15.4] - 2026-12-03

### Changed
- **Gizmo All mode**: resting the pointer on the end of a ring seen edge-on (the faint line, not pickable) shows "X
  ring is edge-on: use Rotate (R) or turn the view" in the status bar (per axis, translated), and the guide's Gizmo
  page explains it.
- The website's user guide shows the text of the latest release; pages for features still to ship appear with the
  release that brings them. Wording fixes that can't wait (installation help) are published at once.
- User guide, Generate 3D: the licence warning and the command-line example now say TRELLIS.2 needs a Hugging Face PRO
  token, and that without one it stops and asks you to pick another model.
- **Generate 3D with TRELLIS.2**: without a Hugging Face PRO token, TRELLIS.2 no longer switches to Hunyuan3D 2.1 on
  its own. It stops before anything is sent and says "TRELLIS.2 needs a Hugging Face PRO token (Edit > Preferences >
  AI). Pick another model, e.g. Hunyuan3D 2.1 or Stable Fast 3D." The same goes when its free Space asks for more GPU
  time than the account has. A model runs only if you pick it, which matters where the Hunyuan3D licence doesn't apply
  (EU, UK, South Korea).

### Fixed
- A Ctrl-drag mask rectangle (and Lasso Mask, Circle Mask) masked straight through the model, ignoring **Back faces**,
  **View angle** and **Visible surface only** from the brush. Now it honours them when they are ticked; with all off
  it masks through as before.
- **Holes > Fix on scanned or layered models**: holes whose rim ran along a non-manifold edge (extra triangles
  standing on an edge, a doubled skin) were left open with "Fix non-manifold edges first". The Holes Fix now loosens
  those triangles itself (nothing is deleted), turns each piece to one winding, then caps every clean rim, and puts a
  fin no cap can close back on its edge (no crack along the surface); on a 1.8M-triangle scan 16,005 holes close
  instead of 2,444. The status also counts the holes left open consistently and says when a rim is pinched or tangled,
  and that a Voxel Remesh builds one closed surface from loose sheets. Reported by Fenix.
- **Brush Lab recipes with a Scrape or Fill plane now follow Invert** (Alt, the pen's eraser end): an inverted Scrape
  fills the low spots and an inverted Fill scrapes the high ones, as the built-in brushes flip. Before, an inverted
  Scrape brush kept cutting only the high spots and never filled. Reported by a member.
- **Generate 3D with TRELLIS.2 (free Hugging Face preset)**: the Space changed its interface and every TRELLIS.2 job
  failed with "no endpoint". Generate 3D now uses the Space's new single call. The Space now also asks for a GPU slot
  longer than a free Hugging Face account may have; then Generate 3D says so and asks you to pick another model (no
  more "GPU time is used up" for it). The TRELLIS.2 entry now says it needs a Hugging Face PRO token, so nobody picks
  it expecting free.
- **Voxel Remesh of a torn or scanned model**: a Part with many cracks and loose flaps that Fill Holes can't close (an
  imported scan, a generated model) came out as a lumpy core of itself (only the middle repaired) or was refused at
  the default Resolution. The remesh now widens the closing of the gaps until the cracks are sealed, on every
  Resolution, so one Voxel Remesh gives the whole surface. A closed Part is remeshed as before. Reported by Fenix.

## [0.15.3] - 2026-12-02

### Added
- **Auto-masking** (Sculpt > Brush > Auto-masking; requested by foirgairwolf on Discord): per brush, Back faces,
  Cavity (Invert: ridges and peaks), Face group, Connected surface and View angle (Limit angle), each with its own
  Strength and Curve; they combine with each other and the painted mask. Kept with the brush's settings (Save Brush
  Settings), on the sculpt brushes, custom brushes and Move; scripts and the AI use `brush_auto_mask`. The Mask brush
  takes them too (a mask stroke from the top view with View angle on stays on what faces you; reported by _wacom), and
  Visible surface only.
- **Forge Spheres** **Child size** (Tool > Forge Spheres, 0.10 to 1.50 of the parent's radius, 0.50 as before) sets
  the size of a sphere added by a Draw click or by Drag places child; while Drag places child (or Ctrl+drag) places a
  sphere, faint circles along its link show the in-between spheres, their sizes blending from the parent's to the new
  one's.
- **Freeze Levels** and **Unfreeze Levels** (Tool > Geometry, Levels; `subdiv_freeze_detail`, `subdiv_unfreeze`):
  Freeze keeps the top level's detail aside and leaves the level shown (Level 1 for the base cage) as a plain mesh, so
  Voxel Remesh, Quad Remesh and polygon edits can change its topology; Unfreeze adds levels until the top is about as
  fine as before and projects the detail back (vertex paint too), the lower levels following it. New forms far from
  the old surface stay smooth. Each is one undo step; projects keep a frozen Part.
- **Frozen views** (View > Frozen views): **Stamp view** freezes the current view as a flat picture down the canvas
  edge; turn and stamp up to four, the oldest goes. Pictures only (at most 640 px on a side, about 2 MB of graphics
  memory at most each, no mesh memory), not editable, never in renders, exports or saved projects. **Clear all**
  removes them.
- **Noise window** (Tool > Reshape > Noise > Make Noise): procedural noise (Bumps, Ridges, Cells) or an alpha tiled
  over the surface from three sides, with Scale, Strength (negative for dents), Detail, Seed, Symmetric and a curve
  that shapes it. The active Part previews it as you set it, with nothing changed until **Apply** (one undo step; on a
  micro level at full micro resolution). **Mask by noise** and **Unmask by noise**; **Mask Magnify** sets what the
  mask does (holds, ignored, or stronger noise where masked). Built-in presets and your own, saved as `.sfnoise` in
  the Library's Noise folder. Commands `noise_apply` and `mask_by_noise` for scripts and the AI.
- **Watch USD file** (File > Watch USD file..., Classic: with Show newer menu rows): opens a `.usda`, `.usd` or
  `.usdz` file as Parts and reloads them when the file is saved again (its time and size are looked at once a second;
  the change is read once it has stopped changing for a moment; local files only). Each Part reloads as one undo step;
  a Part changed here is not replaced until you choose Reload from file or Keep mine. New objects become new Parts.
  File > Stop watching USD file ends it.
- **Fill Holes First** (Quad Remesh, `qremesh fill_holes=true`): caps the Part's open holes as Find Problems > Holes >
  Fix does, and removes loose single triangles, before remeshing, so the quads come out watertight. Voxel Remesh uses
  the same sewing before it seals an open Part, so cracks no longer stop it. Without the option, Quad Remesh on an
  open Part says so in the status. Reported by Fenix.
- **Symmetry switches in the Quick Menu**: X, Y, Z and R (radial) in a row under the See-through slider, the same
  switches as the toolbar's (one state, one undo behaviour, the same key hints), so symmetry can be turned off under
  the pointer. Requested by Fenix.
- **Divide levels through the Blender bridge**: a Part with smooth Catmull-Clark Divide levels is sent as its base
  mesh plus the top level, and the add-on rebuilds a **Multires** modifier with the same number of levels and the top
  level's shape; a Multires modifier in Blender comes back as Divide levels the same way. The two programs number a
  subdivided mesh differently, so they pair the vertices by position and use the result only when both subdivisions
  have the same faces (otherwise the base or the current level goes as before, and the status line says why). Lower
  levels follow from the top one in each program (Blender samples its top level). Add-on and SculptForge
  (docs/blender.md, Blender guide).
- **Split mode for Cut** (Tool > Cut, `cut` with `mode=split`): the faces the shape's outline crosses are split along
  it and what lies inside the shape (the left of a line) gets a new Face group, one for each group it crosses. Nothing
  is removed and the Part stays closed.

### Changed
- **Frame** (F, Frame Part, Frame scene) fits the visible geometry only: hidden Parts and hidden triangles (Isolate,
  Solo, hide by mask or lasso) are left out, so an isolated region is framed by itself. The view is fitted to the
  sphere round what is shown, with a 7% border, instead of the bounds' box diagonal with 10%: the model fills more of
  the view. Requested by _wacom.
- The question before Voxel Remesh, Quad Remesh, Decimate and the other one-mesh tools on a Part with levels says what
  each button does: both work on the level shown; **Freeze Levels and Proceed** now keeps the detail (Unfreeze Levels
  puts it back afterwards), and the new **Proceed** drops the levels, as the old button did.
- **Developer tooling**: the merge queue's batch run now merges exactly the commit each pull request's checks ran on,
  drops a pull request whose head moved, and always cleans up its temporary worktree; a new test runs a whole batch
  against a local origin.
- Nothing a user sees: UI-test hooks only (`pen_drag ... release` lets go of Alt mid-drag, `view_trace zoom`,
  `key_repeat`), with tests that pin the zoom after an Alt release over pen streams and that a held F (key repeat) is
  one Frame press.

### Fixed
- **Dynamic topology** takes a knot of small triangles apart a little more readily: two neighbouring vertices that
  already have 11 or 12 triangles each may be merged (up to 32 at the merged vertex, was 16), so a brush stroke clears
  more of such a cluster than 0.15.1 did, with no hub that slows the stroke (part of #244)
- **Find Problems > Holes > Fix** closed nothing on some imported meshes. A crack between triangles (a point on a
  neighbour's edge) was "capped" with a flat sliver the check then threw away, a seam of doubled points was capped
  twice, two holes pinched at a point or a hole with a thin neck gave a cap on an edge that was taken already, and a
  piece wound inside out as a whole (an open piece has no inside to tell) had every cap refused. Fix now sews the
  cracks (the neighbour's triangle is split at the point), merges doubled points on the open edges, cuts pinched holes
  apart, keeps cap edges off edges the Part has, and turns a piece the caps closed that is inside out. The status says
  how many holes stayed open and why (the edge of a loose triangle or sheet: a cap would only repeat it). Reported by
  Fenix.
- Voxel Remesh with Keep Masked on a mesh that Dynamic topology had refined next to the mask left spiky fans and knots
  along the seam (and again after a small change to the mesh, until the mask was redrawn). The mask's edge sat in
  triangles several times finer than the new polygons, with in-between mask values that no longer followed the
  surface. Those values are now smoothed over a new polygon before the kept triangles are chosen, the new surface is
  refined towards a finer kept edge (the surface itself stays where it was), and the cut is made close to that edge,
  so the strip is a row of even triangles. On a sphere with a soft wavy mask and Dynamic strokes along its edge at
  Resolution 96, the seam's most-connected vertex has 12 edges (was 18), 55 seam triangles fold (was 192) and 5 are
  thin (was 315). Reported by @cheteron (#244).
- **Quad Remesh with X symmetry on an open model** (the starter head, a bust): the outline of the cut half was traced
  in pieces and the leftover piece was closed with a made-up triangle 20 times the usual edge, which tore the layout
  along the mirror seam. The model now stays on Quad Remesh 2 with about as many poles as without symmetry (50 against
  53 on the head at Target 5000, it was 408 after the fallback) and no stretched quads.
- Quad Remesh kept only the middle of a seam that ends inside a UV island (a 3-edge seam down the side of a rounded
  cube: about 40% of its length, both ends missing, plus a short stray branch, and the second UV map distorted beside
  it). The new faces near a slit read only their own side of it, and a corner beyond the slit is held on its lip, so
  the seam now covers the whole slit, with no branches, and every UV map follows (#246). The Blender add-on is version
  1.2.1. Reported by @maxyui77.
- **Quad Remesh with X symmetry on a quad sphere** (#212, reported on 0.15.1): a result with quads about 35 times the
  usual edge across the mirror seam (Target 5000 on the 82-cell quad sphere) is now detected in symmetric runs (quads
  over 30 times the usual edge) and the piece is remeshed with the legacy method instead. Runs without symmetry, and
  the starter heads, are untouched.
- **Selection Sets kept for an old mesh** inflated projects: sets (and the Morph target) stored before Decimate,
  Remesh, Quad Remesh, a Dynamic stroke or Remove Below/Above stayed in the file, so a 3,350-triangle sculpt saved at
  24 MB, and Save Visible Parts As wrote them too. Those operations now clear the sets that no longer fit the mesh
  (status line note, one undo step), saving skips any set that doesn't fit, and loading an older project drops them
  with a note. Thanks _wacom on Discord.

## [0.15.2] - 2026-12-01

### Changed
- **Start sphere** (#212): `new_sphere` makes the classic icosphere again (as before 0.15.1); `new_sphere quad=true`
  makes the quad sphere, which **Parts > Append > Quad Sphere** also adds. Quad Remesh with X symmetry on the quad
  sphere left a chain of poles and stretched quads along the X = 0 seam (reported on 0.15.1).

## [0.15.1] - 2026-12-01

### Added
- **Active Part only** (File > Import / Export): OBJ, STL, GLB, LOD chain, USD, FBX and the Unreal exports write only
  the active Part, shown or not; remembered between sessions, off by default. Scripts: `only_active=true` on
  `save_obj`, `export_glb`, `export_usd`, `export_fbx`, `export_stl`, `export_ply`, `export_lods` and `export_unreal`.
  Requested by @HG4Science.
- **File > Export FBX...**: a plain FBX of the visible Parts (one model per Part, quads, UVs, layers as blend shapes,
  the painted texture as a PNG beside it) without LOD copies; the Unreal export keeps its LOD chain. Also in the Quick
  Menu search. Requested by Fenix.
- **Fold guides** (Tool > Cloth > Fold guides, `fold_guide`): draw curves on a cloth Part with the Fold Guides brush
  (a curve that ends where it started is a loop; symmetry mirrors it; Alt+click deletes one) and the Cloth brush and
  Drape buckle the fabric along them, folds running parallel to each curve. **Fold strength** sets how firmly (0
  ignores the curves) and **Fold width** how far from a curve it reaches; masked areas stay pinned and never fold. The
  curves are saved with the Part and ignored by Quad Remesh. The `cloth_drape` command takes fold_strength and
  fold_width. Set up on a dense cloth stays quick (the curves are looked up through a grid) and Face guides keep the
  Part's Fold guides.
- **Custom colours** (Preferences > Interface > Look): an accent, a panel background and a text colour of your own in
  place of the look's scheme, in every look (Classic included) and both layouts. The shelves, buttons, borders and
  hovers are worked out from the panel and the text. A contrast check warns when text on the panel is below WCAG AA
  (4.5:1) or the accent below 3:1, and changes nothing. **Reset colours** returns to Neutral's three. Saved in the
  preferences (`look.custom` in ui.json); the `ui_look` command takes `custom`, `accent`, `panel` and `text`.
- **Quad start sphere** (#212, @SonicBlue555): the ball every new scene starts with (first launch, File > New Sphere,
  Library > Sphere, `new_sphere` in the CLI and MCP) is a cube-projected quad sphere, 82 cells per side (40,346
  vertices, about as many as the 40,962 of the triangle icosphere it replaces), with a vertex line on the X = 0 mirror
  seam. `new_sphere subdivisions=N` still makes the triangle icosphere. Closes #212.
- **Morph panel** (Tool > Morph): Store Morph Target and Delete Morph Target (per Part, saved in the project, one undo
  step each), a live Morph slider from the current shape (0) to the stored one (1), Width / Height / Distance sliders
  for the share of the move along X / Y / Z, Apply, and Project Morph (each vertex onto the stored shape's surface
  within Reach). The target is the one the Morph brush pulls toward, apart from sculpt layers. Commands `morph_store`,
  `morph_delete`, `morph_apply` and `morph_project` for scripts and the AI assistant.
- **Arrays** (Tool > Parts > Array): copies of the active Part placed by a rule, Radial (count, axis, span, radius,
  centre), Linear (count, offset), Grid (X, Y, Z counts and spacing) or Spiral (count, axis, turns, rise, radius), up
  to 1024 items. The copies are drawn from the Part's own mesh, so sculpting it changes them all and they cost almost
  no memory. Apply turns them into linked Parts, Merge into one mesh, Remove takes them away; each change is one undo
  step. Saved in projects (older versions open the Part alone); exports write the copies (glTF, GLB and USD as
  instances). A glass Part's copies draw as glass too (up to 64, fewer for a dense Part; the rest show solid and the
  panel says so). Commands `part_array`, `part_array_apply`, `part_array_remove`.
- **Screencast keys** (Draw > Camera, off by default): a small stack at the bottom right of the canvas shows the key
  combos (Ctrl+Shift+Z), the mouse buttons with their modifiers, the scroll wheel and the pen's tip and buttons as
  they are pressed; each stays while held and fades a moment after. Keys typed into a text field are never shown.
  Saved in the preferences.
- **Each shelf on its own** (#169, ebarranco on Discord): Tab over a shelf hides that shelf alone, and Tab over a
  second one hides that too, so any combination of the four can be closed (they are saved with the layout). A small
  tab sits on the canvas edge where each hidden shelf was: click or tap it, or press Tab over it, to bring just that
  shelf back; pen and touch need no keyboard. **Edit > Preferences > Saving & Layouts** has a Shelves checkbox for
  each one (also bindable to a key in Preferences > Hotkeys). Tab over the canvas is as before: it brings back what
  was hidden, or hides all the shelves and trays.
- **Stored Masks** (Tool > Stored Masks): a small list of the Part's masks. Store keeps just the mask, Restore loads
  it (Replace, Union, Intersect or Subtract), Merge makes a new mask from the picked ones (the larger value at every
  vertex), Flatten makes soft edges hard, Up and Down reorder, Delete and Wipe All remove. Ctrl+click and Shift+click
  pick several. It is the Selection Sets list narrowed to masks, so the masks are saved in the project, work at any
  subdivision level and never touch face groups.
- **Selection Sets** (Tool > Selection Sets) take several picks too, and gain Merge, Flatten, Up, Down and Wipe All.
  New commands `selection_set_move`, `selection_set_merge`, `selection_set_flatten` and `selection_set_wipe` for
  scripts, the CLI and MCP.
- **Shortcut keys in tooltips** (thanks to DorienG on Discord): hovering a control that has a key shows it after its
  name, "Size (S)", for the Size, Intensity, Falloff and Colour intensity sliders and every toolbar, shelf and panel
  button. The key is read when the tooltip is drawn, so a rebind in Preferences > Hotkeys or the Classic sculpting
  keys, Blender or Maya setups show their own key; a control with no key shows its name without parentheses. The key
  text is not translated.
- **Star** tube profile and **Corner** for Square (Tool > Tube > Shape): a star-shaped cross-section with 3 to 12
  points (`tube_set profile=star star_points=`), and a square whose corners are rounded from sharp (0) to a circle (1)
  (`corner=`). Both turn with the curve like the other profiles, mirror exactly with symmetry X, and are saved with
  the project.
- **Tube Subtract** (Tool > Tube > Result): each stroke is subtracted from the active Part with the exact Boolean, so
  a tube lying on the surface cuts a groove as deep as its radius and one running through cuts a channel. The view
  previews the cut while you draw, one undo step takes it back, and the faces the cut leaves get a face group of their
  own. `tube_new subtract=true` does the same from the Console and scripts.
- **View Figure choices** (Draw > Camera > View Figure): the small figure in the corner is the head (as before, the
  default), a skull built into SculptForge, or a model of yours, the active Part or an .obj file (**Use active Part**,
  **Choose OBJ...**), decimated to at most 4000 triangles and fitted to the corner (the Part itself is not touched).
  The choice is saved in the preferences; a model is kept as a small .obj in the user folder.
- **Fly** navigation (Ctrl+Shift+F, rebindable in Preferences > Navigation > View keys): W A S D fly along the view, Q
  / E down and up, the mouse turns the view about the eye, the wheel sets the speed, Shift is four times faster. Tap
  the key to start and press it again, Esc or click to land, or hold it to fly only while it is down. The keys are the
  flight's alone while flying, by position on the keyboard (any layout). Landing makes the surface in the middle of
  the view the orbit centre. Perspective view only: with Orthographic on it says so and stays off.
- **Visible surface only** (Sculpt > Brush): a brush skips what the model covers along the view (the inside of an eye
  socket or the mouth behind the lips, the far wall of a deep fold), with Symmetry too. Off at first; saved with the
  preferences, the project and brush files. Reported on Discord.
- **Mask strokes** (Ctrl+drag on the model) follow the brush's stroke type: **Drag Stamp** masks one stamp sized by
  the drag, **Slide Stamp** one stamp of the brush Size, with symmetry, as **Spray** and **Lazy Stroke** already did.
  The brush's alpha (and its angle options) now shapes the mask, not only a round tip. Ctrl+drag that starts off the
  model still draws the mask rectangle. On a Micro level the stamp types work but the alpha does not shape the mask
  yet (round tip). In the alpha picker the plain round tip is labelled **No alpha** (and found by searching "no
  alpha").
- **See-through slider in the Quick Menu**: X-Ray's amount (0 solid to 100 a faint ghost) right under the X-Ray
  button, the same setting as the Parts panel's slider (grey while X-Ray is off). Requested by Fenix.

### Changed
- **Developer tooling**: more automatic checks on every change and every night: the macOS build now runs a set of
  interface tests and keeps their screenshots, the Mac updater's replace, rollback and quarantine steps are tested
  with the real system tools, and each night every file reader is tried against thousands of damaged files under
  memory-error checkers.
- **Frame, edge to edge on a second press**: F (Blender style: Home) pressed again within 1.5 s with the view where
  the first press left it now fits the outline of what is shown, as it looks from this angle (perspective or
  orthographic), to the free area of the view, with about 1% to spare, instead of halving the margin round the
  bounding sphere. A third press goes back to the normal frame.
- **Build tooling**: Android signature checks of two release tags can run at the same time without cancelling each
  other, and the release script starts one new check when the last one was cancelled.
- **Tool > Geometry** now puts Symmetry (Make Symmetric and Mirror) right under Levels, so a flip no longer needs a
  scroll to the bottom of the long tray. Every control is still there, in the same groups.
- What's New is drawn in the frame the UI library hides its pop-up, and its body is solid from the first frame; a
  brief blink of the whole UI on some Windows first starts is still being traced.
- **Build tooling**: the release script checks What's New and the highlights for unbacked performance figures before
  it stages, and regenerating the CJK UI fonts gives identical files unless the glyph set changed.

### Fixed
- **Android four-finger tap** did nothing (the app already fills an Android screen, so Fullscreen had nothing to
  change): it now toggles Clean view, the 3D view alone, and a second tap brings the panels back. Four fingers may
  land up to a quarter of a second apart (was 0.15 s) and still count as a tap.
- Dynamic topology on a dense, painted head could grow one vertex into a hub of thousands of spokes (a long sliver
  split again and again, each split giving its apex one more spoke, or a dense patch collapsed onto one vertex), and
  every later operation walked that fan: a single Clay or Smooth dab took 3 to 100 seconds on some machines. A split,
  a collapse and a sliver flip no longer grow one vertex past 16 triangles; the other passes reshape the sliver
  instead. On 24 painted-head trajectories the slowest dab went from 18 s to 0.15 s and no fan grew past 16 (#244).
  Reported by @cheteron (#244).
- **Speckled holes in imported models**: a model file whose triangles were wound against their neighbours (or whole
  pieces inside out) showed the background through the surface, and Find problems counted them as inverted triangles.
  Opening or appending an OBJ, glTF, FBX, USD, PLY or STL now turns each connected piece to one winding, closed pieces
  facing outward, as Find problems > Flipped triangles > Fix does (the status line says "Turned N triangles to face
  outward"). Each object is handled on its own: nothing is merged across Parts, no vertex is added or removed. Off in
  Preferences > Interface > Fix triangle winding on import, or `keep_winding` on the open, open_obj and part_append
  commands. **Extract** now winds the patch it copies one way too, so a model that was already open with flipped
  triangles gives a shell without pits, and **Fill Holes** and **Find Problems** say when the pits you see are flipped
  triangles (Fill Holes can't close those; **Flipped triangles > Fix** turns them). Reported by Fenix.
- Quad Remesh lost a short seam that ends inside a UV island (3 edges on the side of a rounded cube, joined to the
  seam round the top): the surface goes on round its tip, so the island stayed one and the new faces on both sides of
  it read the same lip. The remeshed Part (and Blender's **Carry seams and UV maps**, per UV map) now reads each new
  face from its own side of the slit, so a row of new edges is a seam and the UVs are split across it; faces over the
  slit no longer take UVs from both sides (#246). The Blender add-on is version 1.2.0. Reported by @maxyui77.
- **Split Groups** and **Split Parts** keep the Part's glass and shading on every piece (they came out as ordinary
  Parts).
- **Labels on the accent colour**: white text on the light orange of the Classic look was about 2.5:1; the label on
  the accent fill and its hover now reads at least 4.5:1 (WCAG AA) in every look, colour scheme and light or dark
  theme, and the window's Close button when hovered.
- Repeating Voxel Remesh on an unchanged Part (10 to 20 times) slowly smoothed away sharp creases and changed the
  whole wireframe each time, because the voxel grid was laid out from the Part's own bounds, which differ a little
  after every remesh. The grid is now fixed in space (the voxel size on a fixed step (within 1% of what you asked),
  its corner a whole number of voxels), and a new point that lands within a quarter voxel of a point of a surface that
  is itself a remesh result keeps that point, so the surface settles instead of drifting (after 20 passes on a deeply
  creased test sphere: mean drift from the first remesh 0.068 to 0.005 voxel, crease depth lost 0.64 to 0.23 voxel,
  every point kept by the last pass) (#240). Reported by @nino3thd.
- What's New cards of a release with no pictures drew a row of placeholder tiles; they are now words alone, and the
  card is only as tall as they need. The check on the picture files (`ui_whats_new_fresh`) fails when a picture a card
  names does not load.
- The Read more and Try it buttons on the orange had white labels at about 2:1 contrast in the Classic look; the label
  is now whichever of near-black and white reads better on the button and its hover (4.5:1 or better in every look).
- "Memory is tight" showed in the status bar on a blank scene right after a first start: the memory guard counted the
  first run's own measuring as a computer short of memory. It now waits for the measuring and 20 seconds after it;
  real memory pressure after that still steps the tier down.

## [0.15.0] - 2026-11-30

### Added
- **Touch gestures** (Preferences > Input): over the 3D view a two-finger tap undoes, a three-finger tap redoes, a
  four-finger tap toggles fullscreen, and three fingers dragging up or down change the brush Size and left or right
  the Intensity (the drag locks to the way it starts). A tap is short and still, so two-finger pan, pinch and twist
  navigate as before. One switch for each gesture; on by default on Android, off on a desktop touch screen.
- **Append at origin** (Parts > Append > Place at origin): the new Part's bounding-box centre lands on 0, 0, 0 instead
  of beside the visible model on +X; for primitives and **From file...** (a file with several objects is centred as a
  group). Off by default; saved in the preferences. `part_append at_origin=true`.
- **Accumulate** (**Sculpt > Brush**, the action `draw.accumulate`): each brush's own switch, on by default (as
  before). Off, within one stroke a vertex ends no further from where the stroke found it than the strongest single
  dab moved it, so crossings and passes back over the same spot leave one dab's worth; a single pass is shallower too,
  as its own dabs overlap (raise Intensity); the next stroke builds on it again. For Draw, Clay, Inflate, Crease,
  Pinch and Sharp Crease (the checkbox is hidden for the others and for custom brushes). While a stroke runs with
  Accumulate off it holds 20 bytes per vertex (about 0.56 GB on a 28-million-vertex Part), freed when the stroke ends;
  on holds nothing extra. Kept per brush by Save Brush Settings and in the project; not with dynamic topology or on
  micro levels.
- **Frame, tighter on a second press**: F (Blender style: Home) pressed again within 1.5 s with the camera where the
  first press left it frames the same target with about half the margin (5% instead of 10%); a third press returns to
  the normal margin, and so does a press after the view moved. With several Parts in the Classic sculpting keys, F
  twice quickly still frames the whole scene.
- **Face group brush** (Brush picker, Tool > Face Groups, bottom shelf): a stroke gives the triangles under the brush
  a face group, a new group each stroke or the group you picked (Shift+click it on the model, or C over it). Alt+drag
  takes the group you press on back to its neighbour. It respects the mask, hidden parts, symmetry and Front faces
  only, works with Dynamic on and on micro levels (the base triangles), and is one undo step per stroke. The brush
  card and the ring show the group's colour.
- **Glass, water and diamond** (Render > Materials > This Part, `part_glass`): a Part can be see-through.
  **Transmission**, **Index** (presets Water 1.33, Glass 1.5, Diamond 2.42), **Roughness**, **Tint** and **Depth** are
  saved per Part in the project (older files read as ordinary Parts) and are one undo step. The view draws glass Parts
  after the opaque ones, farthest first, each its back faces and then its front faces: the opaque scene behind a Part
  is seen through the view ray bent by its index (screen-space refraction from one copy of the frame, made only while
  a glass Part is on screen; where the bent ray leaves the view the Part shows what is straight behind it), a frosted
  Part blurs it by its roughness, a Fresnel opacity from the index reflects the environment at the edges, and a
  back-face depth pass tints thick glass deeper. Nothing is ray traced; dispersion and caustics are left to the Render
  Bridge. A Part with Adaptive Detail levels is glass like any other. **Edit > Preferences > Performance > Glass
  Refraction** turns the bending off on a slow GPU. glTF export and import carry `KHR_materials_transmission`,
  `KHR_materials_ior` and `KHR_materials_volume` (listed as used, never required); USD export writes the index as
  `ior` on the Part's UsdPreviewSurface and leaves `opacity` at 1 (a cut-out is not glass: set the renderer's
  transmission from the index). Scenes with no glass Part draw exactly as before. A graphics chip that can't make the
  back-face depth target draws the glass clear, one that can't copy the frame shows the scene behind straight, and the
  panel says so.
- **Material Recipes, version 2** (`material_recipe`, Tool > Paint Layers > Material Recipe, Render > Materials > This
  Part > Glass recipe): a recipe can set the Part's own look with a `material` object (`transmission`, `ior`, `tint`,
  `thickness_scale`, `roughness`) beside or instead of its Fill layers, so it needs no texture. Built in: **Clear
  Glass**, **Water**, **Diamond**, **Frosted Glass** (roughness 0.4). Saving a glass Part's recipe writes version 2;
  version 1 files are unchanged and older versions report a version 2 file as from a newer SculptForge.
- **Set local axes from gizmo** (Symmetry > Local): for a head that is already turned (imported turned, or saved by an
  older version), turn the gizmo to match it (Surface, then Alt+drag a rotate ring) and click once; Local symmetry
  then mirrors across the head's own middle. Projects now save where each Part is (its frame), so a turned head keeps
  mirroring right after you reopen it.
- **Micro display toggle**: a **Micro** button in the right shelf (shown while the active Part has a micro level)
  draws the surface under the micro level instead of the micro detail, and back. The level is kept; strokes on a micro
  level wait while it is hidden, with a note in the status line. On by default; not saved with the project.
- **Same key twice as a shortcut** (Preferences > Hotkeys, the >> button beside an action's key): A then A, a double
  tap inside the Two-key window with the key let go between the two presses. A held key (or its repeat) is one press
  and never a double tap, a single A still runs on its own once the window is up when nothing else follows, and the
  same key with other modifiers (A then Shift+A) is still not a sequence. The Hotkeys list says in the key's help when
  a key waits for a two-key shortcut.
- **Paint blend modes** (**Sculpt > Draw & Tablet > Blend**): the Paint brush, and sculpt brushes with Rgb on, mix
  their colour with the colour already there by the same maths as paint layers (Normal as before, Multiply, Screen,
  Overlay, Soft Light, Add, Subtract, Darken, Lighten, Difference), plus Erase. Works on vertex paint, paint layers
  and painted textures. Kept per brush (Save Brush Settings stores it) and in the project; scripts use
  `brush_paint_blend`.
- **Shape pack** (Tool > Parts > Append > Rounded, Hard surface, Curves): rounded box, rounded cylinder, dome, bowl,
  egg, tapered box, prism, star, gear, arch, stairs, I-beam, L-beam, U-channel, threaded rod, coil, knot and chain
  link, each with an outline icon in the menu. Like the first ten, their settings (bevel, teeth, turns, steps,
  thickness...) show in the Parts panel and rebuild the Part until it is sculpted, Low-poly or Dense, along any axis;
  every shape is closed, quads but for cap fans, one face group per logical part. `part_append` / `part_primitive`
  take `count`, `count2` and `amount` for them.
- **Fuse Overlapping Pieces** (Tool > Remesh > Quad Remesh, `qremesh fuse_overlapping=true`): pieces that cross or sit
  inside one another first become one closed surface (their exact boolean union, so the seams stay crisp edges with a
  loop along them; voxels for a piece that isn't closed), then Quad Remesh lays its quads over it, so a kitbash comes
  out as one clean quad shell with no faces inside. Pieces that touch nothing stay separate and are remeshed as
  before. Off by default.
- **Quick Menu view toggles**: the right-click / Space Quick Menu (Classic and SculptForge layout) has **X-Ray**,
  **Cursor** (the brush ring lies on the surface, Preferences > Cursor) and **PBR** (Material > Viewport Shading)
  buttons in the free space under the tiles. Same switches as their menus, one ring as before.
- **Standalone curves, part 3**: **Curve from Edges** (Tool > Geometry > Edges, `curve_from_edges`) makes a Curve Part
  along the selected edges of the active Part's base level, one point on each vertex; a closed edge loop stays a
  closed loop, and a curve whose last point is its first is now smooth through that join. Separate or branching lines
  of edges make one Curve Part each, all one undo step; a single curve is made active. **Fit Smooth** (Tool > Tube >
  Edit, `tube_fit tolerance=`) keeps the fewest points whose smooth curve stays within half a radius of the line now
  and makes the line Smooth. Requested by Hameron and GABO.
- **Tab hides one shelf**: with the cursor over a shelf, <kbd>Tab</kbd> hides only that shelf and leaves the trays and
  the other shelves; elsewhere it hides all as before, and pressing it again brings back what it hid. Saved with the
  layout.
- **Mask Pen** (Ctrl+drag) masks only the side facing you by default: **Front faces only** is on for it, and in **Tool
  > Masking** it shows with Mask Pen picked. Lasso, Rectangle and Circle masks keep theirs off. A new preference
  (`maskPenFrontFaces`), saved once changed.
- **From mask preview** (Face groups): while the pointer is on the From mask button (or Group from Mask on a shelf or
  My Panel), or the button has keyboard focus, the faces it would put in the new group are outlined and tinted on the
  model, the same faces the command takes (a quad counts once, hidden faces are left out; a Micro level shows its base
  faces). The mask itself is blended across each face, so a sharpened mask still shows a soft band: now you can see
  where the border falls before you click. Nothing is drawn or kept once the pointer leaves. Requested by RichardAMcC
  on Discord.
- **Remesh after each stroke** carries a painted texture over (Keep Texture) instead of skipping the Part, and on a
  Part with subdivision levels it asks first (Freeze Levels and Proceed; Cancel is remembered for the Part). Parts
  with sculpt layers are still skipped. The Quick Remesh keys (Shift+R, N held) are unchanged: on in the SculptForge
  layout, a tick in Tool > Remesh in Classic. Requested by a member.

### Changed
- The website's download links name the versioned release files (macOS .dmg, Windows, Linux, the Claude Desktop
  bundles and the Blender add-on) instead of the version-less copies, so a saved file says which version it is. The
  Maya script zip is now `sculptforge_maya-X.Y.Z.zip` (the version-less `sculptforge_maya.zip` stays for fixed links).
  Release assets and the update feed are unchanged.
- **Test flow**: T0 now runs a report-only "slop check" on the lines a branch adds (a function grown past 150 lines, a
  copied 10-line block, a duplicate helper, a TODO without an issue, a new file no test names, a new switch nothing
  reads); it fails nothing yet. `[t0 full]` is also honoured when a branch is tested merged with its base.
- **Windows build**: the compiler's float rules (no fused multiply-adds, no fast-math) were ignored by the Windows
  compiler and now apply, as on Linux and macOS. No change for x86-64 PCs; Windows on ARM results now match the other
  platforms.
- The **Front faces only** tag by the brush cursor shows for about two seconds when the option is switched on, then
  fades, instead of staying on every stroke. The Brush palette still says it is on.
- Strokes with brushes up to 120 px keep at most 25 ms of dab work waiting (was 50 ms) before thinning the queue,
  rising to 50 ms at 240 px: a 25 px brush's lag drops from about 91 to 68 ms on a 28M-triangle scan at the base
  hardware tier (68 to 40 ms on an RTX 3060) with no fewer dabs placed; large brushes keep their dabs and feel as
  before. The hardware profile's "queued stroke work (ms)" setting now takes effect.
- Internal: the edge loop ring walk reports how many topology elements it read (a test hook); no change in behavior.

### Fixed
- Face group colours on a dense model no longer drop it to full detail while you orbit or zoom: the simplified view
  shows the groups too (about 4x faster orbit on a 28M-triangle model), and the exact groups are back as soon as the
  view is still.
- **Brush settings stuck on Smooth's** (Discord): a brush not used yet took the live values of the brush before it, so
  after opening a project saved with Smooth (or starting a session on it) Clay and the others kept Smooth's cursor
  size, falloff, stroke and alpha until Standard (which had its own saved values) was picked. A brush not used yet now
  takes the last other brush's values, or the defaults, never Smooth's; Smooth keeps its own.
- **My generator command** (Generate 3D): a command that exited non-zero was an error even when it had written a valid
  GLB (a script that fails at its very end); the mesh is now imported with a note. A real failure names the exit code
  or signal (not the raw status, 256 for exit 1) and the last line the command wrote to stderr; the last 20 lines go
  to the log.
- Voxel Remesh with Keep Masked at a low Resolution on a dense mesh left a band of thin fan triangles around a finely
  detailed mask: the mask's edge is several times denser than the new polygons, and the strip fanned each new corner
  out to a dozen or more of them, some folded over. The new surface's edge along the mask is now split down to the
  mask's spacing (the new surface stays where it was), so the strip is even. On an 81,920-triangle sphere with a wavy
  mask at Resolution 32, the seam's most-connected vertex has 14 edges (was 39), 3 seam triangles fold (was 258) and
  12 are thin (was 279). Reported by @cheteron (#244).
- **Redo** after undoing **Make Boolean Mesh** (or the Boolean command that makes a Part) brings the made Part back,
  active again with its sources hidden; before, Undo worked but Redo did nothing and Edit > Redo stayed grey.

## [0.14.8] - 2026-11-30

### Changed
- The quit-during-update-check test runs on Windows again: it now quits once its local server has the request, instead
  of at a fixed moment after the click. Test setup only; nothing changes in the app.
- Nothing a user sees: the automatic trademark check runs in seconds instead of minutes (a rerun reads only the files
  that changed), and the Auto UV frame-rate test no longer fails on a busy Windows test machine.

### Fixed
- **Bridge**: sending a model to the other app works again on Windows and macOS: it was written to a misnamed folder
  since 0.11.0. Reported by @infinder (#245)
- Quad Remesh dropped the Part's UV map, so Blender's active UV map was missing after a round trip (a material that
  used it turned pink); the UV map is now carried by island (a new face reads only its own island, no distortion at
  the borders) and the status line says what was kept. The Blender add-on's **Carry seams and UV maps** now transfers
  seams along the old ones instead of multiplying them (15 became 184 on a rounded cube), keeps every UV map's name
  and the active and render map, reads each new face's UVs from its own island (welded by distance, so corners beside
  a seam stay joined instead of falling into small islands), and names any UV map it had to reset or could not carry
  (#246). Reported by @maxyui77.

## [0.14.7] - 2026-11-30

### Added
- Android release builds are signed with a stable key: from this version an update installs in place. Builds from
  before need one more uninstall first (save or export projects before). The certificate fingerprint is in the guide's
  Installing page.

### Changed
- The membership appeal's text is larger and higher-contrast (the headline, the sentence under it, the perks and the
  buttons), and its picture changes from one start to the next: the silver lion, then a community member's sculpt with
  the artist's name on it.
- **I'm already a member** without a completed sign-in (cancelled, declined, no access yet) hides the launch appeal
  and the membership cards for 3 days instead of 30. A longer snooze saved by an earlier version ends within 3 days.
- Nothing a user sees: the automatic near-coplanar Parts test runs in about 10 s instead of 20 s, so it fits the test
  time budget on busy machines.
- UI test harness (src/app/UiTestRender.cpp, tests/render_matrix): a render matrix cell turns the view's ambient
  occlusion and shadows on at 4x multisample and measures how many pixels they darken (a driver whose multisample
  depth reads empty would darken none).
- The network-guard test runs without the area filter, so CI's selective test runs no longer report it as failed ("0
  tests"). Test setup only; nothing changes in the app.
- The nightly GPU render check (every shading mode drawn at 1M triangles) runs with Mesa's driver thread off on D3D12
  (Windows with WSL, Windows on ARM): that driver thread removed the GPU device and crashed inside the driver, so the
  check was red on those machines since it was added.
- Nothing a user sees: the nightly random-action UI test (ui_monkey_many) starts every seed from the same input style
  and brush size and frames the view by its action, so it is green on the PC again.

### Fixed
- After Bake Micro your strokes went to the coarse source Part under the dense baked surface and poked through it as
  bumps. Now the baked Part is the active one and the source is hidden (kept; one Undo brings back the state before
  the bake), and the status line says which: "Baked Micro 4 into 'Sphere baked' (21.0M); 'Sphere' is hidden".
  Sculpting a Part that sits inside a much denser visible Part shows a one-time note naming both.
- Windows Subsystem for Linux: big frames (orbiting a mesh of a million triangles or more) could lose the graphics
  device and crash inside the graphics driver. The app now runs that driver layer (Mesa's OpenGL over D3D12) with its
  own driver thread off; the log and the hardware profile say so. Orbiting is slower there (about 130-145 instead of
  215-260 frames a second on an RTX 3060 under WSL, still far above the display's rate); set GALLIUM_THREAD=1 before
  starting the app to turn that thread back on. Other systems are unchanged.
- **Tool > Face Groups > From mask** (and Ctrl+W) on a quad mesh decided each triangle on its own, so where a
  sharpened mask's border crossed a quad one half joined the group and the border looked like it had added triangles
  along it. A quad now goes in or out as a whole (the average mask of its four corners); triangle meshes still decide
  per triangle. The mesh itself is never changed. Reported by RichardAMcC on Discord.
- A freeze after every stroke while Tool > Geometry was open on a dense Part: Merge by Distance counted the points
  that would merge on the main thread after each stroke (about 0.1 s per 650,000 points), and the panel measured the
  Part and counted its polygons every frame. A big Part is now counted on a worker once it has been still for a
  moment, and the rest is kept until the mesh changes.
- **macOS: Focus Detail**: very dense Micro levels streamed from a `.sfdetail` file (over 300M triangles, or a project
  saved with one) drew nothing on a Mac since 0.12.1: two of their shader programs asked for a vertex colour the Micro
  shader never sends, which Apple's OpenGL refuses to link. They link now, and a check builds every mesh shader
  variant the way Apple's linker does. Reported by Fenix.
- **Quad Remesh on long thin horns**: a model with long, thin, pointed horns (pulled out with Move) no longer sits at
  about 65-70% for minutes: Quad Remesh 2 does such a part with the legacy method, in seconds, keeping the tips (a
  20k-triangle sphere with five horns: 2 min -> 6 s; reported by Fenix). The progress bar no longer jumps back when a
  part is tried again: it moves on, and the status line says "(retry N)".
- **Quad Remesh in Clean view**: its progress shows again. Clean view hides the status bar, the only place the
  percentage showed, so a Quad Remesh started from the Quick Menu there showed no progress at all; the note at the top
  of the 3D view now shows it while it runs, then the result (Quick Remesh, Auto UV and bakes show their status there
  too).
- Setting Size (S), Strength (U) or Falloff (O) with a small brush: the bar with the number no longer covers the ring
  you are tuning. Under 48 px the bar sits just below the ring (above it near the bottom of the screen), the strength
  disc is a light tint, and the inner Falloff ring has a halo and a minimum width, so it still reads on a 10 px ring
  (_wacom).
- Voxel Remesh with Keep Masked on a sparse mesh left a patchwork: the new surface stopped up to half a coarse polygon
  short of the mask's edge (narrow unmasked areas between masked ones stayed coarse or were bridged over), and the
  strip joining the two fanned one coarse corner out to 10-35 thin triangles, some folded over. The cut around the
  masked area now follows the masked triangles themselves (not their nearest corners), a one-triangle slot in the cut
  is filled back, and the masked triangles along the edge are split down to the new polygons' size (their surface
  stays exactly where it was), so the strip is even: on a 1,280-triangle sphere at Resolution 129, 100% of the
  unmasked surface is rebuilt (was 74%), no seam vertex has more than 10 edges (was 35), and no seam triangle folds
  (was 36). Quad Remesh's Keep Masked shares the join and gets the even strip too (a step in its quads along the edge
  is cut back to a diagonal, so the strip no longer folds against it: 1,280-triangle sphere, mask inverted, seam
  valence 26 to 9, folds 18 to 0). Reported by @cheteron (#244).
- **Benchmark** (`--benchmark standard-1b` and the `core-<N>m` scenes with `SF_HW_SIMULATE=floor`): the first run of a
  new install now uses the floor tier's 4 brush threads, like every run after it. It used every thread and read about
  2x faster, so a first run and a later run could not be compared.

### Security
- **FBX import**: damaged FBX files are rejected safely.

## [0.14.6] - 2026-11-29

### Added
- **French and German interface** (`src/app/I18nFrench.cpp`, `I18nGerman.cpp`): every interface string translated like
  Spanish and Japanese (machine translation, native review welcome); Preferences > Interface > Language lists them,
  the first start picks them from the system language (fr, fr-*, de, de-*), tool and brush names stay in English,
  tooltips address you as *vous* / *du*. The guide's Interface chapter says how to report a bad translation.
- **Russian and Korean interface** (Edit > Preferences > Interface > Language, and the welcome's language row). Every
  menu, palette, shelf and message is translated (machine translation, native review welcome); names of tools and
  brushes stay in English. A Russian (ru) or Korean (ko) system language starts SculptForge in it on the first start.
  The command palette finds a command by its Russian or Korean name. Cyrillic comes from the bundled UI font; Korean
  uses a small Hangul subset of Noto Sans CJK KR (SIL OFL).
- **Membership appeal** at every start for anyone who isn't a member: why memberships matter, the price, Become a
  member, Visit the shop and Maybe later, and a share row (Copy share link, Share on X, Share on Bluesky). One click
  closes it (Maybe later, the x or Esc); never mid-stroke, during a job, in the first half hour after a crash, or for
  members. It replaces the first-start membership card, the once-per-version card and the small cards at good moments.
  Nothing is counted or sent.
- **Member key**: I'm already a member (and Preferences > Support) has a field for the member key from the welcome
  mail, for members without a GitHub account. A genuine key thanks you by your member code and turns every membership
  ask off on that computer; it is checked on the computer, with nothing sent, and checked again at each start.
- **Carry seams and UV maps** in the Blender add-on (SculptForge tab and add-on preferences, off by default; add-on
  1.1.0): when a topology change rebuilds the Blender mesh (Add Level, remesh, Quad Remesh, Subdivide), the seams and
  the UV maps other than the active one are copied onto the new faces from the closest point of the old surface
  instead of being reset. Transferred UVs can stretch or split across new edges, and seams follow the new edges only
  roughly; off, the mesh is rebuilt exactly as before.
- **Hover and focus rings**: a soft ring follows the pointer over buttons, sliders and boxes (Preferences > Interface
  > Look > Outlines sets how loud). Alt-dragging a control that sits right of another into My Panel takes just that
  control.
- **French and German** Remesh: the Use Vertex Paint checkbox reads in full beside Symmetry (French "Peinture
  sommets", German "Mit Vertex-Malen").
- **Portuguese (Brasil) stroke popup tile**: the shelf tile for the stroke popup keeps its label on narrow windows.
- **Italian and Brazilian Portuguese polish**: labels that shared one word now read apart (Italian Rotate/Turn,
  Levels/Layers, Bend/Crease; Portuguese Squash/Flatten), the Portuguese stroke popup tile shows its label, and the
  first-run language bar wraps its English line instead of cutting it off.
- **Italian and Brazilian Portuguese interface** (Edit > Preferences > Interface > Language, and the welcome's
  language row). Every menu, palette, shelf and message is translated (machine translation, native review welcome);
  names of tools and brushes stay in English. An Italian or Portuguese (pt, pt-BR, pt-PT) system language starts
  SculptForge in it on the first start. The command palette finds a command by its Italian or Portuguese name.

### Changed
- The Android app follows the desktop's membership rules. A build switch (SCULPTFORGE_EXTERNAL_PAYMENT_LINKS, on by
  default) turns every membership ask and payment link off for app-store builds.
- **I'm already a member** without a sign-in (cancelled, or the account isn't on the member list yet) now hides
  membership asks for 30 days instead of three months.
- Nothing a user sees: four automatic tests now pass on the Windows test machines (a line-ending difference, a thread
  that started late on a busy machine, a quit-during-download test that can't start a download on the Windows test
  machines (Linux and macOS only for now), and a panel that took longer than 10 s to settle).

### Fixed
- Android APKs missing from a release when Maven Central answered the build machine with errors: the build now starts
  from the last saved Gradle downloads, fetches dependencies in a separate step that asks again after a pause, and
  saves them even when the build fails.
- A panel in a window of its own: dragging its scroll bar (or a slider) with a pen held the item but did not move it,
  because the pen's position was put back on the system cursor every frame. The window now keeps the pointer on the
  pen. Reported by Tpqz_ on Discord.
- On a touch screen or with a pen, dragging the light ball (Render > Materials > Light) or a colour field slowly could
  freeze after half a second and open the Add to My Panel / shelf menu over the drag, as the sliders did. A press on
  the light ball and on the colour square and hue strip is now always a drag.
- Quitting while an update check, a member sign-in or an update's download was still waiting on the network could
  crash on the way out (the request kept running into the program's exit cleanup). Those requests are now cancelled
  and waited for, two seconds at most, before SculptForge closes.
- A faint cavity-shading seam along cluster borders after a stroke: a vertex that sits in two clusters now carries the
  same cavity shading in both (the stroke's upload re-sent neighbours of the touched vertices with a stale value).
- a red "Programmer error: 2 visible items with conflicting ID!" message appearing over the Brush panel while a custom
  brush's "Edit recipe" section was open (Front faces only was in the panel and in the recipe), and over the "Paint
  into: Vertex | Texture" switch when two paint panels share a tray. Each now has its own scope, and the interface's
  internal debug messages are shown only in developer builds and tests, never in a release. Reported by Tpqz_ on
  Discord.
- Local symmetry follows a Part you have turned: rotating the whole Part (the Gizmo or the transform command) now
  turns its mirror planes and radial axis with it, so a turned head mirrors onto the matching feature for sculpt,
  mask, paint, face-group strokes and masked-transform poses. Mirror (Tool > Reshape) flips those axes with the Part.
  Reset local axes (under Local in Symmetry) puts the planes back on the world axes.
- Mirror (Tool > Geometry > Symmetry) can flip the visible Parts together, so the Eyes follow a head you mirror
  instead of staying behind. The new choice beside the axes, This Part (the default, as before) or Visible Parts,
  flips every shown Part about the same plane in one undo step; a hint under it points to Visible Parts when the Part
  has linked copies, shares a folder, or has other Parts inside it (the Eyes of a head). Scripts and AI tools get
  `mirror parts=active|visible|all` (active as before).
- A masked Gizmo move, turn or scale with symmetry on now mirrors per side even when the pivot sits on the mirror
  plane: mask the head, leave the jaw free on both sides and drag, and each half of the jaw moves its own mirrored way
  instead of the far half being pulled along. Points on the plane only slide along it, so the middle never tears. The
  side you drag toward (or the side of the ring you grab) leads.
- The Gizmo's Falloff no longer eats small free areas: it reaches at most half of each unmasked area, so an eye or a
  thin strip of jaw still moves all the way in its middle at 50%. Large areas bend exactly as before.
- On a touch screen or with a pen, dragging a slider (Exposure, Roughness, Metallic and the rest) could freeze after
  half a second and open the Add to My Panel / shelf menu over the drag. A touch on a slider is now always a drag; the
  long-press menu is for buttons, boxes and section titles.
- **Wireframe** with near-coplanar Parts (a garment, a Shell, Drape or a Duplicate 0.5-2% off the body): the Parts
  fought at rest while the wireframe was on. The wire lines now come toward the eye by a slope-aware bias (half a
  pixel of the surface's depth slope, from the vertex normal and the view) instead of every Part's fill stepping back,
  so the lines still win over their own surface and the Parts keep their order; silhouettes of thin forms look as
  before.

### Security
- **Image files**: a damaged PNG whose first image-data chunk is empty is now read safely (found by the new nightly
  file-reader fuzz).
- **PLY import**: PLY splat files with missing or damaged columns now open safely.
- **File reading**: a damaged USDZ or project file whose last archive entry has an empty name is now read safely
  (found by the new nightly file-reader fuzz).

## [0.14.5] - 2026-11-28

### Added
- **Quick Menu in the Classic layout**: the Quick Menu's last row (Quick Remesh, Quad Remesh, Remove Hidden) is no
  longer SculptForge-layout only; the same commands, undo steps and dialogs in both layouts. The **Quick Remesh**
  button works in Classic even with the Quick Remesh keys off (Tool > Remesh > Quick Remesh), which stays the switch
  for Shift+R and N.
- **Controller buttons** (Edit > Preferences > Hotkeys, Input > Controller): a game controller's buttons and triggers,
  and the SpaceMouse's buttons, bind to any action the way keys do (click the controller button beside the action,
  press the button; Esc cancels, Backspace clears). The action runs on the press; a pie menu, the Quick Menu and the
  Stroke popup follow the button as they follow a key (hold, point, let go; or tap and click), in Clean view as well.
  Plug and unplug while running; buttons only, no sticks or rumble; nothing changes without a controller.
- **Each blur widens** (Tool > Masking, next to Passes): consecutive Blur clicks (the button or Ctrl+click on the
  model) on the same mask reach this many times further each click (1x to 3x; default 1x, so every click blurs the
  same as before). The chain ends when the mask changes by anything but a blur, after an undo, or after about 2
  seconds without a click. Dense Parts cap the reach so each click stays quick. Every click is still one undo step.
- **Quad Remesh Target steps**: the 50% and 200% buttons act on the Target Quads value itself (halve, double), so
  repeated clicks keep going; the first click, before the Target has been set, starts from the Part's polygon count as
  before. The target stops at 100 and 2,000,000 with a note in the status line. 100% still sets it to the Part's
  polygon count.
- **See-through** (Parts panel, View > Render): X-Ray's strength, 0-100% (default 70%, the look X-Ray always had).
  Display only: never the Part or an export; brushes, masks and picking work on the visible front surface. Saved with
  the project (the X-Ray state too). A lone Part now draws only its nearest back and front faces, so a dense Part
  reads as a clean ghost. The `xray` command takes `strength`.

### Changed
- **Developer tooling**: the pre-merge test run builds once and splits the tests over several runners by measured
  duration, so a full run takes about 8 to 20 minutes instead of 40 to 60.
- **Test flow**: T0 and the test suite now refuse production code that reads what only the interface test hook
  collects (it is off in a normal run, so such a guard passes the UI tests and does nothing for people);
  `docs/testing-flow.md` has the rule.
- UI test harness (src/app/UiTestRender.cpp, tools/test): the render matrix's splat pre-pass check compares the colour
  channels only (one pixel's opacity wobbles by up to 4 between identical draws on OpenGL over D3D12, the colour never
  by more than 1), and a test that passed on its retry is listed with the line it failed on.

### Fixed
- **Fast Navigation seemed to stay on after turning it off** (GitHub #184, thanks @HG4Science): View > Turbo,
  remembered on the computer, draws the lighter view (no antialiasing, 75% resolution) while the view moves, whatever
  Fast Navigation says. The Fast Navigation row now says so while Turbo is on, with a **Turn Turbo off** button; its
  help and the status line name Turbo.
- **Saving & Layouts**: a member who tried to get their custom interface back ended up resetting it. The page is
  grouped into **My layout** (**Save my layout**, **Restore my saved layout** with the save time, greyed with "Nothing
  saved yet" until you have saved one), **Share** (**Export layout file...**, **Import layout file...**) and **Start
  over** (**Reset panels and shelves**, **Reset layout and shortcuts**, **Reset panel windows**). Each reset asks
  "This replaces your current layout. Your current one is kept as a backup." and writes the backup
  (`ui.reset-backup.json`) before it changes anything, and **Undo last reset** restores exactly that: layout,
  shortcuts, radial menus and panel windows, also after a restart. Pressing Reset twice keeps the first backup.
  **Restore my saved layout** and **Import layout file...** keep what they replace too. Commands and shortcut bindings
  keep their ids.
- **Project Detail** (Part > Project Detail): a vertex next to a crevice could jump across to the opposite wall (the
  nearest hit along its normal faced the other way), and the vertices of a plate border that reached a neighbouring
  plate frayed into hair-like fins; Mean averaged the two walls and was worse. A hit now counts only when its surface
  faces the way the vertex does, a vertex whose offset differs from its neighbours' median by more than two edge
  lengths takes that median instead, and a vertex whose nearest source point lies more than 45 degrees off its normal
  follows its neighbours instead of collapsing onto that point (many vertices of a concave pocket shared one, a
  star-shaped pinch). On a 7.6M-triangle test sculpt the spiked vertices at the default Dist go from 2477 to 0.
- **Tool > Reshape > Stack**: the Repeat, Remove, Apply Selected, Apply and Reset buttons moved down as the step list
  grew, out from under the pen. They now stay in one place at the top of the section (greyed while there is nothing to
  act on) and the step list scrolls in its own area below them, in both layouts.
- **Brush size slider**: the app no longer closes when the typed number of a slider (double-click it to type an exact
  value) was opened while Alt was held over a palette and then Alt was let go (#184, thanks @HG4Science for the crash
  log). ImGui keeps no text for a read-only field and then read that missing text; such a field now closes instead,
  and the Alt check that closes it runs for everyone, not only in UI tests. The same sequence of Remove Above, Micro
  divide, strokes and Undo / Redo is covered by a new test and runs clean.
- **Voxel Remesh left a dotted rim along the edge of a deep crease** (#240). Where a crease was cut deep with repeated
  Crease strokes, the remesh at Resolution 752 put a line of extra voxels along its edge: points that stood out from
  the original as small bumps in a row. A voxel next to the surface that the sign test counted as inside while the
  triangle under it faced out is now turned out. On the test box with a deep crease, points more than 0.7 voxel off
  the original along the crease went from 159 to 0 (more than a voxel: 19 to 0). The rim is a short, faint dashed line
  now, not a row of dots, and the one-voxel grain along a very sharp crease stays; that is the Resolution's own grain.
  Reported by @nino3thd.
- **Voxel Remesh filled narrow creases and left speckled bits along them** (#240). On a sculpt with deep, narrow
  creases (face wrinkles, eye bags, nasolabial folds, especially a decimated mesh), the remesh rebuilt a crease only
  down to where its two walls came within about four voxels of each other, then filled the rest and left stray sheets
  and one-voxel bits along it, at any Resolution. The remesh now follows the crease on down to where it is under a
  voxel wide. On a test slab with V-shaped creases 24 voxels deep it now reaches the tip at Resolution 200 (it stopped
  4 to 24 voxels short before) and makes one clean surface (it left up to 85 loose pieces), and a smooth or bumpy
  surface comes out as before. With the crease cleaning of 0.14.1, the test sphere with creases 1.6 voxels wide at the
  default Resolution (200) measures: depth variation along the crease 40% lower than without the cleaning, its sides
  tilted 44 to 24 degrees off, its cross-section 41% closer to the original. Where two sides of a crease or a closed
  lip line touch, the surface is now two sheets instead of one pinched seam (the starter head at Resolution 200 and
  400 had 20 and 6 pinched edges, now none), and the loose voxels that seam used to hide along a rim are dropped: on a
  head with deep creases at Resolution 752, points of the result more than a voxel off the original along the face
  went from 1311 to 368. Reported by @nino3thd.

## [0.14.4] - 2026-11-27

### Fixed
- **Micro levels: both sides of a stroke show while you sculpt**. When a stroke changed more patches per frame than
  the shading budget takes, the budget always went to the same patches first, so with X symmetry one side showed live
  and the other only once you lifted the pen. The budget now moves through the changed patches in turn, so every one
  is shaded within a few frames and both sides update together; the total shading per frame is the same. Reported by
  @HG4Science.
- Monochrome: the Command palette's frame and highlighted row, the shortcut boxes, the radial menu's highlight, the
  corner gizmo's hover dot, the guide's search highlight and selected text in a field were still orange. They take the
  white accent now, and the Library's selected page button keeps a light fill when hovered so its dark text reads.

## [0.14.3] - 2026-11-27

### Added
- **Update check on Android**: once a day at most, the sideloaded APK fetches latest.json from sculptforge.app (then
  its GitHub copy), the same file as the desktop app: no query, no ids, nothing about you or the device. A newer
  version shows the update banner with a link to the download page (the APK is not installed from the app). Off with
  **Edit > Preferences > Updates** or the welcome window's switch. Needs Android's `INTERNET` permission, the only
  one. Store builds can leave it out (`SCULPTFORGE_ANDROID_UPDATE_CHECK=OFF`).
- **Clean view** (View > Clean view, Shift+F11, rebindable): goes fullscreen and hides the menu bar, shelves, trays,
  floating windows and status bar so only the 3D view is on screen; a 2 second note names the key. Sculpting,
  navigation, the brush ring and the right-click menu keep working. The key again, or Esc once nothing else uses it,
  leaves and restores the window and layout exactly.
- **Paint > Layers** (the Color palette in the Classic layout): the Part's paint (or texture) layers in a compact
  list, above the material channels: select a layer, show or hide it, set its blend mode and opacity, add a layer. It
  is the same stack as Tool > Paint Layers (same data, order and undo). Opens and closes, remembered; in the Classic
  layout it appears with Show newer menu rows.
- Windows: Focus Detail streams very dense Micro levels from a .sfdetail file beside the project, as on Linux and
  macOS: full detail loads where you look and sculpt, saves write only what changed.
- **Add HDRI...** in the PBR view's Environment list: pick a `.hdr` or `.exr` file of your own once and it is listed
  and remembered (by its path; the file is not copied). A file that goes missing greys its entry out instead of
  failing, and **Remove from list** takes it out again. Images up to 8192 x 4096 are read, and `.exr` files must be
  uncompressed.
- **Environment: Fixed in the world / Follows the view** (Material > Viewport Shading): fixed in the world (as before)
  the environment's highlights and background stay where they are while you orbit; following the view they stay still
  on screen while the model turns, as the Lit Sphere view does (the lights you add already follow the view). The
  Rotation slider works in both, and the choice is saved with the project.
- **Monochrome** colour scheme for Forge Terminal (Preferences > Interface > Look > Colours, next to Neutral): every
  panel, text and accent colour is a pure grey and the accent is white, so the current tool, the switches that are on,
  the focus and selected text read by lightness (7:1 or better against idle controls). Deletes and errors keep their
  red; masks, face groups and paint stay coloured. The Library's active tab underline and page buttons, the Packs
  notes, the Mask icons and the Lazy Stroke dot are white too. `ui_look scheme=monochrome`. The default is unchanged.
- **Wax and Oil Stain Material Recipes** (Tool > Paint Layers > Material Recipe): Wax is a warm, semi-glossy body
  whose roughness varies, with a soft uneven build-up (height) and glossier edges; SculptForge renders no
  translucency, so thin parts and edges get a lighter, warmer tint as a stand-in. Oil Stain lays patches of darker,
  more saturated amber with a soft edge, glossy in the middle and rougher toward the rim. Both are Fill layers you can
  edit, and they work with `material_recipe name=wax` / `name=oil_stain`.
- **What's New membership line**: after an update, What's New's footer carries one quiet line (no price) and a link to
  the membership page (utm_campaign=whats-new, never a checkout). It is this version's one ask, so the start-up note
  does not also show; Close ends it. Not shown to members, Studio builds, with update checks off, in tests, or in the
  Android APK.
- **Show hidden selection** (Tool > Polygon): the selection on the far side of the surface is drawn dimmer and thinner
  than the visible part, so you can see what is selected without orbiting. The visible selection looks as before,
  unselected elements behind the surface stay hidden. On by default; saved in the preferences.
- Focus Detail on very dense Micro levels keeps up while you sculpt and orbit: after a stroke or a camera move the
  detail you left goes back to its coarse form in parallel and in small batches that fit the frame, instead of one
  long frame, so the pause after a big brush is gone.

### Changed
- **Windows builds** are made with clang-cl 20.1.8 instead of MSVC. The heavy brush and mesh loops run faster on the
  same hardware; strokes produce the same results (no fused multiply-adds, no fast-math), and the installer, zip and
  signing steps are unchanged.
- The Android APKs (arm64-v8a for phones and tablets, x86_64 for emulators) are attached to each public release too,
  with SHA256SUMS-android.txt; members still get them first on their own release. The release script counts the files
  on both releases and stops with an error if one is missing.
- Guide: the Android early build is free for everyone, installed from the public latest release; the
  members-repository step is gone. Early builds as a membership perk now read "the next version before everyone else".
- Polygon mode, Extrude **Inset** is a fraction of the selected region's narrowest width (per separate region; same 0
  to 0.25 range, same `inset` parameter for poly_op and MCP) instead of a fraction of the Part's size, so 0.1 takes a
  tenth off each side of one cell of a grid and the cap no longer collapses into a stub. Scripts that passed a larger
  inset for big regions get proportionally more inset on small cells and less on large regions.
- The membership card no longer says early builds are "like SculptForge for Android today" (Android is free for
  everyone). Its Member perks now read what members get today: one Member Request a month built first, the monthly
  feature vote, the members' channel on Discord and your name in the credits. The Become a member button opens the
  membership page (both prices, the terms) instead of the checkout, and the small update card says the same.
  Translated in all interface languages.
- **Third-party notices**: Help > About names every library, font, icon set and data set SculptForge ships (the Lucide
  icons, the Noto Sans CJK fonts, the face template, the starter meshes, the environment maps, the plugin runtime and
  the Python runtime were missing). The Android app now carries the licence and the full notices inside the app: the
  About buttons open them offline.
- **Third-party notices** (installed with the app): the notices file now holds the licence texts of the libraries
  inside the bundled Python (OpenSSL, SQLite, expat, libffi, zlib, bzip2, xz, mpdecimal, libedit, ncurses, libuuid,
  Berkeley DB), and `CRATE_NOTICES.md` beside it holds those of the Rust crates inside the plugin runtime. The logging
  library's notice no longer carries another project's copyright line.

### Fixed
- The Android APK build no longer fails when Maven Central refuses the CI runner's dependency downloads (the 0.14.1
  and 0.14.2 members' releases came out without APKs until the job was rerun): the Gradle dependencies are cached,
  resolution is retried, and a release that still ends up without its APKs now stops the release script with an error.
- Focus Detail files saved on Linux open on Windows and macOS too (every platform reads every detail file).
- EXR files with damaged headers are rejected safely.
- Polygon mode, Bevel with Faces picked bevelled every edge inside the selection (one side of a 4x4 cage box turned
  into a waffle, all faces into a mess). It now bevels the selection's border only; a selection with no border (all
  faces of a closed Part) bevels the sharp edges (over 30 degrees), so a gridded box rounds its 12 box edges. A smooth
  Part with everything selected says there is no edge to round.
- **A shape or modifier left latched from the stroke popup broke the Gizmo and the next Ctrl+Shift drag** (macOS
  report, artist-qa): after Cut Line (or Select, Mask, Smooth) was latched from the stroke popup, switching to the
  Gizmo left it on, so a drag on a handle moved nothing and on release cut the Part. Choosing the Gizmo (any mode) or
  another tool that takes the drags now ends the latch, and a handle drag never cuts, selects or masks. One Esc ends a
  latch even while it closes the popup (G or a click beside it closes the popup and keeps the latch), and with a Cut
  Polyline latched one Esc drops its points and ends the latch (Enter only finishes the polyline). A Cut Line used
  through the popup no longer stays on the Ctrl+Shift drag: ending the latch brings back the shape the Visibility and
  Cut panels had, Select Rectangle at first, and a shape picked on a panel meanwhile stays.
- **A latched shape could not be switched off** (macOS report, all systems): after Cut Line, Lasso or Rectangle (Mask,
  Select or Cut) was picked in the stroke popup, plain drags kept using it, and the tool panel's shape buttons only
  changed the shape and never ended it. Esc now ends a latch (Smooth, Mask, Select or a shape), the panel button of
  the latched shape ends it, and a label stays in the corner of the canvas while one is on.
- **Remove Hidden** (Tool > Visibility) and some 45 other controls (Show all, Invert visible, Delete masked, the Face
  Groups buttons, the Masking sliders, the Parts buttons, Fill, Cavity, the colour picker, the LOD and Unreal export
  controls, Autosave, the hint switches and more) could not be added to a shelf or My Panel. They can now; a shelf
  copy of Remove Hidden does the same as the button, undo included. A UI test (`shelf_every_control`) now opens every
  palette and fails on any control that cannot be added, so a new one cannot slip through; the few left out on purpose
  (lists, text boxes, presets, menu rows) are listed with their reasons.
- Holding **Alt** and clicking a text box in a palette (for example Tool > Selection Sets > Set name) closed the app
  when Alt was let go; the box now just closes.
- **A Threads setting above 16 capped at a stale count** (#184, thanks @HG4Science): the computer's thread count saved
  in the hardware profile was trusted over the live one, so a profile written while the app was limited (a restricted
  start, a container, a copied profile) held **Preferences > Performance > Threads** at that count for good. The count
  is now read again at every start, and on Windows it covers every processor group.
- **Voxel Remesh: vertex paint edges came out in blocks** when the new surface is denser than the old one, because
  each new vertex copied the colour of the nearest old vertex. When the new surface has more triangles than the old
  one, each new vertex now takes the colour at the closest point of the old surface, interpolated across its triangle
  (a denser Part keeps the nearest-vertex copy, which needs no extra memory). When the result has fewer vertices than
  the Part had, the status line says that paint finer than the new vertices is softened and that a higher Resolution
  keeps it. Reported by a member.

## [0.14.2] - 2026-11-26

### Added
- **`sculptforge --version`** prints the version and exits; a developer's build adds the commit it was built at
  ("0.13.14 dev 1a2b3c4").
- **Touch way to add shelf and My Panel items**: hold a finger or the pen still on any control, button or section
  title for half a second (a ring shows it took) and, as it lifts, a one-level menu offers **Add to My Panel** and the
  four shelves; the item lands where an Alt-drop at the end would put it. A mouse's right-click opens the same menu on
  a control with no menu of its own. A slider held this way does not move, and a quick tap on one still sets it.
- **Stop at mesh depth** (Brush > Edit recipe, pinching carve brushes; Classic shows it with Show newer menu rows): on
  by default; untick it to cut on, as before. With Dynamic on the groove keeps deepening (it adds the triangles it
  needs) and only its pinch stops.

### Changed
- A developer's build shows the commit it was compiled at, not the one it was configured at, so an incremental rebuild
  after a commit no longer shows the previous commit in the title bar.
- **Release tooling**: a release's staging holds `main` until its promote has finished, so site pushes and the merge
  queue cannot move it between the two; the merge queue judges a CI run only once it has finished, and retries a watch
  that errors mid-run instead of reading it as red.
- **Navigation bindings**: while a hold key is bound, the status bar keeps the HOLD TO ORBIT, PAN or ZOOM label's
  place free when the bar is wide enough, so no item moves when the key goes down; in a narrower bar the label shows
  in place of the status text while the key is held. No item ever moves or drops.
- `SF_STROKE_LOG=1` (start SculptForge with it set) now gives each stroke batch, commit and stroke end the time it
  happened (and on Linux the CPU core it ran on), and marks the batches that run after the pen lifts (catch-up,
  finalize). On Linux with a CPU that has efficiency cores, a slow release then shows whether its last batches ran on
  one.

### Fixed
- Pinching carve brushes (Crease Line, Engrave, Fold Valley, Panel Groove, Scratches, Check Split, Board Gap): ten
  up-and-down passes over one line, with Mirror X on or off and Contact facing on or off, left serrated, sawtooth
  walls inside the groove (its walls squeezed past the mesh's own triangle rows). The groove now stops deepening and
  tightening at about a brush radius and a quarter under its rim, and a stroke on the mirror plane is one dab instead
  of two done one after the other. The first passes dig as before.
- Dynamic topology no longer erases a Part's painted texture. The remesh runs exactly as on a Part without UVs;
  afterwards every triangle it changed takes its UVs from the surface as it was before the dab (closest point, one
  chart per triangle, drawn in where it would sample outside the painted area), so the paint stays in place, no white
  specks appear where big brushes simplify a painted head, and Undo restores the UVs exactly.
- **Group visible / Ctrl+W**: after hiding part of an ungrouped mesh, Group from Mask with nothing masked now makes
  the visible part its own face group. It kept group 0, the same group the hidden faces have, so nothing changed. A
  fully visible mesh and an already grouped mesh behave as before.
- **A modifier key held down after the system took its release** (macOS first, also Windows): when a native menu or
  another window took the key-up of Shift, Ctrl/Cmd or Alt, the app kept it held. The held keys are now compared with
  the system's own state every frame while one is down and when the window gains or loses focus; a key the system says
  is up is released. Linux has no system query: the window system already tells SDL.
- **macOS: Cmd+W also asked to close the window, Cmd+H also hid the app.** SDL's menu bound Close (Cmd+W), Minimize
  (Cmd+M) and Hide (Cmd+H) and ran them after the app had used the key (Cmd is Ctrl here): Group from Mask also opened
  the save and quit prompt, View Mask also hid SculptForge. The menu items stay, without those keys.
- **The surface lagging a second or two behind the brush on a dense Micro level** (#184, thanks @HG4Science): each dab
  re-shaded every patch within reach of the brush, not just the ones it changed. With an alpha (whose square reaches
  well past what it moves) that was more than twice the work, and the shading fell behind the stroke. A dab now
  re-shades only what it changed and the patches next to it.
- **A stroke on a Micro level showing only when released** (#184, thanks @HG4Science): on a level that isn't streamed
  (Micro 3 on a 2.6M base, for one), each frame shaded fewer patches than its dabs changed, and the surface behind the
  brush kept its old shading until you let go. On computers at the High or Extreme hardware tier every frame now
  shades what it changed, so the stroke shows as you draw. On the Essential and Standard tiers that cost a fifth to a
  third of the stroke's frame rate, so there the shading still follows the stroke and catches up when you release,
  with the smaller per-dab shading above.

## [0.14.1] - 2026-11-25

### Added
- **Tool > Cloth**: the Cloth brush's settings (mode, fabric, gravity, reach, steps, soft body, collisions) and Drape
  (fabric, units per metre, pins, Simulate) in one section with a line on what each part does. Brush > Cloth and Tool
  > Drape get a **Cloth settings...** link to it; the controls are the same ones, so all three agree. In the Classic
  layout it is a newer row: on with **Show newer menu rows**. Requested by Hameron. **Wind for Drape** (Tool > Drape
  and Tool > Cloth): a wind speed in m/s, where it blows toward (a heading, or **From view**), its lift and **Gusts**;
  the wind pushes on the cloth's face and skims along its edge, and all of it can change while the simulation runs. In
  gusts the cloth ripples on until Keep. The cloth_drape command takes wind, heading, lift and gusts. Requested by
  members.
- **One-click update on macOS** (update banner > **Update**): the Mac app downloads the release's disk image from
  SculptForge's GitHub releases to `~/Library/Caches/SculptForge/updates`, checks the download arrived intact (its
  checksum must match the release's checksum list), copies the app out of it beside the current one, runs macOS's code
  signature check (`codesign --verify --deep --strict`), and swaps the bundles in one step on **Restart now** (or at
  quit with **Later**). The old bundle is kept as `SculptForge.app.old` until the new version has started once, and
  put back when it doesn't start. No administrator password is ever asked for. Homebrew installs keep their `brew
  upgrade` line. `SF_UPDATE_DRY_RUN=1` runs every check and replaces nothing. The in-app swap is offered on a Mac only
  once the update feed says so (`"self_update": {"macos": true}` in latest.json; anything else keeps the Download
  link): it is switched on for everyone after the first swap has been tested on a real Mac against a public release.
- **My Panel**: single controls (Edit > My Panel; requested by Hameron and ebarranco on Discord). Hold Alt and drag a
  slider, checkbox, choice or readout from any palette into My Panel, Classic or Streamlined setup: it is the
  palette's own control, live, so a change in My Panel is a change everywhere. Alt+drag to reorder, drag out or
  right-click to remove, saved with the layout. A control its palette shows only sometimes (the Levels line of a Part
  without levels) shows as its dim name until it is back. While Alt is held a slider is picked up, not changed. The
  triangle count (Tool) and the Levels line (Tool > Geometry) can be pointed at with Ctrl for help, and dragged, like
  any control. The floating My Panel (its key) is now as tall as what it holds, up to 70 % of the view, instead of a
  fixed tall window.
- **Navigation bindings** (Edit > Preferences > Navigation): one place for the camera's bindings, for left-handed and
  tablet users who navigate from the hand on the keyboard. **Hold to orbit**, **Hold to pan** and **Hold to zoom** are
  actions with no key by default: give one a key (there, in Hotkeys, or Ctrl+Alt+click) and, while it is held, a drag
  anywhere on the canvas with any mouse button or the pen's tip is that camera move and never a stroke; the drag goes
  on to the button's release. Each move can also take a drag gesture of its own (Left, Middle or Right with Ctrl,
  Shift or Alt), checked before the key style's gestures; the left button needs a modifier. The panel lists the view
  keys (Frame, Reset view, the orbit, pan and zoom step keys) and the pen's side buttons, where **Zoom view** joins
  Rotate view and Pan view (Preferences > Tablet has it too). A hold key another action also has, two moves with the
  same gesture, or a gesture the key style already uses show a warning naming the other meaning; **Navigation
  defaults** puts all of it back. While a hold key is down a label (HOLD TO ORBIT, PAN or ZOOM) shows in the status
  bar where Camera locked does, and the warning lines and gesture names are translated. Everything saves itself; every
  key style's defaults are unchanged. Requested by Fenix and other members on Discord.
- **Primitive settings** (Tool > Parts): a Part from **Append** (Sphere, Cube, Plane, Cylinder, Cone, Torus, Capsule,
  the new **Pipe**, Icosphere, Quad Sphere) keeps its settings editable below the Parts list for as long as it is
  still the generated mesh: Segments (cells or subdivisions for cubes, planes and spheres), Rings, Cap rings (0 = open
  ends), Quad caps (an all-quad cap with no pole), Radius, a second radius (a cone's top, a torus's tube, a pipe's
  inside), Height and Axis (Y, X or Z), plus Low-poly and Dense presets. Each change rebuilds the Part as one undo
  step. Sculpting, remeshing or editing faces turns it into an ordinary mesh; undo brings the settings back, and
  moving the whole Part with the Gizmo keeps them. Saved in projects. Appended primitives are unchanged by default;
  the **Low-poly (Polygon mode)** switch at the top of the Append menu (a saved preference) gives 12-segment, 1-ring
  cages with quad caps instead, the clean quads polygon modelling starts from. Commands: `part_append` takes
  `low_poly=`, `segments=`, `rings=`, `caps=`, `quad_caps=`, `radius=`, `radius2=`, `height=`; `part_primitive`
  changes them later. In the Classic layout the Primitive group shows with **Preferences > Interface > Show newer menu
  rows** (Classic keeps its old rows unless asked). Requested by members.
- **Solidify** (Tool > Parts > Extract, beside Make Shell): gives a flat, single-sided Part thickness in place: a copy
  of the surface pushed along the normals becomes the back, a rim of quads joins the two along every open edge, and
  the result is one closed mesh. Thickness is a fraction of the Part's size (negative grows in front; Centred puts
  half each way). Face groups, UVs and paint stay on both sides; the rim gets a new face group. Pairs with Extract's
  Thickness 0: extract the flat surface first, give it thickness later. Command: `solidify thickness= both=`. In the
  Classic layout the rows show with **Preferences > Interface > Show newer menu rows**. Requested by members.
- **Keep Face Groups** (Tool > Remesh, beside Keep Masked; off by default): Voxel Remesh carries the Part's face
  groups onto the new surface. Each new polygon takes the group of the original surface nearest its centre, stray
  polygons along a border take their neighbours' group, so borders stay hard lines (stepped at the voxel size). Quick
  Remesh and Remesh after each stroke follow the checkbox; command `remesh keep_groups=true`. Requested by a Founding
  Member.
- **Refresh the topology under the brush**: with Quick Remesh on, hold <kbd>N</kbd> (the Quick Remesh drag key) and
  drag on the model to remesh only the stretched triangles under the brush at the Part's detail (dynamic topology's
  edge length when it is on, else the Part's own typical edge), as you drag, with no dialog. Edges are split and the
  new points relaxed along the surface; nothing is moved and nothing finer is coarsened. Masks, hidden faces, face
  group borders and symmetry are respected as in dynamic topology. One undo step per drag. On the background
  <kbd>N</kbd> remeshes the whole Part as before. Requested by members (a Founding Member and Rand_gogh).
- **Lights** (Material > Light > Lights, `lights` command): up to four directional lights on top of the material's
  light or the PBR environment. Add a **Key** (warm, from the upper left; it casts the view's shadows), a **Fill**
  (cool and soft, from the right) or a **Rim** (from behind, along the silhouette), then drag each one's direction on
  its own pad (past the edge of the ball sends a light round the back), pick its colour and intensity, and tick which
  one casts the shadows (Shadows & AO). In the PBR view they light the material channels with their roughness and
  metallic; in the Lit Sphere and studio views they add to the material. None by default, so the view draws as before
  until you add one; saved in the project. Requested by members.
- **Shadow strength** (Material > Viewport Shading and Preferences > Display, under Shadows & AO): how dark the cast
  shadows get, 1 being what they were, towards 2 they deepen to black; `view_shadows shadow_strength=`. Saved with the
  preferences. Requested by a member.
- **Shelves**: any control, any shelf (requested by members). Hold Alt and drag a checkbox, slider, choice, readout or
  button from any palette onto the top, left, right or bottom shelf, Customize Shelves off or on, Classic or
  Streamlined setup: a line shows where it lands, and it is the palette's own control, live, so a change on the shelf
  is a change everywhere. While Alt is held a slider is picked up, not changed. On a side shelf a control takes the
  column's width (a long label ends in "..."; drag the left shelf's inner edge wider); on the top or bottom shelf it
  is as wide as it is in its palette, centred in the row. Ctrl+Alt in Customize Shelves moves it along or between
  shelves and off them, as for every item; right-click > Remove from shelf; saved with the layout. A control its
  palette shows only sometimes is hidden on the shelf until it is back (shown dim in Customize Shelves so it can be
  removed). The same drag puts it into My Panel, and an entry dragged out of My Panel onto a shelf moves there.
- **UI scale below 100%** (**Edit > Preferences > Interface > UI scale**): the setting is a slider from **70%** to
  **300%** in 5% steps (double-click it to type a value), applied the moment you let it go, with an **Automatic** tick
  that follows the monitor. Text and icons are built again at the chosen size, so they stay sharp (no shrunk bitmaps),
  and below 100% buttons and sliders keep a little more room around their text than the text loses, so they stay easy
  to hit with a mouse or a pen. The size is remembered per monitor: a laptop screen and a 4K monitor each keep their
  own. Requested for a Retina display whose system scaling made the interface too large.
- **Floor grid at Y=0** (View > Display and Tool > Viewport Look, next to Floor grid; requested by members): the floor
  grid stays at world height zero instead of following the lowest point of the visible Parts, a fixed reference while
  you move Parts up and down or work on a base. Off by default (the grid follows the model, as before); saved in the
  preferences. In the Classic layout the row shows with Edit > Preferences > Interface > Show newer menu rows (the
  command palette reaches it either way; once on, the row stays).
- **Centre view on the pointer** (#209, requested by members): Alt+middle click on the canvas (press and let go
  without dragging) slides the point under the pointer to the middle of the view, keeping the zoom and the angle; the
  view then orbits about that point. Over the background it centres on that spot. Works in every key style (an
  Alt+middle drag still pans, or orbits with Blender keys). The action can take a key in Preferences > Hotkeys and
  then works wherever the pointer is over the view.
- **Lights** (Material > Light > Lights): the added lights together add one light's worth of exposure. With one light
  nothing changes (it is exactly what its Intensity says); with more, their colours are scaled so their intensities
  sum to the strongest light's own intensity (at least 1), so Key + Fill + Rim at their starting values look balanced
  instead of washing the model out. A deliberately bright single light stays bright. Requested by members.

### Changed
- **Show SculptForge on Discord** (Preferences > Integrations, off by default): the status shows SculptForge, its
  icon, the elapsed time and one of three fixed words, Sculpting, Painting (the Paint brush in hand) or Idle (nothing
  done for five minutes). The "Show the monthly challenge" and "Show the file name" options are gone: nothing typed
  and nothing from the scene is sent any more, and the preferences spell out what is shared. If you had one of them
  on, Preferences > Integrations tells you once; your on/off choice is kept.
- **Material > Light**: dragging past the edge of the light's ball now takes the light round the back of the model
  (shown as a ring), where it only used to stop at the edge.
- **Duplicate** numbers the copies (Discord ask): `Head` gives `Head.01`, then `Head.02`; duplicating a copy counts on
  from the same name (`Head.03`), the lowest free number first. Before: `Head copy`, `Head copy copy`.
- Nothing a user sees: the UI test for the view after Undo while a stroke is still finishing no longer fails now and
  then on slow machines. It asked whether the view was within half of the undone stroke's difference from the saved
  view, but a stroke running shades the whole model a little differently; it now asks whether the view is nearer the
  saved view than the undone stroke's (`mark_view other`, `view_nearer_mark` in the UI test harness); with the undone
  stroke still showing it reads about -0.11 and the test fails.
- Release tooling: the guide check (What's New tagline, links, images) runs before the version bump instead of an hour
  into the stage, and T0 stops a branch that changes the brush gallery's files until the public gallery repository has
  the same change.
- **Trim**: Intensity and pen pressure now scale all the way down: Intensity 1 or a light pen stroke is a light touch.
  With a mouse, or at full pressure, Intensity 50 and above is unchanged.

### Fixed
- **Android**: on graphics chips with a small buffer limit (some Mali phones and tablets), a model with more than
  about 65,000 triangles no longer disappears, with or without a texture.
- **Clay** along the lip of a deep slot or a squeezed band built vertical ribs after a few passes: a wall that leans
  away from the brush plane was pulled toward the dab, so the brush weighed it more with every dab (a runaway at the
  edge of its reach). The brush now weighs such a vertex by where the stroke found it. Ordinary Clay strokes are
  unchanged.
- **Contact facing** with Trim: in a narrow gap the brush could start measuring from the wall across it once the
  stroke's own cut had lowered the surface under the cursor, and cut that wall.
- **Dynamic + Smooth leaves a hair-thin filament** (#238, reported by @nino3thd): a strand whose cross-section had
  shrunk to a hair kept its long edges, which Dynamic never collapses, and smoothing a straight line of vertices moves
  nothing, so it stood out of the surface after any number of Smooth strokes (16 strokes: 650 sliver triangles still
  out). Smooth strokes with Dynamic on now merge away a vertex whose every triangle is a needle (height under 5% of
  the Detail's edge length), a strand at a time from its end; a solid form, a Part with even triangles, and Smooth
  without Dynamic are untouched.
- **Intensity** typed in the **U** and **I** pop-ups with a decimal comma (0,5, as Spanish and many European users
  type it) was read as 0; the comma is now a decimal point, like the point. A second separator is ignored.
- **MCP `checkpoint_restore`**: a checkpoint made at the very start of the history, after the undo memory budget had
  dropped the oldest steps, still reported success and left the scene on whatever the trimmed history started from.
  The history now remembers where it was trimmed, so such a checkpoint is refused up front, while a checkpoint exactly
  at the trimmed edge still restores. The scene check behind it now also covers selection sets, paint layers, UV seams
  and pins, quad pairs, Part folders, reference images and splats, so a restore that would end somewhere else says
  "could not be restored exactly" and changes nothing. Opening a saved history now gives its steps new numbers and
  counts as a new history, so checkpoints made before it are refused instead of pointing into it. Reported and
  reproduced by SurrealByDesign.
- **AI tools (live mode)**: the tool list a paired AI tool gets no longer offers `batch` and the `checkpoint_*`
  tools, which only work in the headless server and answered "Unknown tool" when called; the list now matches what a
  live session can call. Reported by SurrealByDesign.
- **Android**: on graphics chips with a small buffer limit (some Mali phones and tablets), a Micro level on a mesh of
  more than about 33,000 triangles now draws and takes strokes.
- **Stencil** (Sculpt > Alpha): strokes outside the Stencil's image did nothing, which read as a broken brush. Now
  they work as if there were no Stencil, and the image weighs only where it covers the model. New option **Outside the
  image: Sculpt | Block** (Sculpt is the default, in Classic too); Block keeps the old behaviour. Past the image's
  edge the Stencil fades out over a short distance, so a stroke across a dark border leaves no wall. Tiled images are
  unchanged. Reported by a member.
- **Intensity** typed in the **U** and **I** pop-ups: 1 now means 1%, not 100% (full strength). A number is a
  percentage (1, 30, 100); a number below 1 with a decimal point is still a fraction (0.5 is 50%, 0.05 is 5%).
- **Voxel Remesh: creases came out stair-stepped** (#240). A crease about 1.5-3 voxels wide (wrinkles, eyelid and lip
  lines, hard edges) came out serrated, or faded in patches along its length, because the surface was rebuilt from
  samples a voxel apart. Voxel Remesh now moves the points along such a crease back onto the sculpt's own surface. On
  a test sphere with creases 1.6 voxels wide at the default Resolution (200), the crease's depth varies 40% less along
  its length, its sides are tilted half as far off (normal error 44 to 24 degrees) and its cross-section sits 41%
  closer to the original; a cube's edges come out sharper. Smooth surfaces and fine bumps come out exactly as before,
  there are no new self-intersections, and the remesh takes about 1% longer. Creases finer than that can't be held by
  a remesh at that Resolution: when a remesh loses a good share of them, the status line says which Resolution keeps
  them and about how many triangles it makes, first on the line (only when it fits the free memory, once per Part and
  Resolution in a session, and not once you have raised the Resolution above the default); in the title bar, a status
  message too long to show whole now shows it all on hover. Creases no remesh at that Resolution can hold (a closed
  slit such as the lips, or a crease under a voxel wide) are left as before. Reported by @nino3thd.
- Parts lying close together (a garment, Shell, Drape result or Duplicate 0.2-2% off the body) showed patches of each
  other at rest, worst on thin curved forms: each Part's surface was drawn pushed back by its own slope (for the
  wireframe's lines), more than the gap between them. Only the wireframe view still does that.

### Security
- **Show SculptForge on Discord** tries the Discord app again no sooner than 30 s after a failed or lost connection
  (was 2 s), and switching it off ends its thread as well as clearing the status. Only fixed strings leave the app.

## [0.14.0] - 2026-11-24

### Added
- **Guide: Polygon mode**: a chapter for Tool > Polygon (selecting points, edges and faces, moving the selection,
  Extrude, Inset, Bevel, Edge loops, Span, block out then sculpt).
- **Generate 3D > Result**: one clear choice for what the picked candidate becomes. **Sculpting base: moderate
  density, clean quads** (the default) remeshes the pick at once (Voxel Remesh, then Quad Remesh, about 32768 quads
  with one subdivision level) and keeps the model as generated hidden as the Reference for Project Detail;
  **Reference: high fidelity** keeps the pick exactly as generated. The remesh knobs (Then Quad Remesh, Resolution,
  Keep a high-detail copy) moved under **Advanced**; **Use as sculpting base** remains to do it again after Undo or
  for a pick made as a reference. Existing services only; nothing new is sent anywhere.
- **AI provenance tag**: a Part made by Generate 3D (or `image_to_3d` / `text_to_3d`) records the public provider
  (Hugging Face, fal.ai, Meshy, Hyper3D, Tripo, ComfyUI, your generator command), the model when it is a built-in
  choice, the local date, the SculptForge version and the pass (generated, sculpting base, reference); never a host,
  URL, path, workflow or key name. It shows in the Parts list tooltip and `scene_overview`, follows Duplicate, Split
  and linked copies, is saved in projects (`ai_provenance`, an optional per-Part key older versions ignore) and kept
  on export where the format has a place for it: glTF node `extras.sculptforge_ai`, USD prim `customData`
  (`sculptforge_ai`), an OBJ comment under the object line. FBX, PLY and STL have no place for it. Nothing in the tag
  leaves your computer on its own.
- **Standalone curves, part 2** (Tool > Tube): **Draw > Points** adds a point per click to the curve or tube being
  built (Enter, Next line or Draw Tube off ends the line; `tube_add_point`). **Line: Smooth / Straight** switches a
  curve or tube between a smooth curve through its points and a polyline with sharp corners, keeping the points
  (`tube_set straight=true`; Resample, Tube from curve and Repeat along curve follow it). **Shift+click** selects
  several points (Delete Point removes them all; `tube_delete_point indices=`). The **Transform gizmo** (W / E / R)
  moves, turns and scales the selected points, or the whole curve, re-sweeping the tube live, one undo step per drag
  (before, it moved the mesh and the points could no longer be edited). **Snap points to surface** puts the selected
  points on the nearest other Part (`tube_snap_points`), and with Snap to surfaces on a curve's dragged point lands on
  the model under it. Requested by Hameron and GABO.
- **Orientation widget** (Draw > Camera > Corner gizmo > Orientation): the world axes through a ball of dark glass in
  the corner of the canvas, a dot at each of the six ends (X red, Y green, Z blue; no letters), the dot under the
  pointer lit in the accent and its side named under the disc. Click a dot to look from that side (orthographic, as
  the numpad views; the dot facing you again shows the opposite side) with a short eased move (none with Preferences >
  Interface > Reduce motion); drag it to orbit; double-click to frame the model. The SculptForge layout shows it by
  default, the Classic layout keeps the X / Y / Z axes; **Corner gizmo** picks either or hides the corner, and
  **Position** puts it at the top left (as before) or the top right. Saved in the preferences. Requested by members.
- **Polygon mode** (Tool > Polygon): the foundation for polygon modelling. Turn a Part into a cage (plain meshes up to
  2 million triangles; Parts with subdivision or Micro levels are told what to do first), pick Points, Edges or Faces
  and select them on the model (click, Shift adds, Ctrl removes, drag a box; double-click an edge for its loop, a face
  for its face group; Grow, Shrink, All, None, Invert, Loop, Ring, By Group), see the selection drawn over the model
  (the Part shows its wireframe and flat faces while the mode is on, its own shading comes back after), move it with
  the Transform gizmo (W / E / R) as one undo step, and run operations on it from the panel, each one undo step:
  Delete and Flip ship with the mode, the modelling operations (Extrude, Inset, Bevel, Edge loop, Span) plug into the
  same registry. **Extrude**: the selected faces move out along their normals (in, with a negative Distance) and get
  quad side walls in a face group of their own, as one connected region or face by face (Individual) with a groove
  between neighbours; Even thickness moves every face the full distance where the selection bends, Keep shape moves a
  region along one direction, Inset narrows the cap first; in Edges, selected open border edges extrude into a strip
  that extends the surface (or stands on it). The slider shows a live preview. **Span** joins two edge loops or two
  face selections with new faces: two open borders get a band of quads (Segments adds rings across, Twist turns the
  pairing, Reverse for a piece wound inside out), faces on two sides are removed and their openings joined (a tunnel
  through a block, a handle between two shells), and one whole border loop is closed across its width. Borders of
  different lengths pair by distance along each, with the odd triangles spread evenly; the band is a face group of its
  own and stays selected afterwards. **Edge loop**: new loops of edges across the ring of quads through the selected
  edge (or every ring the selected edges are on), Loops per ring evenly spaced, Position across the quads with a live
  preview; the loop runs round the model or stops at a border, a triangle (split in two) or a quad it already crossed,
  keeps face groups, UVs, seams, creases, paint and mask, and the new loops stay selected. **Bevel**: selected edges
  (or the edges of selected faces) become a strip of 1 to 12 faces across, shaped by a profile (flat chamfer, round,
  square-ish or concave); edges meeting at a vertex join in a mitre or a rounded corner (a box corner becomes a sphere
  piece), a bevel ending at a face cuts that face's corner round, and two bevels running through a vertex join into
  one strip. Selected points are cut off instead, flat or as a rounded cap. The width is a share of the Part's size
  and is held back so no two cuts meet (Limit width). Faces keep their groups, UVs, mask and paint; the bevel faces
  get a face group of their own. Open and non-manifold edges are left alone and counted. **Inset**: shrinks the
  selected faces inward by a Thickness and moves them in or out by a Depth (the Thickness as a share of the most the
  selected faces can take, so a short drag is a clear inset on a Part of any density and the end of the slider is as
  deep as it goes; the Depth as a fraction of the Part's size; a slider drag previews the result), the selection as
  one shape or Each face by itself. The rim of quads between the old border and the new one keeps the faces' groups
  (or joins one new Rim group), UVs stay continuous, creases and UV seams stay on the old edge, and the thickness is
  held a fifth short of the point where the inner faces would meet, so an inset is never a fan of slivers. Commands:
  `poly_mode`, `poly_select`, `poly_op`, and `transform selection=true` (`edge_loop` and `edge_select op=ring` do the
  same from Edges mode for scripts). Nothing changes for sculpting: the mode is off until you turn it on. Members' top
  wish (#225 and the ideas threads).
- **Split view** (View > Split view, Shift+V; #171, requested by members): a second live view of the same scene beside
  or below the first. Each view has its own camera: Free turns like any view, Front / Right / Top hold that side
  (orthographic; pan and zoom still work). The view under the pointer is the one you sculpt, orbit and frame in; the
  other updates with every stroke. Drag the divider to share the canvas; the chip at a view's top right switches its
  direction, swaps the views or goes back to one view. While a stroke runs or the view moves, the other view draws at
  a lower resolution (half on the Essential tier) and comes back sharp when you stop. Off by default; saved with the
  preferences.
- **Remove Hidden** is an action: <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>H</kbd> in the SculptForge key style
  (Preferences > Hotkeys changes it; the Classic, Maya and Blender styles keep their keys as they were), in the
  command palette, and as a Quick Menu button.
- **Quick Menu** (right click on the canvas, or <kbd>Space</kbd>): a third row with Quick Remesh, Quad Remesh and
  Remove Hidden, in the SculptForge layout (the Classic layout's menu is as it was).

### Changed
- UI test harness (tests/ui, the monkey): the monkey's way out frames the model (the Frame action) before the sculpt
  check, so a sequence that mirrors, rotates or views the model off the canvas fails only for a latch, never for the
  camera (ui_monkey seed 9 went red on every branch that added a checked toggle).
- **Quick Remesh is on by default in the SculptForge layout**: <kbd>Shift</kbd>+<kbd>R</kbd>, and <kbd>N</kbd> held
  while clicking or dragging on the background, remesh the active Part at the Voxel Remesh resolution in the
  background without first ticking Tool > Remesh > Quick Remesh (the checkbox switches it). The Classic layout keeps
  it off until you tick that box. Reported by a Founding Member: remeshing mid-sculpt took too many clicks, and a slow
  remesh was cancelled instead.

### Fixed
- **MCP `checkpoint_restore`**: restoring a checkpoint whose steps were no longer in the undo history (dropped by the
  undo memory budget, or replaced by a newer edit) returned an error but had already undone your current changes on
  the way. The restore is now checked before any step is taken, and a restore that still ends off the checkpoint puts
  the scene, the undo and redo steps and the active Part back as they were. The error reads "checkpoint no longer in
  undo history" and says the scene was not changed. Reported by a member.
- **Typing in a field**: while a text field has the keyboard (a slider's typed number, the command palette's search,
  any text box), no shortcut runs. Ctrl+A selects the field's text instead of Mask All (one undo step), Ctrl+Z, Ctrl+Y
  and plain letters stay in the field. It could happen when the key came right after the click that opened the field.

## [0.13.14] - 2026-11-24

### Added
- **Scatter** (Tool > Scatter, the `scatter` command): copies of a built-in shape or another Part over the active Part
  or only its masked area. Count, random size range, random turn and tilt, follow the surface or stay upright, lie
  flat, height, seed. **Keep apart** relaxes the copies over the surface until none overlap or touch (Tight fit: their
  boxes; off: a round space each), with a **Spacing** gap; copies with no room are left out and the status line says
  how many. One joined Part (a face group per copy) or separate Parts; one undo step; changing a setting redoes the
  last scatter in place.
- "Brush cursor: a note appears under the cursor when Shift (or the Smooth brush) would seem to do nothing: \"Smooth
  face group borders only\" when that Brush option is on for a mesh without face groups, and \"Shift smooths the
  colour; Sculpt mode smooths the shape\" when Shift is held in Paint mode."
- "The cursor on a very dense Micro level (the base mesh much coarser than the detail) tests only the part of each
  triangle's detail grid the ray can reach: about 17% less pick time on the billion-triangle scene (picking was over
  half of the main thread there); the surface found is the same, point for point."

### Changed
- **Stencil** (Sculpt > Alpha): a stroke that begins where the image is dark or off the model shows "Stencil on: only
  its light parts (X removes it)", naming the X that removes it (Alpha > Stencil). Strokes stayed held back with no
  sign why, which read as sculpting that had stopped.
- **Paint > Material** (texture painting): the section now appears as soon as paint goes into a texture and lists
  every material channel, the ones the texture does not have yet in grey. Ticking a greyed channel adds it to the
  texture (the same undoable step as Material Channels in Tool > Texture Image) and makes the brush paint it; a
  material swatch adds Roughness and Metallic in one click. Texture Image keeps the same ticks and stays the place to
  turn a channel off. Requested by a member.
- UI test harness (tests/ui, the monkey): unlatch closes the Community brushes and AI Brush windows, the monkey's way
  out closes the floating windows (close_floating), and expect_sculpts reads the window over the stroke where the
  stroke starts, so a slow runner can't flip the verdict either way (ui_monkey was red on the Actions runner only).

### Fixed
- **Android: the model vanished after Texture Image > New Texture on some Mali tablets.** The first textured draw is
  now checked for a GL error: on one, the Part draws without its texture (status bar and Texture Image panel say so)
  instead of not at all. The UV samplers of the textured shader always have a texture bound, and the log names the
  call behind each GL error (start-up, mesh upload, texture upload, textured draw) and the driver's own message (debug
  output, ES builds), so **Help > Copy log to clipboard** shows what failed.
- "**Fill layer sliders jumping back**: letting go of a Mask effect slider (Noise Size and Contrast, Fill Value,
  Levels, Blur, the generators) or a Fill layer's Roughness, Metallic or Height slider put the old value back, so the
  effect never changed. The dragged value now stays, and Undo and Redo move between the old and new values. The same
  fix covers the Opacity slider in a layer channel's right-click menu."
- "**Extract > Make Shell**: with Edge Smooth above 0 the outline of a shell made from masked areas follows a smooth
  line again. Before, the rim came out raised, ridged and jagged (spiky even with Edge Smooth turned up), most of all
  around thin necks and tips of the mask."
- "**Trim** on a thin Part (a shell, a wing, a cloth-thin sheet): the wall behind the one you trim stayed in the
  brush's reach, so the plane ran through the middle of the wall and stroke after stroke sank the near side through
  the far one, leaving holes. Over a thin sheet, Trim now takes its plane from the side facing you, leaves what faces
  away (the inner face of a shell, an underside) alone, and stops a fraction of the brush size (2%) short of the wall
  below, so a thin wall is thinned, never torn (front faces only on or off). On a solid form, a head with its nostrils
  and lips, Trim is unchanged."
- "**Trim** on the tapering edge of a thin wing or sheet (the brush bigger than the sheet is thick there): the skin
  sank through the underside and left a sawtooth of spikes along the rim, with Front faces only on or off. Each point
  now stops short of the wall straight down its own path, so the sheet is thinned, never torn through. On the wing in
  the test session the largest point moved differently from before is 0.03 on a 2.8-long wing."

### Known issues
- Sculpting with Dynamic on a painted Part can still erase its texture; workaround: turn Dynamic off
  on painted Parts or save first. Fixed in 0.14.2.

## [0.13.13] - 2026-11-23

### Added
- "**Contact facing** (Sculpt > Brush, beside Connected only and View falloff; off at first): the falloff is measured
  along the surface, so what a brush reaches only round a fold stays put, and surface turned away from the one under
  the cursor fades past half of the **Facing angle** (180 at first). A stroke along the edge of a narrow slot no
  longer moves the opposite wall (Standard, Clay, Smooth, Inflate: none of it, where it moved 82 to 100% as far as the
  side under the cursor), while the rim follows smoothly; smooth forms move exactly as without it, and so do shallow
  folds facing the way the surface under the cursor does (Clay over an eye or the lips smooths over them as before).
  On plain meshes and Micro levels (the surface distance on the base mesh). Move and Grab still reach everything.
  Saved with the preferences and the project; in Classic it shows with Show newer menu rows. Reported on Discord."

### Changed
- "**Tendril**: the brush is called Tendril everywhere inside the program too (code, tests, scripts). Brush settings,
  shelves, radial menus, scripts and projects saved by older versions under its old name still load. The Forge Deck
  guide pictures show the Tendril tile."
- `SF_FRAME_LOG=100` (start SculptForge with it set) now also logs, for a streamed Micro level, where a slow frame's
  Micro work went and how many tiles still wait for shading, to help find rare freezes.

### Fixed
- Windows: Preferences > Performance no longer promises bigger Focus Detail caches; Focus Detail streams on Linux and
  macOS for now.
- **Texture painting on Android GPUs with small texture buffers** (Mali, 65536 texels): a Part over about 21,800
  triangles got no UVs on the GPU, so a new texture showed nothing and strokes left no paint, and the mesh was re-sent
  to the GPU every frame. The UVs now go in a 2D texture past the limit, nothing is re-sent, a mesh past even that
  says "this graphics chip can't show the texture" in the status bar and the Texture Image panel, and the log names
  the GL call behind any error.
- "**Brush thumbnails and alphas after picking a brush that carries its own alpha**: after you clicked a library or
  pack brush with its own alpha (Hard Cut, Flat Plane, Engrave...), each plain brush you clicked next for the first
  time (Clay, Clay Block, Sharp Crease, Inflate, Pinch...) took that alpha along, so its thumbnail turned into a
  scrambled alpha preview and it really stroked with the alpha. A brush's own alpha now stays with it; a brush starts
  plain. Brush-pack and library brushes (Clay Strip, Flat Plane, Hard Cut...) also keep the same thumbnail before and
  after you pick them. If a brush still shows an alpha you did not pick, **Brush > Reset Brush to Default** puts the
  shipped settings back."
- Carving brushes that pull the surface toward the stroke (Engrave, Crease Line, Panel Groove and the others in the
  Brush Lab packs) left a ruffled, sawtooth wall when one stroke went up and down the same line a few times (a
  member's report): every pass pulled the walls closer until the triangles crossed. A vertex now slides toward the
  stroke only so far in one stroke (about 0.15 of the brush radius, easing off from there), so more passes deepen the
  groove without squeezing it. A line or two looks as before.
- The title strip's readout ("Verts ... Part ... Layer ...") drew a Part or layer name in Chinese, Japanese or Korean
  as a grey smudge at 12 px (the small face); with such text the readout now uses the regular face. Latin names are
  unchanged, pixel for pixel.
- **Focus Detail**: a scene opened from a `.sfdetail` file, or reopened from its project, drew its fine shading detail
  (pores) only after the next stroke or edit when nothing else kept the viewport drawing; the viewport now keeps
  drawing until the detail's shading is in. The detail itself was never lost: the project's `.sfdetail` copy holds
  every tile (tested byte for byte).
- **Focus Detail**: the script command `open` takes a `.sfdetail` file (it said "No faces found"), and File > Open
  lists `.sfdetail` among the files it shows.
- **Save As** into a folder that doesn't exist yet makes the folder (a project with a streamed detail file failed with
  "Can't write ... .sfdetail.part"); a folder that can't be made says so.
- **Undo, Redo and Move on a dense Micro level show patches of stale shading** (#184, thanks @HG4Science): since
  0.13.10 their shading caught up over several frames, the way a long Clay stroke's does, so undone strokes and moved
  areas kept their old shading for up to a few seconds. Undo, Redo and Move now show the new shading on the next
  frame, on Windows and macOS levels as well as streamed ones; only a Clay-type stroke's own shading still catches up
  within the per-frame budget.
- "**Move** ignored **Front faces only** (a member's report): with View falloff on, a Move drag on a one-piece head
  also pulled the back of it, and Connected only could not help there. Move now takes only the surface facing the
  camera when Front faces only is on, on plain meshes and Micro levels alike (its pull eases off toward the silhouette
  and toward any surface facing away, such as an ear's back, so the surface there bends instead of tearing); with it
  off nothing changes. The guide's View falloff row says which to use."
- Texture painting: Shift with the Paint brush (smooth) only softened Base Color, so a stroke painted with Roughness,
  Metallic, Normal or Height ticked kept hard, streaky edges that Shift could not blend. It now smooths every channel
  the brush paints (Paint > Material), on layers by their coverage; a Normal is turned into the neighbouring UV
  island's tangent frame before it is blended and renormalised after.
- **Freezes at the start and end of strokes on a dense streamed Micro level** (#184, thanks @HG4Science): letting go
  of a stroke held the window for up to a second or more while its undo step was packed, the first Draw stroke on a
  new Micro level froze for one to two seconds while every tile's shading was redone, and with Tool > Geometry open
  every stroke re-counted Merge by Distance over the whole base mesh. The undo step is now packed in the background
  (Undo right after still restores it exactly), the shading catches up tile by tile within the frame's budget, and
  Merge by Distance counts again only when the base mesh changes.
- After a long stroke on a streamed Micro level, the edited detail leaving memory no longer stalls the next frames for
  seconds on lower-spec computers: it goes a little each frame (#184).
- Big brushes on a high Micro level lag less: each dab no longer reads and writes the whole of every triangle it
  touches, only the part under the brush (#184).
- No pause in the middle of a long stroke on a streamed Micro level when the stroke grows the level's height range:
  the work is spread over two frames (#184).

### Security
- Plugin sandbox runtime updated: wasmtime 50.0.2 to 51.0.0 (#235), which includes the fix for an upstream Windows
  filesystem-sandbox escape in its WASI layer. SculptForge links no WASI and gives plugins no files, network or host
  functions, so plugins could not reach it; plugin limits (memory, fuel, time) are unchanged.

## [0.13.12] - 2026-11-22

### Added
- "**Clearer All-mode gizmo** (Transform > All): a ring within 15 degrees of edge-on (the front, side and top views)
  is drawn faint and can't be picked, so a press on the bar takes the arrow or ball there; between 15 and 35 degrees
  only the rim of the ring, past the arrow heads, picks; an arrow within 12 degrees of the view direction fades (a
  hollow marker) and can't be picked. Rotate about an edge-on axis with the Rotate tool or turn the view a little.
  Classic and Streamlined alike. Idea by Fenix on Discord."

### Changed
- "**Guide, Geometry**: the Remesh after each stroke text calls the brush by its own name, Tendril."
- Release tooling: a missing standard `#include` that only the Ubuntu 22.04 packages build catches (they have no
  precompiled headers) now fails the branch test run and CI first.
- A UI-test check pins the Classic layout's defaults (menu rows, shelves, tray panels, colour cells, Interface
  preferences), so a change that moves one fails the tests until it is made on purpose.
- **Membership wording**: the Support help text, the Quick Tour, Preferences > Updates, the guide and the README say
  members get "early builds, like SculptForge for Android today", no longer betas (member betas are paused). **Edit >
  Preferences > Updates**: the update channel reads **Preview (early builds)** (was Preview (betas)), and its help
  says plainly that it gets the same releases as Stable for now; your choice is kept. The Spanish, Chinese and
  Japanese texts follow.
- **Membership card**: the "Updated" moment and the yearly card say members get "early builds, like SculptForge for
  Android today" and "early builds", no longer betas (member betas are paused).
- File > Render with... (preview), Preferences > Scripts and Preferences > Render bridge (added after 0.13.0) are
  hidden in the Classic layout until Preferences > Interface > Show newer menu rows is on, or until you set the
  feature up (Python scripts enabled, a render helper chosen). They stay on in the SculptForge layout. The commands
  and the command search are unchanged.
- The Tool > Geometry Level slider applies a plain click at once, as before 0.13.7 (it waited about 0.35 s for a
  possible double-click). A double-click still types a number: its first click has already switched, Esc leaves that
  level.
- Release tooling: the beta-path self-test runs on machines with a machine-wide push guard.
- **Remesh after each stroke** (Tool > Remesh) tells you, once per Part and reason, when a stretching stroke is
  skipped because the Part has subdivision levels, sculpt layers or a painted texture (a remesh would remove or redo
  them), and names the key (Shift+R) that remeshes it anyway.

### Fixed
- **Palette Knife folded the surface where two strokes overlapped** (Fixes #198): a long knife stroke dragged its
  vertices along with the clay, so the band along each side of the stroke was sheared into thin slivers (about four
  times over on a stroke a brush and a half long), and the next stroke across them turned them over into dark creases.
  The knife now carries the shape and leaves the vertices spread as they were: each dab flattens first, then drags,
  and after the drag every vertex goes back to where the dab found it, on the dragged surface (where a very big brush
  presses the surface flat against the way back, that dab moves the vertices with the clay as before). Six overlapping
  strokes with X symmetry on a 1.3M-triangle sphere fold 0 triangles (2,343 folded and 860 turned inside out before)
  and leave no slivers (up to 37,000 before); five stacked strokes with brushes up to most of the sphere's front (Size
  200) fold none either, with far fewer slivers (8,000 against 278,000 at the largest); the dragging-brush close-up
  session goes from 607 folded triangles to 0. Where a stroke runs near the mirror plane the two halves' drags now
  blend instead of adding up (they used to drag the clay between them twice as far), and the halves match to about
  half an edge (about 39 edges apart before). A drag alone carries the surface where it did before (within a tenth of
  an edge); with its flattening the knife's ridges stand a little higher than before (5.8 against 4.4 edges on the
  test strokes), as the old vertices bunched ahead of the tip had pulled its plane down. Palette Knife strokes cost
  more to compute so they never fold: about 1.7 times as much, and at normal sizes its frames stay under about 14 ms
  on the floor tier (8 to 9 ms before; at Size 200 about 90 ms against 75 ms); other brushes are unchanged. Vertex
  paint under the knife now stays where it is instead of being smeared along. Tendril is tracked in #204.
- **Forge Spheres**: a click that only selects a sphere in Move or Scale mode no longer adds an empty undo step, so
  Ctrl+Z after a few clicks takes back the last real edit instead of nothing.
- **Gizmo slow on dense Parts**: grabbing and dragging a Gizmo handle on a 5M triangle Part took 20-90 ms per frame
  (balls, which scale along one axis, worst), against about 1 ms now. Every drag frame no longer walks the whole mesh
  for its bounds, an axis scale is drawn by one matrix like a move, a turn or an even scale (its shading corrected,
  the surface after the release is exactly what it was), and the press does its setup in parallel.
- Nudge and Layer with **View falloff** (Brush palette) also moved the far side of the model, which showed after
  orbiting (a member's report): like Standard, Inflate, Crease and Pinch (0.13.11), they leave what lies more than 3
  brush radii behind the cursor along the view, fading in from 1.5. A thin part (an ear, a horn) is still reached
  through. Move and Grab are unchanged.
- Texture painting: Alt/Option-erase on the Base now also resets metallic, roughness and the other material channels,
  so no metal stays under the white. A plain colour picked after a material swatch (Gold, Bare metal...) is plain
  paint again instead of metal, and the metal swatches' tooltip says metal looks dark in a dark environment.
- **Tendril** with Dynamic on pulled flat, folded sheets out of a coarse Part (reported by Tpqz_ on Discord): the
  pinch that tapers the horn closed it to a thread thinner than the triangles Dynamic adds, which then folded. The
  horn now tapers but never below about two triangle edges across, so it stays round (min/max width of its
  cross-sections 0.9 on average and never under 0.6, at most 2 folded triangles; before as low as 0.08 and 250-460
  folded). With **View falloff** on, Tendril also leaves the surface deeper than about 1.5 brush radii behind the tip
  alone, as the other brushes do (#229), so a pull no longer drags front and back together into a sheet. Keys and
  settings are unchanged.

## [0.13.11] - 2026-11-21

### Added
- **Forge Spheres**: hold **Shift** while moving a sphere to swing it around its parent with the link keeping its
  length; **Snap to Surface** (Tool > Forge Spheres) puts a moved sphere's centre on the surface of the sphere under
  the pointer; **Move Branch** (Tool > Forge Spheres) carries everything growing from a moved sphere along, keeping
  its shape.
- **Membership card, yearly first**: the Member plan on the membership card now opens on $48 / year ("$4 a month,
  billed yearly") and its button opens the yearly checkout; "or $5 a month" below it opens the monthly one. Same in
  the Classic and Streamlined setups.

### Changed
- Release tooling: every release now updates the winget package (installer link, checksum, release date) for the
  Windows Package Manager; the manifests live in `packaging/winget/`.
- **Forge Spheres**: moving a sphere follows the pointer smoothly on any armature size (the pointer's moves are taken
  once a frame and only the moved spheres and their links are redrawn, instead of the whole armature on every move); a
  moved sphere keeps its depth in the view; Draw's resize band is a thin rim (none on spheres drawn small), so most of
  a sphere moves it. Reported in a public review.
- **Bake** (Tool > Bake, `bake`): when more than 0.5% of the texels found no surface because the search distance was
  too short, the panel, the status line and the command's output say how much of the map missed and which Front / Rear
  reach the high-poly for those texels, and **Bake Again with Suggested Distance** bakes again with them. The panel
  shows the distance Auto measured, and the guide's Baking chapter names the trap.
- Release tooling: the ci-status and winget self-tests no longer flake when a pipe closes early.
- The Python wheel builds stop at about twice their normal time instead of two hours, and their tests print where a
  test hangs.
- **Membership card**: the Member card's first perk now reads "Early builds, like SculptForge for Android today".
- Release tooling: the release-script self-tests run on Linux only.
- Help > Benchmark: stroke phases also report `lag_on_model_ms` / `lag_on_model_px` (the lag over frames whose newest
  dab reached the surface) and `dabs_off_model`; the stroke path is fitted to the model on screen (at most 2% of it
  off the model, at the same pointer speed), and each dab's lag is matched to its own lap of the path. Small-brush lag
  is now measured on the surface; earlier results read low where the path left the model (#184).
- The benchmark results list shows only on-model lag, and none for results from builds without the off-model count
  (#184).

### Fixed
- With **View falloff** on (Brush palette), Standard, Inflate, Crease, Pinch, Sharp Crease and Brush Lab recipes that
  build along the surface also dented the far side of the model, which showed after orbiting round it. These brushes
  now leave what lies far behind the surface under the cursor (more than three brush widths, fading out smoothly), so
  the far side stays; Move and the grab brushes still carry everything inside the brush circle, through the model,
  which is what View falloff is for; its tooltip says so in every language (Fixes #229).
- **Inflate and deflate (Sub or Alt) on coarse, long-quad meshes** (a thin Tube): the check for a packed grid took a
  tube's end cap ring and its long quads for one, so a brush wider than the tube moved the whole area along one normal
  (bulbs when inflating, barely any thinning when deflating); it now needs a real packed cluster (at least 32 vertices
  well under the surface's own edge length).
- Sculpting a Part that sits inside another (an eyeball inside a head): a press that lands on the Part around it only
  turned the view, with no word why, so the pen seemed unable to sculpt. The status line now names the Part in front
  (Alt+Q selects it; Solo or X-Ray shows the active one). Frame Part also says when the camera is inside another Part,
  whose inner wall then fills the view.
- **View skipped while rotating or panning with the pen's side buttons** (#216): on a compositor that turns the pen's
  side buttons into right / middle clicks (KDE on Wayland), the view moved only when the compositor's pointer
  reported, so it waited and then jumped. A side-button drag begun while the pen is sending samples now follows the
  pen alone for its whole length.
- **Voxel Remesh and other memory checks on a Mac under Rosetta**: the free memory was counted in 4 KiB pages instead
  of the host's 16 KiB, so it read four times too low and a modest Voxel Remesh was refused as "needs swap". The
  Python package's macOS test no longer waits for ever when a remesh is refused.
- Holding Shift with the Paint brush (Sculpt off) on a Part that paints into a texture smoothed the shape and dented
  it. Shift now only ever smooths colour with the Paint brush, on every Part; on a texture Part it blends the texels
  under the brush toward the texels around them (about a mesh triangle's width, so a stroke smears as far as it does
  on vertex colours, and across UV seams as if the surface were one piece), with Smooth's Intensity, mask, symmetry,
  falloff and the active layer, one undo step per stroke. With a sculpt brush (Paint off) Shift still smooths the
  shape. Reported by a member.
- The stroke popup's Sub / Smooth / Mask / Select tiles showed the default style's keys (Alt, Shift, Ctrl, Ctrl+Shift)
  in every input style; they now show the keys of the style set in Preferences > Input (Fixes #233). Reported by
  @Velisariy.
- **File > Save Visible Parts As...** no longer drops the scene's view and material settings (PBR or Lit Sphere
  shading, environment, exposure, the Lit Sphere in use, colour tinting, camera and saved views); the copy opened with
  the ones from the last full save, so shiny and metal materials looked plain.

## [0.13.10] - 2026-11-20

### Added
- **Creature Skin** brush pack and alphas (gh#228): Elephant Hide, Hide Folds, Dinosaur Hide, Snake Scales, Overlap
  Scales, Pebble Scales, Scute Plates, Pores Fine, Pores Clustered, Pores Stretched, Nose Pores Open, Nose Pores
  Dense, Nose Pores Furrowed, Skin Crosshatch, Skin Fine Lines and Skin Micro Grain. Each alpha is 2048 x 2048, made
  in code by SculptForge the first time a brush uses it (no image files), and repeats without a seam (Alpha > Tile).
  The brushes are tuned for micro levels: scales and plates step whole rows per dab, pores and grain turn each dab.
  Requested by @RodTDai.
- Alpha images: **OpenEXR** (half or float, any compression) and **16-bit PNG** load at full precision, with no 8-bit
  step, up to 2048 pixels a side (was 512); an EXR outside 0 to 1 is stretched to its own range. The Alphas folder and
  alpha pools take .exr too.
- **Sculpt layers survive a round trip.** Blender shape keys sent with the add-on arrive as sculpt layers (name, value
  and order kept, offsets placed by the object's transform) and return as shape keys; glTF morph targets, FBX blend
  shapes and USD blend shapes already opened as layers, and a SculptForge export now opens with the same layers, in
  the same order, with the same weights and offsets within 1e-5 (tested for each format, the 52 ARKit names included).
- **MCP progress and cancel** (stdio server): a call with `_meta.progressToken` gets `notifications/progress` (at most
  10 a second) from remesh, subdivide, decimate, export_lods, image_to_3d and text_to_3d, and from each command of a
  batch; `notifications/cancelled` stops the request in flight at its next cancel point, leaving the scene as before
  (no undo step; a cancelled batch rolls back whole), and the server keeps reading while a call runs, so `ping` is
  answered meanwhile. micro_divide and subdiv_divide have no cancel point and say so in their descriptions.
- **Smooth colour** (Paint brush, hold Shift): blends the vertex colours under the brush toward the average of their
  neighbours, with Smooth's own Intensity. Mask, symmetry, falloff, the active paint layer and one undo step per
  stroke work as for painting. The shape is never touched. With a sculpt brush (Rgb on), Shift still smooths the
  shape; a Part that paints into a texture keeps the shape smooth for now. Requested by fxrtst and others in the
  community.
- Alpha images from OpenEXR: a height map below zero with transparent pixels keeps them at no effect (the range is
  taken over the pixels that show); a file larger than 16384 pixels a side is refused from its header, before its
  pixels are read; a downscaled image keeps its last column and row.
- "**Frame last stroke** (no key by default: bind one in Preferences > Hotkeys): moves in on where you last sculpted
  and keeps the view's angle."

### Changed
- "Predictive strokes hand the last stroke's position to the main thread with the finished batch (Frame last stroke
  and the orbit about the last stroke); no visible change."
- Release tooling: the update feed's "N changes in this release were members' requests" number is now written
  automatically from the release's `member_request` notes (no manual step).
- **High-resolution Voxel Remesh with little free memory** (#182, thanks @TheLycanFenrir): a remesh that needs more
  than the free memory used to refuse. Now (at any Resolution, one memory estimate and one dialog), when it fits in
  RAM plus the most swap the system can grow to (90% of that), a dialog says "This needs about X GB; Y GB is free. It
  may use swap and be slow." with Proceed anyway or Cancel (Cancel is the default; nothing is remembered, it asks
  every time). Proceed saves the recovery copy first, then remeshes with the usual progress and Cancel. The dialog
  shows the limit it used. The swap figure is the maximum, not today's size: Linux the swap size; Windows the page
  file maximum you set (system managed: the volume's free space, at most 3x RAM, so a page file that grows 52 -> 84 GB
  counts as 84); macOS the startup volume's free space less 10 GB. One that is past RAM plus swap is still refused,
  now with the numbers and the highest Resolution that fits. Running out of memory midway is caught: the Part stays as
  it was and a message says so.

### Fixed
- **Layer names and vertex order in USD and glTF.** A USD export renamed layers with spaces or other characters
  ("Smile 2" came back as "Smile_2"), and a glTF export with UV seams opened with its vertices renumbered; both now
  come back as they were.
- With **View falloff** on (the Brush palette), Clay, Clay Block, Flatten, Trim and the Brush Lab's plane brushes tore
  long shards into a model: one stroke on a new Sphere left two bands of spikes. The brush reaches through the model
  as a cylinder, and these brushes took their plane from all of it, the front and the far side together, then pulled
  the far side through to that plane. The plane now comes from the surface under the cursor, and they leave what lies
  a brush radius or more behind it, so a stroke over a thin part (an ear, a horn) still sculpts both of its faces and
  the far side of a head or a sphere stays put. A brush that ever computes an invalid value (not a number) now skips
  that dab and says so in the log, instead of moving the mesh (Fixes #229, reported by @Velisariy).
- **Cloth brush**: with X symmetry both sides now move the same (Fixes #200)
- **Member builds**: the "Open the invitations page" button opened a repository invitations page that shows "page not
  found" for a member who is invited to the SculptForge organization on GitHub. It now opens the organization
  invitation page, where the invitation is accepted.
- **Live mode** (`sculptforge-cli --mcp --attach`): `tools/list` offers the full tool set from the first call, before
  the connection is approved, because some clients (ChatGPT Work mode) keep the first list and ignore the list-changed
  notice. A tool called before `live_connect` is approved answers "Not connected to SculptForge yet: call live_connect
  (SculptForge must be open)"; after Approve the same tool works with no refresh. Reported by @maxyui77.
- "**Orbit around the pointer**: a rotation started on the background while the middle of the view was on empty space
  (a small model panned aside) turned about that empty middle and swung the model away. It now turns about the last
  stroke if that is in view, else the middle of the model as it shows. Over the model, and with the preference off,
  nothing changes."
- **Brush ring frozen during a pen side-button drag** (#216, thanks @Calavera00): on a compositor that turns the pen's
  side buttons into right / middle clicks (KDE on Wayland), the ring stayed where the button was pressed, and the view
  did not turn, while the cursor went on, until the button was let go. A drag that a mouse button began now goes by
  the pointer only while the pointer keeps moving; if it goes quiet the pen carries the drag on, so the ring and the
  view follow the pen.
- **Paint brush smoothing instead of colouring**: with Smooth picked (S, or its shelf tile) and then Paint (top shelf
  Paint on, Sculpt off, or P), strokes blended the colour (or smoothed the shape) and never laid any, until another
  brush was picked. Paint now colours whatever brush came before it; holding Shift still blends the colour.
- **Timelapse of a Micro level** (member report): a project saved with its history lost the strokes made on a Micro
  level (the saved history kept the steps without their detail, or was refused whole when it held only such steps), so
  the timelapse of the reopened project missed them or could not be made. They are saved with it now (history file
  version 2; older files still open). A step that moves the base mesh and writes Micro detail together is also seeked
  exactly (the fast path skipped the detail). Adding or removing a Micro level still cuts the saved history there, as
  a topology change does.
- **Long Clay strokes on a Micro level 4 mesh lag and stall** (#184, thanks @HG4Science): the shading of the tiles
  under the brush was recomputed in full every frame, the same tiles again and again. It now runs within a per-frame
  time budget, each changed tile queued once, and finishes within a few seconds after the stroke (up to about 8 s on a
  2.5M base at Micro level 4; the same result as before, checked against a full re-shade).

## [0.13.9] - 2026-11-19

### Added
- **805 million triangle benchmark you can repeat**: `sculptforge --benchmark core-800m` runs the standard strokes and
  an orbit on the 805 million micro triangle head (core-100m, core-200m, core-400m and any core-<N>m work the same).
  Before it writes the scene file (0.6 GB, once) or opens anything it checks free memory (about 8 GB: 6.4 GB and a
  margin) and free disk (about 0.9 GB); with less it prints one line saying what it needs and what is free and exits,
  instead of running out of memory. The /benchmarks page lists the three measured runs (orbit 208 to 211 frames a
  second, 240 px stroke lag 63 to 64 ms at p99, on the entry-level budget) with the command, the memory and the disk
  it needs.
- **`SCULPTFORGE_SCRIPT_PATH`** (Python scripts): folders of `.py` files (top level only) listed under File > Script
  after the Scripts folder's own (which wins a shared name), marked with their folder, like `SCULPTFORGE_BRUSH_PATH`
  for brushes; a studio profile can set it with `scriptPaths`. They run only when clicked and can never be set to run
  at start-up; a policy that says Python is never allowed hides them. Requested by a community member.
- **`sf.ui.main_window_handle()`** (Python scripts): the main window's native handle as an int (window handle on
  Windows, `NSWindow` pointer on macOS, X11 window id on X11; `None` on Wayland and without a window), so a script's
  own PySide dialog can be made a transient child of SculptForge (taskbar grouping, stays on top, modality).
  Read-only; it adds no new capability. Requested by a community member.
- **Render with... (preview)** (File menu, off until set up in Edit > Preferences > Render bridge): renders the
  visible Parts from the current view (camera, lens shift and orthographic views, an optional studio light of key,
  fill, rim and a sky dome) through OpenUSD's `usdrecord` from your own USD install, so every Hydra render delegate it
  finds can be picked. PNG or EXR, any size or the view's shape; the still shows in the Render window, is kept in the
  Renders folder (Pictures > SculptForge Renders) and opens in the image editor you choose (any program, else the
  system's default). The renderer runs as its own program: Stop ends it, a failed render shows the renderer's own
  message, and the view stays usable meanwhile. The helper runs only after you confirm it, and asks again if its file
  changes; it gets your environment without SculptForge's settings or API keys. The `render_bridge` command and
  `sculptforge-cli --render-helper PATH` render headless; a studio policy can turn it off (`"render": {"bridge":
  "never"}`). Requested by Oslen on Discord and Hameron on Discord.

### Fixed
- Crisp Flatten no longer leaves teeth, spiky shards and folded triangles where a cut crosses a ridge or a steep wall,
  or where a stroke runs along the mirror plane with Symmetry on (stacked strokes and big brushes on a dense mesh were
  the worst). Where the two mirrored copies of a stroke overlap, each point is now cut once, by its own side's plane,
  and nothing slides across the mirror; a steep wall or an undercut comes down flat onto the cut instead of being held
  partway up.
- **Live mode** (`sculptforge-cli --mcp --attach`): a successful `live_connect` was reported to the AI tool as an
  error, so some clients (Codex) kept listing only `live_connect`. The reply now reflects the connection after it is
  made, and the tool-list-changed notice is sent after that reply. Reported by a community member.
- **Hide and Isolate face group on micro detail**: H (hide the face group under the cursor), Shift+H (isolate it) and
  Tool > Visibility now hide the micro detail of those triangles too (before, a model with a micro level kept drawing
  everything, so nothing seemed to happen). Show All and Ctrl+Z bring it back.
- **Ctrl+W and Mask by ... on micro detail**: Ctrl+W (Group from Mask) and Tool > Masking > Mask by Cavity, Peaks,
  Colour, Facing, Face Group and Border now work on a micro level's own mask, the one its brushes and the viewport use
  (before, they read or wrote only the base mesh's mask, so nothing happened on a micro level). Cavity, Peaks and
  Facing follow the micro surface itself, down to its pores and ridges. Ctrl+W puts a base triangle in the new group
  when most of its micro detail is masked, then clears the mask. Each op is one undo step.
- **Face groups vanished after Add Micro**: with Show Face Groups on, a model with a micro level now shows its face
  group colours, including groups made with Ctrl+W on the micro level (before, every group drew in one colour).
- **Move on micro detail, slow drags**: a Move dragged over a micro level in many small steps (a pen moving slowly,
  most of all a second Move next to a mask) could leave contour rings and a stepped band across the falloff, because
  each small step was rounded on its own. The surface now comes out the same however many steps the drag takes.
- Move on a Micro level with a mask nearby moves the surface underneath smoothly again, mouse and pen alike: it folded
  the surface into leaf-like lumps and left crumpled speckle wherever the mesh's own forms were smaller than the drag.
  The mask still holds exactly.
- **Colour cells too small** (left shelf): the main and second colour are 30 px tall, the recent colours are at least
  20 px and wrap to the column's width. Drag the column's inner edge to widen it (up to 168 px, double-click for the
  default); the colour field grows with it and the width is kept in the layout. Classic and SculptForge layouts, every
  look and UI scale. Requested by a member.
- **Quad Remesh** no longer stops at 52% on a dense sculpt with surface grain (pores, scan noise, a rough brush
  texture), and **Cancel** now stops it at once at any point, leaving the Part as it was. The grain's sharp little
  edges were taken for hard edges and its bumps for sharp tips, so the layout grew hundreds of thousands of poles and
  never finished; Cancel was only seen between steps. Grain is now told apart from real hard edges and tips, the bar
  keeps moving through the long steps: on our test PC, 2.4 million triangle grainy sculpts at 50000 quads now finish
  in 30 seconds to about 2 minutes (#226, reported by @maratcgartist). Fixes #226.
- **Make sculptable**: the scan surface follows the splat density between voxels, so gentle curves no longer show
  voxel terraces (contour rings) at any Detail; floaters, filled holes and closed gaps behave as before.
- **Timelapse export and `--record`** (ffmpeg): every failure now ends in a status message and one log line naming the
  cause (ffmpeg not found and how to install it; ffmpeg's exit code and last words; the file or folder that can't be
  written; no frames). On Windows the encoder is started directly, no `cmd.exe` console window that stays black and
  empty, and a stuck ffmpeg is stopped after a minute instead of hanging the export. ffmpeg is also found where
  Homebrew (macOS), winget, Chocolatey and Scoop (Windows) put it, which a desktop-launched app's PATH misses. The
  video is written beside the target and put in place at the end, so a failed export no longer leaves a half file or
  loses the previous one.
- The Gizmo and the Move brush were very slow on dense meshes (millions of triangles without a micro level, e.g. a
  Voxel Remesh at a high resolution): every pointer sample moved the whole region, so a slow frame took more samples
  and the next was slower. A Gizmo drag of a whole Part (no mask, nothing hidden) is now drawn by the graphics card
  and the vertices move once when you let go; masked Gizmo drags and the Move brush move the vertices once a frame,
  leaving the same surface as before. Big Move drags on meshes of a million vertices or more use Live Move
  (Preferences > Performance) automatically. Floor-tier laptop, 7M triangles: Gizmo move 0.2 to 121 fps, Move brush
  240 px 1.1 to 206 fps (the surface 12 ms behind the pen instead of 4 s). The move is applied when you lift the pen,
  so a big drag on such a mesh ends with a short pause (about 0.1-0.5 s at 3-14M triangles).
- **Micro level 4 slow after strokes on big bases** (#184): after strokes on a base of about 2.5M triangles or more at
  micro level 4, every frame went through each base triangle again and loaded only a small batch of full detail, so
  even a view held still stayed at a few frames a second. Unchanged frames now skip that pass, as much of the wanted
  detail loads as fits the frame's time budget, and a full detail budget stops loading instead of trying again each
  frame. On a 2.5M base at micro level 4 the view held still after Clay strokes is smooth again within a couple of
  seconds.

## [0.13.8] - 2026-11-18

### Added
- Micro close-ups: in smooth shading the viewport can draw up to two levels finer than the stored micro grid when the
  camera is close (three on Extreme tier hardware), the surface between stored points following the model's curvature,
  with no new data in memory or on disk and within the usual triangle budget; flat shading shows the stored grid as
  before, and picks and brushes are unchanged. Head-on it softens the stored creases by at most 10 of 255 levels, with
  no seam; measured on the floor tier's billion-triangle Focus Detail scene (x3): 240 px stroke p99 156 -> 116 ms,
  orbit 62.7 -> 72.0 fps, memory unchanged (2.2 GB). SF_TIER_MICRO_DRAW_ABOVE sets the extra levels (0 = as before).
  Credit: Aymen G on Discord (idea).
- **Python package: methods for the common steps**: `sf.Document.open(path)`, `doc.save(path)` by file name (project,
  OBJ, GLB/glTF, USD, FBX, PLY, STL), `doc.stroke(brush, points)` with the path as a NumPy array, `remesh`,
  `decimate`, `subdivide`, subdivision levels (`divide()`, `subdivision_levels`, `subdivision_level`),
  `clear_mask`/`invert_mask`, `add_part`/`rename_part`/`remove_part`, `sf.command(name)`. Each runs the same command
  as the command line, with the same result; type hints throughout.
- **SculptForge Scripting Exception 1.0** (LICENSE-EXCEPTION.md): programs, scripts, add-ons and tools that use
  SculptForge only through its Python API, command line, MCP server or plug-in SDK may be under any licence;
  SculptForge itself stays GPL-3.0-or-later.
- **The Python package** (coming to PyPI as `sculptforge`; CPython 3.12-3.14 on Windows x64, macOS universal2 and
  Linux x86_64/aarch64): every command, the mesh, masks, face groups, paint, Parts, layers and selection sets as NumPy
  arrays, type hints, `sculptforge.CommandError`. Saves and exports write to a temporary file and replace the target
  in one step, so a failed or interrupted export never leaves a half-written file. Engine only: no window, no network,
  no port. Guide: The Python package; examples in examples/python.
- **Python wheels on the release page**: every release carries the `sculptforge` wheels (CPython 3.12-3.14, Windows
  x64, macOS universal2, Linux x86_64/aarch64), checked against their recorded checksums and build attestations and
  listed in the signed SHA256SUMS.txt; `pip install <wheel link>`.
- **Python scripts add to the interface** (`sf.ui`, Edit > Preferences > Scripts): actions (command palette, shelves,
  My Panel, keys) and panels of labels, buttons, sliders and check boxes under File > Script, drawn by SculptForge's
  own controls. **Run at start-up** (off, per script, only for files in the Scripts folder): the script's bytes are
  read once, hashed and run from memory; if they differ from the version you trusted, nothing runs, the status bar
  says why, and **Trust this version** brings it back. A studio policy of `"python": {"scripts": "never"}` also stops
  start-up runs. A timer on the main thread (`sf.ui.timer`) keeps other toolkits' windows, such as PySide, alive
  beside the app. Requested by Tpqz_ on Discord and chris_gardner on Discord.
- Gaussian splats show their view-dependent colour (spherical harmonics, degree 1-3, the 3D Gaussian Splatting layout)
  in the viewport, evaluated for the direction each splat is seen from (not on the Essential hardware tier, where
  splats keep their plain colour).
- What's New after an update covers every version since the one last used ("New since 0.13.5"): up to 8 feature cards,
  newest version first, then "and N more improvements" (opens the What's New chapter). A fresh install and Help >
  What's New still show the newest version.

### Changed
- The `sculptforge` Python module is now a package (`sculptforge/` with the compiled `_core` and type stubs), also in
  the VFX Reference Platform builds; `import sculptforge` is unchanged.
- Turning splats (Flip, Turn 90) and saving them as PLY or .splat, or exporting a turned splat object from Blender
  with Apply Object Transform, now turns their view-dependent colour with them instead of dropping it to the plain
  colour.
- **User Guide window** has the Learn pop-up treatment: a teal edge and top strip and the graduation cap icon in the
  title, and a page and contents a step off the app's panels, readable in every look (Preferences > Interface > Look >
  Pop-up colours: Plain keeps the old look).
- Keep Strokes Editable (experimental) now has its checkbox in Preferences > Performance; a tester reports Move
  results can snap back with it on, and we're checking (reported by ebarranco).
- Studio memberships: the first support response now comes within 12 hours (was 2 business days), in the support card
  and the Studios guide page.
- **Preferences > Tablet > Troubleshooting details** also lists the touch devices (a tablet's touch surface included),
  whether palm rejection is on, and how many wheel, finger-touch and pinch events reached the view.

### Fixed
- On a mesh of millions of triangles, the view switched to its lighter preview of the mesh from the moment the pen
  went down until the stroke's first dabs showed, so fine creases near the brush could fade out and pop back as a
  stroke began. With the view still, a stroke now keeps the full detail from its first frame; the lighter preview is
  only for turning the view. This is the likely cause of the strokes seen appearing beside the brush in #184 (reported
  by @HG4Science); we'll confirm with them on this version.
- With a graphics tablet, the S / U / O pop-up stood still while the pen moved above the tablet (it looked frozen) and
  only changed once the tip came down; a hovering pen now sets the value live like the mouse, and a tap keeps it
  without sculpting (#184, reported by @HG4Science).
- First start: the "Tuned for your machine" box answers its first tap or click. The membership card no longer opens on
  top of it (it waits, one box at a time: welcome, tier box, then the membership card), and no membership card, appeal
  or small card shows to a member or in the members-only Android build (for now). Reported by ebarranco.
- **Tool > Masking > Adjust on micro detail**: Invert, Blur, Sharpen, Grow, Shrink, Clear and All now change the micro
  level's own mask, the one its brushes and the viewport use (before, they changed only the base mesh's mask, so
  nothing happened on a micro level, with or without Keep Strokes Editable). Ctrl+click Blur and Ctrl+click Invert on
  the background work there too; each is one undo step. Reported by noved_.
- **Micro levels on OpenGL over D3D12** (Windows on ARM laptops, WSL): a few strokes on a micro level no longer make
  the graphics driver drop the GPU ("Removing Device"). On that layer the strokes' updates now go to the GPU as
  copies.
- **Smooth and Smooth Peaks on a Micro level with a big brush** left a regular lattice of fine creases along the micro
  triangles (most visible after a big Flatten). The brush now smooths every point of the level, as a small brush and a
  plain mesh do. A big Smooth on a Micro level now works at the level's own fine scale, like a plain mesh: it also
  smooths fine detail under the brush, which it used to leave as it was, while big forms smooth as on a plain mesh.
  Fixes #220.
- Windows: SculptForge closed with no message on opening or importing a file whose name has characters outside the
  system code page (gh#223, reported by @maxyui77). The window title, the status line, Open, Import and drag and drop,
  project open and save, the Sculpt Timeline sidecar and pack create/install now read and write names as UTF-8
  (core/Utf8Path.h). A command that fails with an error now says why in the status line instead of closing the app.
- **View jumps with the pen's side buttons** (#216, thanks @Calavera00): letting go of a side button that turned the
  view left that orbit's start state behind, so the next turn began from the view as the last one began (or about its
  old pivot) and the view shifted and zoomed while the brush ring stayed where it was. Both buttons, any action. A
  turn a mouse button began (KDE turns the pen's buttons into a right and a middle click) also follows the pointer
  once it moves it, instead of the pen's own samples driving it a second time.

## [0.13.7] - 2026-11-17

### Added
- **Alpha on the brush thumbnail** (#208): a brush's thumbnail in the shelf slots, the brush picker, the Library and
  the Ctrl-held tile shows the brush's alpha pressed into the clay ball in its stroke type (Dots and Lazy Mouse an S
  across the ball, Drag Stamp one stamp, Drag Dot one dab, Spray a scatter), with its Angle and Tile. Brushes that
  differ only by alpha tell apart at a glance. It follows the brush's settings and the alpha file (an edited image
  makes a new thumbnail), is made once and cached, and right-click > **Regenerate thumbnail** (shelf slot, picker,
  Library) makes it again. Thanks @nagdav853.
- "**Circle shape for Mask, Select and Cut** (#213, thanks @dCo3lh0): **Circle Mask** (Tool > Masking), **Select
  Circle** (Tool > Visibility) and **Cut Circle** (Tool > Cut) sit beside the rectangle and lasso in Tool, the Ctrl
  and Ctrl+Shift brush pickers and the stroke popup. Drag from the centre; the cursor sets the width and the height,
  so it can be an ellipse. Shift while dragging keeps it a perfect circle (Select and Cut already hold Shift: let go
  of it). Alt at the press draws Cut Circle from a corner; **Draw from corner** and **Keep round** in each panel set
  both for every drag. Symmetry, Mask Strength, Front faces only, the Cut modes and Alt (unmask, hide inside) work as
  for the lasso."
- **Portable data folder** (requested by Lex): a `portable.txt` file (or a `data` folder) next to the program makes
  SculptForge keep all its data in `<program folder>/data`, created on the first run; without it nothing changes. The
  Windows portable .zip ships with `portable.txt`; on Linux (AppImage) and macOS an empty `portable.txt` next to the
  AppImage or the .app does the same. The first run of a portable copy on a computer that has SculptForge settings
  offers **Import my settings and brushes** (a copy; the installed copy is never written to). On a read-only stick the
  status line says so once and the computer's own folder is used for that session. One-click updates of the portable
  zip carry the `data` folder along; the install script's copy stays per-user.
- **Python scripting in the app** (Edit > Preferences > Scripts, off by default): the console's Python mode and `.py`
  script files (the Scripts folder, listed under File > Script, and Run script file) run Python with the same
  `sculptforge` module as pipelines, against the open scene: `sf.document()`, `sf.run("command", ...)`, Parts, the
  mesh and selection data, brushes. Each line or script is one undo step; errors stop the script, never the app.
  Python is loaded only the first time a script runs, so it costs nothing at start-up or per frame. Nothing you open
  can start a script, AI tools and macros can't run Python, and a studio policy can lock it off (`"python":
  {"scripts": "never"}`). Requested by Tpqz_ on Discord and chris_gardner on Discord.
- The Python module's mesh arrays work without NumPy: they are lists of rows when NumPy isn't installed.
- **Exact values on every slider**: a double-click (Ctrl+click as before, a pen's double-tap too) on any slider or
  drag number opens a typed field: Enter applies, Esc cancels and keeps the value from before the first click, Tab
  goes on to the next field. The Level slider waits out the double-click before it switches, so a double-click
  switches once, with the typed number. Before, only Ctrl+click typed on sliders and a double-click only on drag
  numbers such as Part size. Requested by a member.
- **Hold Space to reposition a selection** (#214, thanks to fxrtst on GitHub): while you drag out a Mask, Select or
  Cut rectangle, line or lasso, holding Space slides the whole shape with the cursor instead of resizing it; let go
  and the drag sizes it again. Works in the Classic and Streamlined layouts, with a mouse or a pen.

### Changed
- The app's Python is a trimmed CPython 3.13: no test suite, Tk/IDLE/turtle, ensurepip, venv, help() topic pages
  (`pydoc_data`) or the interactive REPL editor (`_pyrepl`; the console has its own). Add packages to the Scripts
  folder's site-packages.
- The Scoop manifest keeps the portable .zip's `bin\data` folder (settings, brushes, library, layouts) across `scoop
  update`, now that the portable .zip carries its data beside the program (#170).

### Fixed
- Right-click menus and drop-down lists stayed open when you left-clicked elsewhere in the panel they came from; a
  click or pen tap outside now closes them, and one over the model starts no stroke (#210, reported by @Velisariy).
- **My Panel** (reported by Hameron on Discord): holding Alt and dragging a button or a section onto My Panel only
  worked when it was opened with its key. Opened from the Edit menu, the press closed the drop-down before the drop;
  in a window of its own, the main window's drag never reached it. Both take the drop now (an own window adds at the
  end of the panel).
- Two-finger twist on a touch screen or trackpad rolled the view against the fingers and ignored the rotation lock
  (Turntable, X axis, Z axis); it now follows the fingers and does nothing under a lock. New **Invert twist** option
  (Preferences > Input, off by default), reported by ebarranco.

## [0.13.6] - 2026-11-17

### Added
- **Benchmark scene pack** (`sculptforge --benchmark-pack DIR --out FILE`): the scenes in a downloadable pack
  (`bench/pack`, our own Creature Head divided to 5.8, 23 and 92 million triangles, the first of them the entry-level
  "floor" test) get the standard strokes, and one JSON result records the hardware (CPU, GPU, driver, RAM, OS,
  hardware tier), the SculptForge version, the pack's hash and, per scene and stroke, frame time p50/p95/p99, frames a
  second, stroke lag and the slowest frame. Scenes the computer has no memory for are left out and said so. The
  benchmarks page lists community results, sortable by hardware, sent in through a "Benchmark pack result" issue.
- **Windows installer**: a "Check for updates once a day" page (default on; silent installs keep it on). Its choice is
  applied to Edit > Preferences > Updates the first start after each install, and the installer's privacy line names
  what the check sends.
- Scoop manifest for the portable Windows .zip (`packaging/scoop/sculptforge.json`, checkver and autoupdate from the
  GitHub releases), kept at the newest release by the release script like winget, Homebrew and the AUR;
  `sculptforge-cli` is on the PATH and SculptForge gets a Start menu shortcut. Fixes #170 (thanks @NemoStein).

### Changed
- **Windows files** (the command-line tool and the installer, as the app already did): Properties > Details shows the
  product name SculptForge and the release's version, which Windows code signing through SignPath Foundation requires.
- **Append > Insert on the model** works on a mesh with subdivision levels (it used to stop with "Dynamic topology
  needs a mesh without subdivision levels"). The inserted piece (with its mirrored copies) is added as a new Part next
  to the active one, so no level is frozen or changed; the status line says so, and one Undo takes the Part away.
  Merge Parts joins it to the mesh after Freeze Levels, if you want it in one mesh (requested by a member).

### Fixed
- **Predictive strokes** (Preferences > Performance, experimental): on a dense mesh the stroke preview's head no
  longer jumps off the stroke when the pen's samples arrive in a burst. Pen and mouse samples are now timed when they
  happened, not when they were handled, and samples under 2 ms apart count as one instant. On the floor tier with a
  240 px brush on a 28M-triangle mesh, the preview now trails the pen by about 35 ms at p99 instead of about 230 ms.
  Thanks @Calavera00 (#216).
- **Heavy meshes:** a shortcut or menu command (Undo, Save...) or a new click right after a stroke no longer freezes
  the window while the stroke's last dabs are placed. It waits for them, and the status bar shows what is queued
  ("Finishing stroke: undo queued"). Esc cancels the queued commands. They run in order, once each, as soon as the
  stroke is done. The new click starts its stroke on the finished surface. Quitting and autosave still wait for the
  stroke.

## [0.13.5] - 2026-11-16

### Added
- Blender 5.3 supported by the Blender bridge (tested on Blender 4.2 LTS, 5.2 and 5.3 in CI).
- **Structured MCP results and scene resources** (`sculptforge-cli --mcp`): every `tools/call` result carries
  `structuredContent` (`ok`, `message`, `ms`, the active Part's `triangles`, `vertices` and `bounds`, `parts`,
  `activePart`, `undoDepth`, `canRedo`, scene totals) next to the text line, and `tools/list` gives every tool an
  `outputSchema`. Resources `sculptforge://scene`, `sculptforge://parts`, `sculptforge://part/{index}` (levels, micro
  level, materials) and `sculptforge://history` are read-only (no undo step), listed by `resources/list` and
  `resources/templates/list`. A studio policy that hides "info" tools hides the numbers and resources too, and reads
  go into the audit log.
- **Transactions for AI agents** (headless MCP server): `batch` runs up to 64 commands as one undo step and, at the
  first error, rolls back everything it did (the scene is exactly as before) and reports which command failed and why,
  with each command's result; `checkpoint_save`, `checkpoint_restore` and `checkpoint_list` name places in the undo
  history and walk back or forward to them, across Parts, without copying the scene. Every command in a batch passes
  the studio policy and the audit log as if called alone. `undo` and `redo` take a whole batch or restore at once.

### Changed
- **Studio membership** (Help > Support SculptForge, and the website): Studio is a personalized quote for the whole
  studio; the Founding Studio price is retired. **Get a quote** on the card opens the studio page, where the quote
  button asks for your team size, platforms and pipeline.

### Security
- Plugin sandbox runtime updated (security fix): wasmtime 50.0.1 to 50.0.2 (#219), which fixes a guest-triggered host
  abort and unbounded host memory growth.

## [0.13.4] - 2026-11-15

### Added
- **Appeal card**: a short, once-per-version note asks people who enjoy SculptForge to become members; "Not now"
  closes it. It shows at startup from the second start on, never to members or Studio builds, with update checks off,
  or in tests and renders; no counters or telemetry. Its link is tagged utm_campaign=in-app-appeal.

### Changed
- In-app membership links (Help > Support SculptForge, the top-bar heart, the update notice, the membership card, the
  quick tour, What's New, About) open the membership page with
  `?utm_source=app&utm_medium=in-app&utm_campaign=<where>`. Only the address the browser opens changes: no new
  request, counter or prompt.

### Fixed
- On Windows, saving could fail with "Access is denied" and your settings, shelf layout, brush edits or recent
  projects were silently lost on the next start (reports from noved_ and rand_gogh on Discord). Start-up no longer
  keeps the settings file open while it saves it, and every save that replaces a file now waits and retries for about
  a second when the file is busy (a virus scanner, a sync client) or marked read-only, and finally writes over it
  directly. If a save still can't land, the status bar says which file.

## [0.13.3] - 2026-11-15

### Fixed
- **Dynamic first stroke** on a dense Part (hundreds of thousands of triangles, a big brush, Detail toward large
  polygons) stalled the app for seconds, up to 20 s on a 9M-triangle scene (macOS wait cursor). Each dab looked at
  every triangle under the brush (100-380 ms a dab at 800k) and the first stroke sent the whole Part to the GPU every
  frame, rebuilding the coarse levels each time. A dab now looks at no more than the 100,000 triangles nearest its
  centre (a brush covering more is remeshed over the nearest, the rest follows as it moves), finds mirror partners on
  all threads, a remeshing stroke sends its changed clusters as patches, and the coarse levels are made once, after
  the stroke. Where face groups, borders or masks make most collapse candidates fail (a tester's 803k Part froze the
  app in the collapse pass), the candidates a pass tries per dab are bounded too. A Dynamic dab slower than 150 ms is
  logged (Help > Copy log). Reported by a tester on macOS.
- **Pick colour (C)** picked only from the selected Part, so over any other Part it did nothing or took the wrong
  colour. It now picks the colour of the nearest visible Part under the pointer (its texture or Vertex Paint; a Part
  without paint gives the colour it is shown in), and the status bar says why when there is nothing to pick (off the
  model, over a hidden Part). Thanks to phoenix for the report.
- **Quick Menu after a right drag** (thanks ebarranco on Discord): a right-button drag, or a pen side button set to
  Right click, opened the Quick Menu when it ended even though the view had turned. The drag was told apart from a
  click only by the steps the pointer reports; a pointer or pen driver that reports positions without steps never
  counted as moving. A drag now counts when the pointer is more than a few pixels from where it was pressed, by steps
  or by position, and a pen coming into range in the middle of a press starts the click again from its own position. A
  right click that stays within a few pixels still opens the menu.

## [0.13.2] - 2026-11-14

### Fixed
- **Pen side-button orbit** (#216, thanks @Calavera00): pressing a stylus side button to rotate (or pan) the view
  started the drag at the position SDL puts on the button event, the pen's last one it knows, which can be far from
  where the pen is; the first pen movement then threw the model across the view, or the press did nothing when that
  position was off the canvas. The drag now starts at the cursor the pen has moved, and the first movement after the
  pen comes into range never turns the view. A side button whose release never came (the pen left range or the window
  lost focus with it down) is let go as soon as the next pen event shows SDL no longer holds it, so the stylus no
  longer keeps turning the view or stops sculpting.

## [0.13.1] - 2026-11-14

### Fixed
- Moving or resizing Tube points (Fixes #215, thanks @maratcgartist) closed the app on a long tube (one whose full
  mesh has over 60,000 triangles): while a point is dragged the Part shows a lighter preview, and the World Size
  cursor still cast its pick ray into the picking tree of the full mesh, reading triangles past the end of the
  preview. A stale tree is now skipped and World Size waits for the rebuild. Also, one tube is swept within 2 million
  triangles (a Rope or Braid with a point dragged far could run to tens of millions), a drag or edit that cannot be
  swept keeps the last good shape, and autosave waits while a Tube point is being dragged.

## [0.13.0] - 2026-11-13

### Added
- **Tripo in Generate 3D** (with your own key): Tripo v3.1 / v3.0 from an image or a description (shape only, about
  $0.20 / $0.10). The key lives in the system keychain only; each service has one pinned address, a timeout, a capped
  wait and plain error messages; the model file is accepted only from the provider's own servers and checked before
  import (docs/ai-services.md). **Recommended models** list: price per generation, a quality note and a link to the
  provider's key page for each. **Free models that heal themselves**: the update check's feed now says which free
  Hugging Face Spaces are up, slow to start or switched off (no extra request); a switched-off Space is greyed out
  with the reason and a run moves to one that is up. When a paid service can't be reached or times out, the free
  models you already allowed run instead (never another paid service). **Remove flat background** now also cuts a
  plain backdrop (a flat colour, a vignette, a rounded icon plate) out of the picture before it is sent, so the models
  don't build the backdrop too; a picture with a busy background gets the tip "Best results: a single object on a
  plain or transparent background."
- **Say what you want** (F3 search): plain words with numbers run existing actions. `clay 40` (brush and size, `30%`
  for intensity), `intensity 30`, `size 40`, `mirror x`, `symmetry off`, `wireframe on`, `remesh 200k` (about 200 000
  triangles) or `remesh 300` (voxels), `hide all but head`, `show all`, `isolate body`. Typo-tolerant, matches the
  names in every shipped language and Part and custom brush names, shows "Clay - Size 40" before Enter and the
  action's shortcut in the result line afterwards. The last 50 commands are kept (Up arrow). Offline, no scripting:
  unknown input stays a normal search.
- **Shadows & AO** (Material > Viewport Shading in the PBR view, Preferences > Display): cast shadows from the key
  light (in PBR, the environment's brightest direction) and screen-space ambient occlusion, worked out from the drawn
  view, blurred with a depth-aware filter. Shadows and Ambient occlusion are each On, Off or Auto (the default: on
  from the Standard hardware tier up, off on the Essential tier and on phones and tablets); AO strength, AO softness
  and Shadow softness sliders; "With Lit Sphere shading" adds them to the Lit Sphere and studio shading. While you
  orbit or sculpt they step aside if the frame would fall behind, and come back when the view settles. Saved with the
  preferences; scriptable as `view_shadows`. Both off draws the view exactly as before.

## [0.12.16] - 2026-11-13

### Added
- **Pop-up colours** (Preferences > Interface > Look): pop-ups get a colour by role (a strip across the top, an edge,
  a tinted title bar and an icon after the title, on a surface one step lighter than the panels): tips and help blue,
  the welcome and the quick tour teal, What's New, the new-look card and the membership cards the SculptForge orange
  in every look, licence and merge confirmations amber, deletes and discards red. The colours follow every look and
  scheme (Classic, Forge Terminal, Phosphor, Blueprint, Match my Omarchy theme, light themes too), and each one is
  checked for AA contrast on its pop-up. **Plain** draws pop-ups as before; nothing moves either way. The User Guide
  (in the app and on the website) colours its callouts the same way, each with an icon and its label (Tip teal, Note
  blue, Not yet and Warning amber, Important red), and gives each part of the guide its own accent: the contents, the
  headings, See also and the previous / next cards.

### Changed
- **Subdivide** writes a line to the log (triangles before and after, and how long it took), so a report that ends in
  a refused Subdivide shows what the presses before it made.

### Fixed
- **A thin shell no longer shows dark specks while you orbit.** Make Shell on a dense model and a thin Thickness:
  while the view moved (Fast Navigation) or the model drew its lighter preview, the two faces of the shell were
  treated as one surface, so the inner face's dark side showed through as specks, or the shell collapsed to a single
  sheet; they cleared up at rest. A thin shell now keeps its faces apart in the moving preview and draws in full where
  the lighter preview would merge them. A user report.
- A mesh with a micro level (Geometry > Micro) drew nothing in the PBR view (Material > Viewport Shading > PBR): the
  environment and its lookup table shared texture units with the micro level's own data, so the graphics driver
  refused every draw. Lit Sphere and the other shadings were not affected.

## [0.12.15] - 2026-11-13

### Changed
- The crash log now notes a session that was ended from outside (Force Quit, the out-of-memory killer, a closed
  session) and records the terminal, quit and CPU-limit signals; a closed pipe can no longer end the app.

### Fixed
- **Android tablets** (reported on 0.12.14-beta.2): the Right Tray never opened on a tablet window under 1280 logical
  px (a 2000x1200 screen at UI scale 2.62 is 763), and neither tray opened upright. A narrow window now holds one tray
  at a time (at most 40 % of its width); a tap on a tray's handle opens it (closing the other) and a second tap closes
  it. A timeline track narrower than its margins no longer loops forever. Wider windows and the mouse behave as
  before.
- **Image to 3D / Text to 3D from an AI tool, the console or a script** no longer froze the whole window for the 30
  seconds to several minutes a hosted model takes, with no sign of progress (it looked like a crash, and
  force-quitting left no trace). The call now runs in the background with live status; the result opens when it
  arrives, and if the scene changed meanwhile nothing is replaced.
- **Free Hugging Face models** that are down, asleep or not answering no longer wait up to 15 minutes: after 4 minutes
  queued (or 7 minutes running) it says which model isn't answering and the next free Hunyuan3D model runs instead,
  with a note.
- Support, the website and other links opened from SculptForge on Linux (the AppImage on Omarchy) no longer start a
  pile of crashing Chromium windows. The browser now starts in the environment SculptForge was launched with, without
  the AppImage's own library paths, once per click (the same link twice within 2 seconds opens once), and also for the
  folders the app opens in your file manager.

## [0.12.14] - 2026-11-13

### Fixed
- **Android**: the welcome window on a phone held sideways ran off the bottom of the screen with **Close** below the
  fold, and a finger could only drag the window, not scroll it, so only the small X in its title bar closed it
  (Hameron on Discord). It is now a sheet inside the screen's safe area (camera cut-out, bars, gesture area) with a
  finger-sized **Close** pinned at the bottom, content that scrolls with a swipe (a swipe that starts on a button
  scrolls, it doesn't press it), and Back closes it, the membership card, What's New and the quick tour.
- **Help > Copy log to clipboard** was only in the command search (F3); it is now in the Help menu too, where an
  Android tester who can't open the app's folder looks for it.
- A bottom-shelf slot for one of your brushes still showed "missing" after a restart when the brush's name held one of
  the old words SculptForge renamed in 2026 (rand_gogh on Discord; the 0.12.13 fix covered renames and moves, not
  this). The shelf, the brush's key and its saved id now keep a brush's name exactly as you typed it, and a slot that
  an earlier version already changed finds its brush again by itself. If a slot still finds nothing, the log now says
  which name and id it looked for and the closest brush names.

### Changed
- **Android**: a mesh is drawn through the extension's multi-draw only when the driver lists the extensions that
  define it (otherwise one core draw call per range, and never a missing entry point), and the log records the first
  GL error a view draw raises and the first frames' triangle counts, for the empty 3D view some Mali tablets show (not
  confirmed fixed: testers).
- **Android**: the welcome's phone sheet needs a touch screen (a short desktop window with a mouse keeps its movable
  window).
- The view-draw GL error log (0.12.14 beta 2) stops after the first 300 frames on every draw path; the direct window
  draw makes no GL error query after that.

### Added
- **Tooling**: the UI test runner's step dispatch is a verb table and a switch (a 121-link `else if` chain hit MSVC's
  block-nesting limit, C1061, on the Windows build), and `scripts/check_else_if_chains.py` fails any `else if` chain
  of 100 or more under src/.

## [0.12.13] - 2026-11-12

### Added
- **Help > Copy log to clipboard**: copies the last 60 lines of the log as text, to paste into a problem report where
  the file can't be found or attached (Android hides its app folder from the Files app).
- **Human (male, A-pose)** starter mesh (File > New from Starter Mesh, Library > Tool > Starter meshes,
  `new_starter_mesh name=human-male`): an athletic adult man in A-pose, 180 cm, all quads (13 378 at the base cage)
  with edge loops round the eyes, mouth, shoulders, elbows, knees, fingers and toes, UVs, exactly symmetric, opened
  with two subdivision levels; the muscle definition (pec shelf, abs, obliques, deltoids, quads, calves) is a sculpt
  layer called Definition you can turn down. Built from the CC0 MakeHuman base mesh and its shape targets by
  tools/starter, the definition sculpted with our own brushes (not sculpted from scratch); docs/starter-meshes.md has
  the recipe and provenance.
- **Japanese interface** (日本語): menus, palettes, shelves, tooltips, Preferences, first-run and messages (3,200 texts),
  with the kana and kanji drawn from a bundled Noto Sans CJK JP subset (+170 KB). Brush, tool and product names stay
  in English. Computers whose language is Japanese start in it (OS-locale pick on the first start). Machine-translated
  and cross-checked; native review wanted.
- Japanese and Chinese text wraps at line ends without a closing mark (、。」) starting a line, an opening mark (「（)
  ending one, or a Latin name such as "Forge Spheres" cut in the middle.
- **Fine detail for AI agents (MCP)**: the server's instructions and the creature-head recipe walk an agent through
  block-out, secondary forms at about 1M triangles and detail at 3-6M, with brush sizes for each stage.
  **detail_pass** (pores, skin, wrinkles, scales, scars over a region or the whole Part; seeded, one undo step)
  refuses a mesh too coarse for the detail and says how far to subdivide. Detail presets (Detail Crease, Detail
  Wrinkle, Detail Pores, Detail Skin, Detail Scales, Detail Scar) work as brush names in stroke and stroke_screen
  without changing the user's alpha. **view_closeup** renders one spot up close along the surface, lit low, and
  reports the triangles there and the finest detail the mesh holds (read-only; in live mode the user's view doesn't
  move). Both servers, local only.
- **`--ui-test x.sfui --record out.mp4`**: a UI test script also writes every frame to a small mp4 (crf 23, `--fps`
  and `--size` honoured; needs ffmpeg), for before and after clips of a bug. `--ui-record` keeps the real-time
  launch-clip mode.
- Windows laptops with two graphics chips (Intel and NVIDIA or AMD) now start SculptForge on the faster one without a
  setting; **Preferences > Performance > Graphics card** and Windows' own graphics settings still decide if you pick
  one.
- **Shelf sliders** (masterfull95 on Discord): in Customize Shelves, Ctrl+Alt+drag on Guide Strength and Target Quads
  (Tool > Remesh) or Level (Tool > Geometry) drops the slider onto a shelf; it works there and is kept across
  restarts.

### Changed
- **Tool > Geometry > Micro Detail**: before Add Micro, the slider reads **New Micro 2 (83M)**: what Add Micro would
  make, not a level the mesh already has.
- A Japanese Get started page (sculptforge.app/getting-started-ja.html: download, switching the interface to 日本語, the
  first sculpt, basic keys, community) and a languages line under the download buttons.

### Fixed
- **Android**: a mesh shader variant the graphics driver refuses to build no longer leaves the model undrawn without a
  word: the app logs it once and draws with the next simpler variant, and the log now lists the GL vendor, shader
  language and limits (reports of a missing 3D model on two phones had no log to go on).
- **Android**: the welcome window fits a phone screen (its X and Close button were off the screen on a Pixel), no side
  panel opens on a screen as narrow as a phone held upright (one opened by dragging an edge took the whole screen and
  could not be closed again), the starting model is framed into the 3D view on a phone held upright (it filled the
  narrow view edge to edge) and again when the phone is turned, the launcher icon is the same cube on its dark tile,
  shaped by the launcher (it sat inside a white circle), and a touch whose lift was lost (switching apps, rotating,
  split screen) no longer leaves later touches ignored.
- **The Clay preview drew too much while you sculpted** (below the default Intensity, up to 1.4x the final pull): the
  stroke changed when the result caught up. The live preview now uses the same pull and plane as the final result.
  Clay Block's preview now follows its square tip and pull too, so it changes less when the result catches up.
- **Masks on Micro levels**: Move, the elastic Kelvin brushes and Detail Clone deformed the base mesh under a Micro
  level, which did not see the mask painted on the Micro level, so masked areas (a sphere's eyes) still moved. Masked
  areas now stay exactly where they are, with the soft edge of the painted mask, and a partial mask scales the move. A
  Move that reaches a mask moves the surface along its normals for that stroke (as Move along normals does); the
  Kelvin brushes and Detail Clone do nothing near a mask on a Micro level (a hint in the status line says so; they
  work as before elsewhere). A mask set on the Part itself (not painted on the Micro level) also protects the Micro
  detail. Reported by a user.
- **Vertex paint across subdivision levels**: a low-opacity stroke at a low level darkened the fine detail painted on
  a higher level to black and left a pale halo around it, because the low level's colour difference was added on top
  of detail that was not that colour. The stroke now goes up as the same blend (old colour toward the stroke colour at
  the stroke's amount), so detail it does not reach is unchanged and no channel ends outside the old and stroke
  colours.
- A bottom-shelf slot for one of your brushes no longer shows "missing" while the brush file is still on disk
  (rand_gogh on Discord). Each brush file now carries a hidden id, and the slot follows that id, so renaming the
  brush, moving its file into a folder inside the brush library, or a change of upper/lower case in its name no longer
  breaks the slot. Brush files from older versions get their id the first time the library loads (the file is saved
  again, with a copy in backups/). A brush you really deleted still shows "missing" and the slot stays until you
  remove it.

## [0.12.12] - 2026-11-12

### Added
- **Proof mode**: `sculptforge --benchmark standard-100m` runs the standard strokes on the same procedural head at 104
  million triangles (about 16 GB of free memory), and a result made with `SF_HW_SIMULATE` set records it in
  `settings.hw_simulate`, so a simulated hardware tier says so in its JSON.

### Changed
- 25 User Guide pictures re-taken on the current version, so they show today's panel names.
- The User Guide (in the app and on the website) reads like the site: each chapter opens with a hero picture and an
  "In short" box, long paragraphs are split into short ones, menu paths such as Edit > Preferences > Input show as
  chips, and Welcome starts with a card grid (Your first sculpt, Quick tour, What's new, Install, Get help). The
  membership details moved to a new Support and membership chapter. The guide's colours follow the current look, so
  light desktop themes read too.
- **Performance guide**: the "What to expect" table now shows dab times and view speeds measured with `sculptforge
  --bench` (4, 16 and 33 million triangles, median of three runs on an Apple M1 Pro laptop) and links their raw
  output; the figure for 100 million triangles is removed because it was not measured.
- The four home-page demo clips (UDIM tiles, layer transform, vector stamps, view keys) are re-recorded on the current
  version and back on the page.

### Fixed
- **Large Clay strokes showed each dab as a ring** (#196): on a form that curves away under the brush (a 120 px brush
  on a sphere) the middle of the dab stood above Clay's plane and stayed untouched, the dab lifted a ring, and the
  ring's edge was a crease, one per dab along the stroke. The plane now reaches the surface under the cursor and the
  pull is scaled by how much higher that is, so the middle lifts as it does on a flat surface and a stroke builds up
  about as much as before (a flat surface is unchanged). Light Clay strokes no longer leave a raised edge: on a
  strongly curved form they build up a little more softly than they did, because the ring they used to lift is gone (a
  heavy stroke moves the same amount of clay). Brush-pack Clay brushes follow the same plane.
- **Symmetry strokes whose two sides overlap** (a big brush near the mirror plane): the second side's plane now reads
  the surface the first side just left, so a Fast Big Brushes stroke matches the exact one.
- **Voxel Resolution in Customize Shelves** (masterfull95 on Discord, #191): Ctrl+Alt+drag on the Remesh palette's
  Resolution slider only moved the palette; it can now be dropped onto a shelf like any button, works there, and is
  kept across restarts.

## [0.12.11] - 2026-11-12

### Added
- **Palm rejection** (Android): fingers that land while the pen is in range, or in the 0.3 s after it leaves, are a
  resting palm and do nothing; a trackpad's fingers are never ignored. Off on desktop touch screens.
- **Android (early, members first; free for everyone on 26 November)**: SculptForge builds for Android tablets, phones and Chromebooks (arm64 and
  x86_64, Android 9 or later, OpenGL ES 3.2) as a sideloaded APK. Sculpt with a finger or a stylus with pressure,
  navigate with two fingers (pan, pinch to zoom, twist to roll), undo, save to the app's Projects folder and open any
  file through the system's document picker. The desktop layout for now; a tablet layout of its own comes next
  (android/README.md).
- **Palm rejection** (Android): fingers that land while the pen is in range, or in the 0.3 s after it leaves, are a
  resting palm and do nothing; a trackpad's fingers are never ignored. A pen that never reports leaving stops counting
  after 3 s. Off on desktop touch screens; **Preferences > Tablet > Ignore fingers while the pen is near** turns it on
  or off.

### Changed
- **Braid** (Tool > Tube) now builds round strands (two to begin with) that twist over and under each other round the
  curve, instead of flat ribbons. **Spread** sets the weave: 0 packs the strands together so they touch, 1 opens them
  up with longer turns. Saved braids look different. Requested by Artizmo on Discord.
- Release tooling: the members' beta is created in the insiders repository with its own tag target, so a beta no
  longer stops at "tag has not been pushed".
- Why page: the agents are described as testing for speed, stability and feel, with artists deciding what gets built.
- **Guide**: the install page now says Android is in early access for members, public on 26 November, instead of "no
  Android version".
- The start-up splash shows on every interactive start for at least 0.5 s (overlapped with start-up work), centred and
  floating, and fades into the main window. Turn it off in Preferences > Interface > Show startup splash.
- Four home-page demo clips and 25 guide screenshots showed old interface labels; the site leaves them out until they
  are re-recorded on current main.
- **Website home page**: a release's news appears once, in the announcement bar under the menu; the hero and the
  What's new heading no longer repeat it. The release card check (scripts/release.sh) looks for the bar, and a
  colon-chain tagline fails the guide check.
- **Website**: the home page and the About page now show what is built in: Blender round-trip, Gaussian splats with
  Blender 5.3, capture to sculptable mesh, quad retopology and baking, garments and cloth, and the optional AI
  brushes. Blender and splats lead in the hero on desktop and phone, with a six-tile "Built in" band below it.

### Fixed
- **Nudge and Palette Knife folded the surface over itself** (#198, #199): a second stroke across an area they had
  dragged, and a single Nudge stroke, left thousands of triangles folded over their neighbours (dark creases and
  specks). The material they push is now spread out again behind the brush; Palette Knife drags a little less per dab
  when its steps are long (at the default spacing it drags as far as before); Nudge slides along the plane of the
  brush instead of each vertex's own, noisy normal (which also keeps the two halves of a mirrored stroke identical),
  and holds back a move that would turn a triangle over while its brush covers up to about 12,000 vertices. In the
  close-up session the folded triangles fall from 1,444 to 607 (Palette Knife) and Nudge adds none (it added 4,972);
  on a replay of the same strokes Nudge goes from 5,347 to 0 and Palette Knife from 1,381 to about 620. Palette Knife
  still leaves creases where two strokes overlap. Cost: Palette Knife takes about 0.2 ms more per dab with a small
  brush and 40 to 50% more time with a very large one; Nudge about 1.2 ms more per dab with a small brush (the fold
  check), little more with a large one. Nudge reaches about 6% less far on a long stroke. Tendril is unchanged.
- The start-up splash never appeared on Wayland ("Window framebuffer support not available"); it is now drawn through
  an SDL renderer when the window has no surface, and fully drawn before the window is shown.
- **Spikes and streaks from stacked Crease and Inflate strokes** (#194): on a divided mesh (about 5 million triangles)
  Crease packs the triangles across its line, and Inflate, moving every point along its own normal, then flipped them
  (twenty overlapping strokes left about 2,000 folded triangles and needles). A dab that reaches such a packed grid
  now swells along the brush's normal instead; Inflate on an ordinary surface is unchanged.
- **Undo history and memory** (#202, slice 1; thanks @TheLycanFenrir): the undo history now fits the computer's free
  memory (a quarter of its total memory, never below 256 MB) instead of a fixed 1 GB that could run an 8 GB computer
  out of memory next to a very dense mesh, and a 64 GB computer keeps far more history. When steps must go, the status
  line says "Oldest N undo steps removed to free memory" (English, Spanish and both Chinese) instead of dropping them
  silently, and Preferences > Performance shows the live budget. Saving older steps to disk and unloading hidden Parts
  are planned for the rest of #202.

## [0.12.10] - 2026-11-11

### Added
- **Mouse orbit speed** in Preferences > Input (thanks hullalmiah on Discord): 0.1x-2x for mouse and trackpad rotation
  drags in every input style, including orbiting around the pointer; 1x is the turn as it was. The pen keeps its own
  View speed. Saved in the preferences.
- **Two-key window** (Preferences > Input): how long the second key of a two-key shortcut has, 0.35 to 1 s (0.4 s by
  default). The keys of a two-key shortcut can be pressed together, either one first, or one after the other. A key
  that is part of one runs its own action once the window is up; every other key runs at once.

### Changed
- Release tooling: the Discord release post has a header, the headline first and the release card as its image, with
  masked Download and What's new links instead of raw URLs.
- Release tooling: the release stage warns when the version's launch headline is missing, or when its keywords are not
  in the first highlight line and the What's New tagline; the promote puts the headline first in the GitHub release
  body, and stages the README's "New in" line.
- Release tooling: a staging CI run that fails in a test step gets one rerun of its failed jobs, and a test that
  passes on the rerun is logged as flaky instead of failing the release. A test that fails twice stays red.

### Fixed
- **Brush Size and Intensity** keep their value when the pointer goes past the canvas edge while you adjust (S / F, U
  / Shift+F), instead of snapping back to the old one; only a click on another control cancels.
- Crisp Flatten only cuts down now and never adds clay (thanks Hameron on Discord). Pen pressure no longer scales the
  Crisp Flatten cut depth (it left terraces across a facet), so a light-pressure stroke lands on the same plane.
  Surface below the plane is left alone at any depth, which also removes the scattered spikes, debris and stair-steps
  along the edges of its facets. The regular Flatten brush is still the one that fills dips. The brush's shelf preview
  is a little wider so the cut shows.
- **Generate 3D** (free Hugging Face models): Hunyuan3D 2, 2 mini Turbo and 2.1 and TRELLIS.2 now find their image and
  prompt inputs by name, so the Spaces adding or reordering inputs (Hunyuan3D now takes 13, TRELLIS.2 15) no longer
  breaks them. Everything else uses each Space's own defaults.
- **Symmetry with textured brushes** (#197): with X or radial symmetry the mirrored strokes of the brushes that stamp
  a pattern or an alpha (Dragon Scales, Skin Pores, Stone Carve, Wood Grain, Woven Cloth and about 25 more) now carry
  the pattern's mirror image, where they used to lay a different pattern on each side.
- two-key shortcuts also fire when both keys are pressed together (thanks Artizmo on Discord)

## [0.12.9] - 2026-11-11

### Changed
- **Tests** (contributors): a CMakeLists.txt edit that only adds new source files or a guarded `add_test` runs those
  files' tests in T0, not the whole suite; the mode matrix runs as four shards side by side; `stale_tree` runs on
  every change; a per-push tier (`SF_T0_TIER=push`: direct picks + start, sculpt, save and open) runs in about half
  the test time and is never the READY verdict; known flakes go in `tests/quarantine.txt` with an owner and a date,
  after which they block again.

### Fixed
- **Brush Size and Intensity** follow the mouse: press S (or F in the Blender style) or U, move the mouse sideways and
  the value changes live, with the ring drawn at the live size where you started (Intensity shows a disc inside it).
  Click or Enter keeps it, Esc or a right click puts it back (thanks hullalmiah on Discord).
- **Undo / Redo of a stroke on a dense model (#181).** Every Undo and Redo made the viewport send the whole model to
  the graphics card again and rebuild its distance-view cache, so the time grew with the model instead of the stroke
  (5.4M triangles with 3 subdivision levels: 470-600 ms per Ctrl+Z, now 20-30 ms in the frame; the upload itself 500
  ms, now 4-8 ms). Only the vertices the stroke changed are sent now. Thanks @TheLycanFenrir and @Devon0209 for the
  reports.

## [0.12.8] - 2026-11-11

### Added
- **Two-key shortcuts** (Preferences > Hotkeys, the >> button beside an action's key): press one key, then a different
  one within half a second (A then S). Added to the action's other keys; the same key twice is refused; a sequence
  another action uses asks first (Replace / Cancel); Backspace in that box removes only the two-key shortcuts. A first
  key that is bound on its own still works: it waits half a second and runs by itself when no second key follows.
  Requested by Artizmo on Discord.
- **Reference images** (View > Reference images; idea by Oslen on Discord): add one or more PNG or JPEG images (or
  drop them on the window while the section shows). Each sits **Behind the model** (fixed to the view) or **In the
  scene** (a plane at the front, side or top that turns with the view and fades out edge-on), with opacity, flips,
  lock and hide; **Adjust** moves it and scales it from its corners (Shift keeps its proportions). **Front + side...**
  makes a front and a side plane from two files in one click. They never take strokes or picks and are left out of
  renders, exports, thumbnails and the timelapse unless **Show in renders** is on. Projects keep them, embedded or by
  path; images over 4096 px are scaled down, files over 64 MB, 64 megapixels or 8192 px a side refused (read from the
  header, before decoding), 8 per project. An image a project names by path opens linked, with Embed off, so saving
  never copies a file from your computer into it unless you tick Embed. Scriptable: `reference_add`, `reference_set`,
  `reference_remove`, `reference_pair`.

### Fixed
- **App would not start on some Linux NVIDIA drivers** (0.12.5 regression): most likely the start-up splash left its
  own OpenGL context current, so the main shaders compiled in the wrong context ("Shader compile error" with garbage
  text, thanks @dCo3lh0 (#192)). The main context is made current again after every splash step, the splash draws a
  plain software surface, and a start-up shader error now says "no current OpenGL context" or "(empty driver log)"
  instead of random bytes.
- **A fast mouse or trackpad stroke right after a pen stroke** laid only 2 dabs (a mark at each end instead of a line,
  #195): while the pen is in range the mouse's motion is ignored, because some tablet drivers send stray mouse events
  beside the pen's, and that also swallowed a stroke the mouse had started. A stroke the mouse began now keeps all of
  its motion.

## [0.12.7] - 2026-11-11

### Added
- "**Alpha pool and jitter** (Sculpt > Alpha): **Scale jitter** and **Position jitter** per dab, kept per brush, and
  an alpha pool (`brush_alpha_pool`): a Library folder of images or a few picked alphas, one drawn at random for each
  dab or Drag Stamp, repeatable per stroke. Three procedural wood-grain alphas (Procedural Wood Straight, Cathedral,
  Weathered) are named as procedural, not scans. Each stroke now starts its Angle jitter from its own seed, so two
  strokes no longer jitter identically. Thanks Hameron."
- **Gaussian splats in the Blender bridge** (Blender 5.3+, which draws and imports splats but cannot export them):
  **Send to SculptForge** sends a selected splat object as a standard 3DGS PLY with its transform; **File > Blender >
  Send to Blender** sends the loaded splats back and updates the same object in place. Positions, scales, rotations,
  opacity and spherical harmonics (up to degree 3) are kept, nothing is baked. The add-on also adds **File > Export >
  Gaussian Splats (.ply)** and a drop handler for `.splat` files; older Blender versions get a message and the mesh
  bridge is unchanged. The exchange manifest has an optional `splats` key (older versions skip it). The CI add-on job
  now also runs bpy 5.3.0.
- **Crisp Flatten** brush in the Hard Surface pack (thanks _tfx on Discord): the plane is taken where the stroke
  starts and held for the whole stroke, and the edge is hard with a thin anti-aliased band (about 2.5 polygons wide),
  so one stroke cuts one flat facet and two meet in a crisp bevel. It cuts what is above the plane and fills only
  shallow dips, so it never builds a wall past a curving form. Works with symmetry, masks and Dynamic topology. Brush
  Lab recipes get **Lock plane** (off: the plane follows the surface) and **Crisp edge**, also as `planeLock` /
  `crispEdge` in .sfbrush files and `brush_create`.
- **Warnings for more destructive operations** (#173, thanks @TheLycanFenrir): Delete Masked, Remove Hidden, Split,
  Mirror, Make Symmetric and Merge by Distance rebuild the mesh and drop the subdivision levels, so on a Part with
  levels they now ask first, like Voxel Remesh, Quad Remesh and Decimate do (Freeze Levels and Proceed / Cancel).
  Ctrl+Z still brings the levels back, a Part without levels is not asked, and "Keep original" splits don't ask.
  **Preferences > Interface > Ask before dropping subdivision levels** turns the asking off or back on for all of them
  (and Subdivide).
- **Shift and Ctrl brushes**: Shift+click a brush on the bottom shelf (or in the brush picker) to make it the Shift
  brush, Ctrl+click one on the shelf for the Ctrl brush; the main brush stays. Each keeps its own Intensity, the tile
  shows a Shift / Ctrl badge and the status line names it. Shift+click Smooth, a mask brush picked with Ctrl held, or
  **Reset Shift brush** / **Reset Ctrl brush** in the command palette go back; Smooth's alternate smooth (#40),
  Ctrl+Alt unmask, the background mask rectangle and Ctrl+Shift are unchanged. Kept in the preferences; scriptable
  with `set_modifier_brush shift=trim ctrl=flatten`. Asked for by Cytrick on Discord.
- **Orbit around the pointer** (Edit > Preferences > Input, every key style; on for new installs, off for existing
  settings so their orbit doesn't change): a rotation drag that starts over the model turns the view about the surface
  point under the pointer instead of the scene centre, without the view jumping; the target moves to that point's
  depth, so zooming afterwards works there too (auto depth). Started over the background or on the axis gizmo's disc,
  it turns about the target as before. Turntable, orbit locks and Shift snapping are kept. The point is picked once
  per drag (thanks dm4nd on Discord).
- **Booleans between Parts** (Tool > Parts): each Part's **Boolean** (None, Add, Subtract, Intersect) is set from the
  mark in its row or its right-click menu; the shown Parts with one combine in list order, previewed live in the view
  (as you sculpt or move them on lighter meshes, on release on heavy ones). **Make Boolean Mesh** writes the result
  into a new Part, one undo step, with options to weld the seams, keep each source's face groups and give the cut
  faces a face group of their own. The Boolean is exact (watertight when the Parts are; faces away from the cut, with
  their face groups, vertex paint and UVs, are kept as they are; flush and coplanar faces handled), with a voxel
  fallback for Parts that aren't closed (the status line says which it used). Saved in projects. Commands
  `part_boolean`, `make_boolean_mesh`, `boolean_parts` (scripts, Python, MCP). Requested by foirgairwolf and GABO on
  Discord.
- "**My Panel** (Edit > My Panel; Requested by Hameron): hold Alt and drag a button or a section's title from any
  palette or shelf into a panel of your own; a section keeps all its live controls. It sits in a tray or its own
  window like any palette, or floats at the cursor on F4 (rebindable; Esc closes it). Alt+drag reorders, dragging an
  entry out or right-click removes it, and it is saved with the layout."
- "**Smooth Peaks** brush: smooths like Smooth, but only brings down the vertices that sit above the average of their
  neighbours (along their normal); valleys are never filled. Works on the mesh and on micro levels, with masks,
  symmetry and alphas. Shift-smooth still uses the plain Smooth. Requested by ABHITAR."
- **Strands** (Tool > Tube): Rope and Braid take 1 to 8 strands (3 as before); a rope of one strand is a spring, and
  Spread opens it. `tube_set` and `tube_new` take `strands`.
- **Repeat along curve** (Tool > Tube, with a Tube or Curve Part active): pick another Part and its copies are laid
  end to end along the curve as a new Part, with Spacing (1 end to end, less overlaps them like chain links) and Turn
  (each copy turned that many degrees more than the one before; 90 for chain links). One undo step; the curve and the
  Part are kept. New command `tube_repeat`. Requested by Artizmo on Discord.
- **A leaner Welcome**: about half the words, the 10-minute lesson first with the Quick tour beside it, the same
  looks, keys, starter meshes and AI On/Off. The privacy line is one sentence ("Your art is never uploaded or used for
  training.") with Details for the full text. Beside the User Guide, small grey icons for Discord, GitHub, X, Bluesky,
  Instagram and Facebook (also in the About header): a click opens that page in your browser, and the app makes no
  request to any of them on its own.
- Layout autosave (thanks raffaele_3d_design on Discord). `ui.json` keeps the layout in use ("layout") and the Save
  Layout one ("layoutSaved"); older files read as both. Revert to Saved Layout returns only the layout, not shortcuts
  or preferences. Reset Layout, `--reset-layout` and Reset Layout and Shortcuts still win, and Revert still returns to
  the Save Layout one afterwards. The console, Library and Customize Shelves being open are not part of it.
  `ui.prev.json` and `ui.prev2.json` keep the two copies of `ui.json` from before the last sessions that changed the
  layout.

### Changed
- **Braid** strands are now flat ribbons that pass over and under each other instead of three round strands like a
  rope. A saved braid keeps its stored mesh until the tube is edited, then it is rebuilt in the new look. Requested by
  Artizmo on Discord.
- The membership links in the app (Become a member, the yearly Member checkout, Studio) carry a source tag,
  `client_reference_id=app-card`, so a checkout started in the app is attributed to it. Nothing else is sent; no
  tracking, no new preferences.

### Fixed
- Layout edits (Customize Shelves, trays, palettes) were lost on quit, a crash or Revert unless Save Layout was
  pressed first (reported by raffaele_3d_design on Discord).
- SpaceMouse (#110, thanks @fenixpoints): a SpaceMouse that SDL listed but could not open (3DxWare held it) was never
  tried again until it was replugged; SculptForge now retries every 3 seconds. Running alongside 3DxWare and the Wacom
  conflict are still open.
- **Threads above 16** (#184, thanks @HG4Science): the saved count was read after the built-in stamps had already
  started the thread pool at the default 16, so a 48-thread machine kept using 16. The saved count is now read before
  anything starts the pool.
- **Undo / Redo of a whole-model step on a very dense mesh (#181).** A step that replaces the mesh (Voxel Remesh and
  the other tools that remesh) now keeps the old mesh's BVH with it, so undo and redo swap the two instead of building
  a tree again (0.7 s of a 12M-triangle undo, now 0 ms; the tree isn't counted against the undo byte budget, so it
  doesn't push the remesh step out of the history). Stroke undo and redo were already O(touched vertices); tests now
  hold that (time and step size). Undoing a Dynamic Topology stroke no longer builds the tree again either: only the
  triangles the stroke changed are updated (115 ms to 23-30 ms at 1.3M triangles, and it no longer grows with the
  whole mesh there). Thanks @TheLycanFenrir and @Devon0209 for the reports.

## [0.12.6] - 2026-11-11

### Added
- **Garments: drape on the body** (Tool > Garments > Drape on the body, `garment_place`, `garment_drape`): each panel
  placed by a click on the body (in front of it, facing the view; Turn, Wrap, Gap), saved with the pattern; the sewn
  pattern simulated live on the visible Parts (rest shape = the flat pattern, seams pulled shut).
- **Garments: Convert to Part**: the draped garment as the Part "Garment": seams welded, UVs from the flat pattern,
  the pattern's thickness, one undo step.
- "**Save Visible Parts As...** (File): saves a new .sfproj with only the visible Parts (their materials, layers,
  folders and linked copies kept, the cameras and settings too). The open project and its file stay as they are. Parts
  with streamed detail need Save As for now. Requested by phoenix."
- **Featured creator** card in the Welcome window: a picture, the video's title and creator, and Watch (opens the
  browser; no embedded player). The list is `featured.json` beside `latest.json` on the same host, read with the daily
  update check and kept with its thumbnails in the preferences folder; a different entry each start, the x hides one
  for good. Watch links go only to https youtube.com, youtu.be and vimeo.com, thumbnails only from sculptforge.app;
  nothing is shown when the list is empty, the site can't be reached or update checks are off. First featured: askNK.
- **Reset Layout** (Preferences > Saving & Layouts, command palette): the built-in shelves and trays with every panel
  back in the main window, shortcuts and preferences kept. `sculptforge --reset-layout` does the same at start. A
  shelf widget (colour picker, brush tiles, sliders) taken off a shelf is listed there with a Put back button.
- **Mask colour** (Edit > Preferences > Interface): choose the colour masked areas show in the viewport; **Mask
  darkness** sets how much of it shows, **Reset** goes back to the default darkening look. Saved in the preferences.
  Requested by ABHITAR.

### Changed
- **Startup splash**: the start-up is also checked just before the first frame (a slow first frame or panel restore
  showed no splash), and once the splash is up it stays at least 0.7 s so it is seen, not flashed. A start that is
  over within 0.3 s still shows no splash and gets no added wait. `SF_SPLASH=1` (environment variable) shows it on
  that run whatever the start-up time or the preference, for 0.7 s at least, to see it on a fast computer.

### Fixed
- **Alt+click to select a Part** (also Triple-click and Alt+Q) often missed thin, small or distant Parts, and a
  trackpad click that moved 4 points began a stroke instead. The pick now takes a Part within 8 points of the pointer
  when it is in front of the Part being sculpted, and a click may move 6 points (reported by phoenix on macOS).
- **Drape**: cloth resting on a faceted body no longer creeps sideways
- **Drape** on a figure modelled in centimetres or millimetres (the Full Body starter, most scans): the Units per
  metre slider now starts from the size of the scene (centimetres above 20 units tall, millimetres above 600) instead
  of 1, so the cloth falls and folds at a real-world speed instead of as if the figure were 100 times its size. Move
  the slider to set it yourself; the `cloth_drape` command still defaults to 1.
- A project whose Part list is empty no longer fails with "Project has no valid Part list"; it opens as an empty scene
  (settings, lights, cameras, views and shelves load) and saves back the same.
- The guide's 3D printing section pointed to File > Bridge > Export STL; Export STL is under **File > Export**.
- **Pan and zoom keys did nothing** (0.12.5: the keys' glide ran in the test runner's frame loop only, never in the
  app's own; reported by Artizmo on Discord). A tap now moves the view about a tenth of a second's worth, a hold
  glides, on the default and on rebound keys. Tests: `ui_key_nav_loop` drives the app's real loop
  (`--measure-key-nav`), `ui_key_nav` the rest.
- Revert to Saved Layout, Reset Layout and Import Interface run between frames instead of inside the palette that
  asked, so they can no longer swap the layout under it (reported by phoenix and raffaele_3d_design on macOS,
  Discord). Unsaved work is autosaved first; the first autosave of a session keeps the previous session's as
  `autosave.prev.sfproj` (Library > QuickSave), and the Restore prompt offers it.
- **Vertex paint lost on a subdivision round trip**: fine colour painted at the highest level was overwritten with the
  interpolated low-level colour after painting at a lower level and stepping back up. A low-level stroke now goes up
  as a blended delta added to the colour the higher levels already hold (vertex paint, Base and paint layers). Undo
  across levels and Voxel Remesh colour transfer are covered by tests. Reported by masterfull95 on Discord.

## [0.12.5] - 2026-11-10

### Added
- **Startup splash**: when start-up takes longer than about 0.3 s, a small window with the SculptForge bust, the
  wordmark and the version shows until the main window has drawn its first frame; the main window starts hidden
  instead of empty. Never in headless runs, tests or benchmarks (SDL_VIDEO_DRIVER=offscreen). **Preferences >
  Interface > Show startup splash** (on by default). Splash design idea by @lowenski (#176).

### Changed
- **Pan and zoom keys** (Ctrl+Numpad 4, 6, 8, 2, Zoom in/out) glide: a held key eases in and out (about 0.12 s each)
  and moves by speed x time every frame, so a 1-second hold covers the same distance at 30 and 144 fps, instead of a
  step, a quarter-second pause and then the hold. No OS key repeat is involved (requested by Artizmo on Discord).
- The guide's Welcome chapter says membership early builds (each release about two weeks early) start with SculptForge
  2027, the name of the official launch. Version numbers are unchanged.
- **Testing**: end-to-end modelling scenarios (tests/e2e) run inside the existing test suites: sculpting, Voxel Remesh
  at 2M triangles, Extract, shelves, paint, tubes, cloth, Parts, export round trips, preferences and quitting. Nothing
  changes in the app.

### Fixed
- Generate 3D: when a free Hugging Face model finishes without a model, or refuses the job, the panel now says so in
  red under Generate, with the service name (it used to show only in the status bar, so it looked silent). Text to 3D
  on the two free Hunyuan3D Spaces is switched off by their owners; the message says that and points to Image to 3D or
  another provider. Photos from the phone use the same message.
- **Member builds** (Preferences > Updates): the GitHub sign-in always ends with a visible message, including an
  account that is not yet on the member list or has an invitation to accept, a declined sign-in and an expired code
  (reported by a member). The sign-in's polling also retries a GitHub 5xx or rate limit instead of stopping. The
  device flow is now one tested function (all outcomes, `slow_down`, expiry, cancel).
- **Quitting with Alt+F4 on Linux** (#183, X11): the window now stays until Alt and F4 are released (2 seconds at
  most). Closed while they were still down, the held key repeat or the release reached the desktop behind it, where
  Alt+F4 can be Log out. Stopping a helper program (splat trainer, COLMAP, ffmpeg) also can only signal that helper
  now: never our own process group, never everything (a pid of 0 or -1), never one that was already gone.
- With **Rgb** on, a Sub stroke (Alt, or Sub toggled) laid no colour: it painted back towards white instead, so only
  Add strokes coloured the Part. Sub now lays the colour like Add, with the same alpha and Colour intensity, for every
  brush and stroke type. The Paint brush itself still paints back to white on Alt.
- **A custom brush lost from the bottom shelf** (rand_gogh): a slot whose brush wasn't loaded kept its name and looked
  usable. It now shows a missing mark with a tooltip, finds the brush again if its file comes back (or is in the new
  backups folder), and Remove from shelf clears it.
- **Brush files are saved more safely**: a save that doesn't fully reach the disk no longer replaces the good file,
  the file being replaced and a deleted brush are copied to `backups/` in the brush library first, a brush file that
  can't be read is kept (and listed) and restored from that copy, and brushes that exist only in this session survive
  a library reload (installing or switching a pack).
- **Thread count capped at 16** (#184): a Threads value set by hand (Preferences > Performance, or
  `set_performance_override threads`) above 16 is used at the next start, up to the computer's hardware threads; the
  default is still every hardware thread up to 16. The paint-layer, transform, multires and texture loops follow the
  same count.

## [0.12.4] - 2026-11-10

### Added
- Shortcuts ask before they take a key. Press a key that another action uses and a Replace / Cancel box names that
  action (Enter replaces, Esc cancels); before, the key moved silently. Requested by Artizmo on Discord.
- A changed shortcut has a reset arrow beside it in Preferences > Hotkeys that puts its default back (and takes that
  default from whoever holds it now).
- Pan left, Pan right, Pan up and Pan down (Ctrl+Numpad 4, 6, 8, 2 by default, in every key style, bindable in
  Hotkeys). A press steps; holding the key keeps moving, and so do Zoom in and Zoom out. Preferences > Input > Pan and
  zoom key speed sets how fast.

### Changed
- **Front faces only** (Brush palette) is easy to leave on, and then Smooth and every other brush skip the inner side
  of a thin or Extract-made Part, so spikes inside look unreachable. While it is on, the brush cursor carries a "Front
  faces only" tag and the Brush palette starts with "Front faces only is ON" (a tooltip says it skips hidden and inner
  surfaces) and a Turn off button. Reported by rand_gogh, who found Shift-smooth "does next to nothing" until the
  option was unticked.

### Fixed
- Ctrl+Alt+click on a shelf button no longer starts a shortcut change when the pointer moved (a customize drag rebound
  keys such as F). Reported by Fenix on Discord.

## [0.12.3] - 2026-11-10

### Added
- **Language on the first start** (#44): the first start reads the operating system's interface language (Windows
  display language, macOS preferred language, `LC_ALL` / `LC_MESSAGES` / `LANG` on Linux) and, for Spanish,
  Traditional Chinese (zh-TW, zh-HK, zh-MO, zh-Hant) and Simplified Chinese, starts in it with a one-time note,
  "SculptForge is in Español. Change", in that language and in English. Any other language stays English, and the
  welcome (also Help > Welcome) has a Language row with the four names in their own script that switches live. Never
  on a headless display, in tests, renders or demos, or twice.
- **Turn a Slide Stamp with a key** (#175, thanks @Devon0209): with the Slide Stamp stroke, hold Shift after the drag
  has begun and the stamp stays where it is while its alpha turns toward the cursor; let go and it slides on with the
  turn kept. The turn belongs to that stroke and the brush's Angle is not changed. Shift held at the press still
  smooths. **Edit > Preferences > Input > Slide Stamp rotates with** picks Shift, Ctrl, Alt or Off.

## [0.12.2] - 2026-11-10

### Added
- **Curve Part** (Tool > Tube > Result > Curve; `tube_new curve=true`): a guide line drawn on or over the surface,
  with editable points, **Resample** (`tube_resample count=N`, exactly N evenly spaced points) and **Tube from curve**
  (`tube_from_curve`), which uses the Tube tool's sweep. New Tube profiles **Rope** and **Braid** (three strands round
  or across the curve) and **Sleeve** (hollow, open ends), and the **Twist**, **Spin** and **Spread** modifiers
  (`twist`, `spin`, `spread` in `tube_new`, `tube_set`). Requested by Hameron, GABO and Artizmo.
- **Origin tools** in the Gizmo panel (requested by Ziel on Discord, with the Origin tools idea from @Devon0209):
  **Center on origin** moves the Part's bounding-box centre to 0,0,0 and **Drop to floor** rests its lowest point on Y
  = 0, each one undo step per Part, with **All Parts** together. Also the commands `center_on_origin` and
  `drop_to_floor` for scripts and the AI assistant.
- **Frame keys** (idea by fenix on Discord): with the Classic sculpting keys and more than one Part, F frames the
  active Part and F twice within **Frame double-tap** (Preferences > Input, 400 ms, 0 = off) frames the whole scene. A
  scene with one Part frames as before. **Frame scene** is a bindable action.
- **Unlit view** (#168, thanks @nagdav853): <kbd>Alt</kbd>+<kbd>L</kbd>, Render > Materials > Unlit and the right
  shelf's View list (`set_unlit`; the right shelf has no room for another default button, but Customize can add one)
  show vertex paint, texture paint and the PBR base colour with no lighting, Lit Sphere or PBR shading. The mask tint
  and wireframe still draw; the status bar shows Unlit while it is on. Saved with the project.
- **Wood brush pack** (a seventh built-in pack, ten brushes: Weathered Planks, Raised Grain, Splinters, Wood Chaff,
  Grain Cracks, Check Split, Knot, End Rings, Plank Seams, Board Gap) with six new procedural alphas (Weathered Grain,
  Splinters, Grain Cracks, Knot, End Rings, Plank Seams) that work with any brush. Requested by Hameron.

### Fixed
- **Customize Shelves** (Ctrl+Alt+drag): buttons that don't apply right now (the Front option, Vertex / Texture paint
  without a texture) and the shelf's value fields (Size, Intensity, Detail) can be moved again. Reported by fenix on
  Discord and MasterFULL on Discord.
- **Right shelf** with the console open: the view toggles fold into the View button only when the shelf really is too
  short, and unfold only for a taller shelf; the buttons grow back only for a taller shelf, so the shelf should hold
  still (reported by Hameron; please say if it still moves).
- **Drape**: sewn seams stay closed where the cloth rests on the body (a T-shirt's waist and armpit seams stay within
  about 4 mm instead of opening to 6-9 mm), and a drape with one particle flipping between two spots a millimetre
  apart now comes to rest.
- **Shift-smooth used the wrong Intensity** (#180, thanks @nekirk11): Shift with Drag Stamp strokes smoothed at the
  main brush's Intensity instead of Smooth's own, and the Intensity slider turned back to the main value as soon as
  the stroke began (so Smooth Intensity 10 looked like 80). Every stroke type now reads Smooth's value when Shift made
  it a smooth stroke.
- **Stencil** in the SculptForge layout: Sculpt > Alpha > Stencil shows Adjust and Tile again, and the Remove (X)
  button (they sat past the panel's right edge, so only the Classic layout had them). Thanks MasterFULL on Discord.

## [0.12.1] - 2026-11-09

### Added
- Focus Detail in projects: **Divide to Micro** past 300 million micro triangles streams the new level from a detail
  file (`.sfdetail`) instead of holding it all in memory; full detail loads where you look and sculpt. Save writes
  `<project>.sfdetail` beside the `.sfproj` (only the changed tiles, compacted once half the file is garbage) and
  opening the project streams from it again. Project format 9 (only for projects with a streamed level). Linux and
  macOS for now: Windows keeps such levels in memory, and a project with a streamed level opens on Linux and macOS
  only until Windows streaming lands.
- **Panels in their own windows** (multi-monitor): any palette, the User Guide and Controls open in a window of their
  own from the new icon in their header or toolbar, to keep on another monitor or a pen display. Where each window was
  is remembered between sessions (per computer, panels.json, not in shared interface files); a monitor that has gone
  brings the panel back beside the main window. Shortcuts keep working while a panel window has the keyboard. **Reset
  panel windows** (Preferences > Saving & Layouts, command palette; also part of Reset Layout and Shortcuts) puts
  every panel back. On Wayland the compositor places the windows (their size is remembered, not their position).
  Requested by Richard Throgmorton (MakIt3D), Founding Member #1's Member Request.
- **Voxel Remesh up to 4096** (foirgairwolf on Discord): **Tool > Remesh > Resolution** and the `remesh` command go
  from 32 to 4096 (was 512). The slider keeps two thirds of its travel for 32-512 and a sixth each for 528-2048 and
  2112-4096; Ctrl+click types a number. Above 512 only the voxels near the surface are stored (8x8x8 bricks), so
  memory grows with the surface, not the volume, and the result is the same surface the full grid would make. A
  sculpted head remeshes at 1024 into about 5.6M triangles in about 3 s, at 2048 into about 22M in about 9 s.
- **Triangle estimate** under the Voxel Remesh Resolution slider (*About 1.6M triangles*), live as it moves; above 512
  it also shows the memory needed, in red when more than is free.
- **High resolution remesh** confirmation: the first remesh above 512 shows the estimated triangles and memory (Remesh
  / Cancel); it asks again after the Resolution goes back to 512 or less. A remesh that won't fit in the free memory
  doesn't start (the app and the `remesh` command both say how much it needs); it is cancellable with progress
  throughout.
- Voxel Remesh, Quad Remesh and Decimate ask before they drop your subdivision levels ("This drops 3 subdivision
  levels"), with Freeze Levels and Proceed or Cancel, and Don't ask again. Nothing changes on a Part without levels.
  Thanks @TheLycanFenrir (#173).

### Changed
- **Forge Spheres** Draw builds without switching modes: a click on a sphere grows a new one, a drag on its body moves
  it and a drag on its rim resizes it (the cursor and a tag beside it say which); each drag is one undo step. Move and
  Scale work as before, and Drag places child (or Ctrl+drag) still grows and places a new sphere in one drag. Thanks
  @tristratos (#167)
- **Founding Studio** is now for the first 5 studios (was 10): a personal quote, on the Help > Support
  card, the user guide's Studio membership and docs/studios.md.
- **Keyboard and mouse** guide: Option is Alt on macOS, and how to make Option Alt and Cmd Ctrl when the Windows
  version runs under CrossOver or Wine on a Mac (their Mac driver sends Cmd as Alt by default; thanks @fenixpoints).
- Focus Detail (experimental, `--focus-detail`): the GPU now keeps a small record per tile (coarse grid and edges) and
  full-resolution grids only for the tiles drawn close up, within a fixed pool; coarse tiles are shaded at their own
  level, so a streamed level opens shaded at once instead of shading every full grid first.
- Website: the Membership page thanks every Founding Member by their credit name (the same list as the Members page),
  and `build_site.py --supporters` rewrites that line with the list, so a newly credited founder shows up in both.

### Fixed
- Focus Detail: saving a project with a streamed level kept only the coarse detail; bake, displacement export, surface
  noise and copies of a streamed level now use full detail.
- **Find Problems > Fix all** left non-manifold edges and opened holes on messy meshes, such as a rough remesh
  (foirgairwolf on Discord). Solids touching along an edge now come apart closed, Fix all repeats until only holes are
  left, the Holes Fix never makes other problems or leaves more holes than it found, and the panel says what couldn't
  be fixed and why. The inner wall of a hollow (or an eye inside a head) is no longer counted as flipped.
- **Alpha stamps leaving gaps on curved meshes** (#174, thanks @Devon0209): a large Drag Stamp or Slide Stamp (any
  alpha, sculpt or paint) only reached the vertices within its radius in space, so where the surface curved away from
  the view part of the stamp's footprint stayed untouched. The stamp now also takes the visible surface under its
  footprint.
- Clay, Clay Block, Flatten and Trim on micro levels have a safeguard against stretched triangles on big moves: points
  facing away from the brush plane stay put, and no point moves more than a quarter of the brush per dab. Ordinary
  strokes look and feel the same.
- **Drape** settles where it used to keep twitching: cloth pressed into a narrow fold of the body (an armpit, the
  inside of an elbow) stays put instead of bouncing between the two sides, and sewn seams no longer pull the cloth
  through the body while they close. It now runs until the cloth has really stopped, which can take a moment longer
  (still under 10 s for a 2M-triangle body).
- Solo in the Parts panel now remembers which Parts were shown when it began and restores exactly those on exit, so
  Parts hidden beforehand stay hidden (also across save and load while in Solo). Thanks MasterFULL on Discord

## [0.12.0] - 2026-11-08

### Added
- A first-use notice before the first request to each third-party AI host (Pollinations.ai, each Hugging Face Space
  family, fal.ai, Meshy, Hyper3D, a remote OpenAI-compatible server or ComfyUI), drawn inside the AI Brush or Generate
  3D panel (no dialog): what is sent, the host, who pays, and **Allow** / **Use local instead** (a running Ollama, LM
  Studio or ComfyUI) or **Set up local** / **Cancel**. Nothing is sent before Allow: the request functions refuse on
  their own, so scripts, `sculptforge-cli` and AI tools get the same refusal until the service is allowed in the app.
  Allow is kept per service in `ai.json` (`sendAllowed`); **Preferences > AI > Online AI services** lists each one as
  Allowed, Asks first, or set by the studio, with **Revoke**. Servers on this computer (localhost, 127.0.0.1, ::1)
  never ask. A studio policy pre-allows what its `ai.providers` / `ai.endpoints` list and its "no" wins over an
  artist's Allow. The guide's interface chapter has a plain "What leaves your computer" table. No new network host,
  key or server.
- **Cloth brush**: simulates the surface near the stroke as fabric (our own XPBD cloth solver, docs/design/cloth.md):
  Drag pulls it along and it buckles into folds that keep their length, Push presses it in (Alt pulls), Settle drapes
  it under gravity, Grab holds what it took and drags it (Move-like), Expand / Pinch spread or gather it, Inflate adds
  fabric so it balloons and wrinkles. Soft body springs it back toward its shape; self-collision keeps folds from
  passing through each other. Fabric presets Silk, Cotton, Denim and Leather; collides with the other visible Parts;
  masked areas hold like pins; symmetry, sculpt layers, one undo step per stroke. Asked for on YouTube.
- **Drape** (Tool > Drape, `cloth_drape`): the active Part simulated as cloth (our XPBD solver) until it rests on the
  other visible Parts; fabric presets, real-size scale (units per metre), pins from the mask, Simulate / Pause / Keep
  / Reset with a live view, one undo step. The cloth doesn't pass through thin, sharp shapes (needle tips, fingers,
  curls) or through the body when it falls fast. Tip: drop the cloth from in front of overhanging shapes (beards,
  chins), or it settles behind them.
- **Crease** / **Uncrease** in Tool > Geometry > Edges (#108): a crease value (0..1, 1 = fully sharp) on the selected
  edges of the base level, one undo step each, saved in the project (an optional blob: older versions open the file
  without creases) and kept on the base while stepping levels. Creased edges are drawn in blue on the base level in
  every mode. The `edge_crease` command does the same from scripts. **Add Level honours creases** (Catmull-Clark and
  Loop semi-sharp creases: sharpness 10 x crease², s - 1 per level, fractional blending): creasing at Level 1 under
  existing levels reshapes them with their detail; Remove Below keeps what is left of the creases on the new base.
  Without creases subdivision is bit-for-bit unchanged. **USD** export / import carries them (`creaseIndices` /
  `creaseLengths` / `creaseSharpnesses`, `subdivisionScheme` catmullClark or loop on a creased cage); glTF, OBJ, FBX,
  PLY and STL have none (documented). Thanks _tfx on Discord for asking; the plan for edge creases is @NicTanghe's
  (#108).
- **Edges mode** (Tool > Geometry > Edges, #108): picks edges of a Part's base level (Level 1; a Part with levels
  steps down to it) on the model: click selects the edge under the cursor, Shift+click adds, Ctrl+click removes, a
  double-click takes the edge loop (across quads, or along an open border). **Select by Angle** selects the edges
  whose faces meet at more than the Angle (30 degrees by default), optionally **only within the selection**; **Grow**,
  **Shrink**, **Open Edges**, **Invert** and **Deselect All**. Quad diagonals are never edges. The `edge_select`
  command does the same from scripts. Thanks _tfx on Discord for asking for select by angle; the plan for edge creases
  is @NicTanghe's (#108). Creases themselves come next.
- **Pattern window: Templates and Print** (Tool > Garments): **Templates** lists the T-shirt, trousers, straight and
  A-line skirts, hoodie, dress, cloak and gloves, with **Add beside the pattern** for an outfit and an editable **Size
  chart (mm)** (hover a measurement to see how to take it); **Print** picks A4 or Letter, portrait or landscape, shows
  how many pages it takes, and saves one PDF or one SVG per page. Both open under their buttons. Spanish and Chinese
  included.
- **Garments, part 2: the Pattern window** (Tool > Garments > Pattern): the garment's panels flat at real size over a
  10 / 100 mm grid with a scale bar. Start from a T-shirt or a rectangle, or import an SVG; drag points (snapping to
  the 5 mm grid and other panels' points; Ctrl drags freely), curve handles or whole panels; Alt+click an edge to add
  a point, Delete removes it, C curves an edge. Sew by clicking two edges: every seam is listed by its edges' names
  ("Front left side <-> Back left side") with both lengths, green when they match, red when one side is eased in;
  hover a seam or an edge to see what it is sewn to. Duplicate, Mirror Copy (the other sleeve), Mirror, rename,
  particle distance, fabric and thickness; export SVG or DXF. Ctrl+Z / Ctrl+Shift+Z over the window undo and redo
  pattern edits. In English, Spanish and Chinese.
- **Garment templates** (#garments): trousers, straight and A-line skirts (with waistband), hoodie (long sleeves,
  two-piece hood, kangaroo pocket), dress (bodice and A-line skirt), cloak (half-circle cape with hood) and gloves (a
  pair), next to the T-shirt. Flat panels at real size from a size chart saved in the project (chest, waist, hip,
  neck, shoulder, arm, inseam, rise, head, hand and more: `garment_size`), sewn the way each garment is made with the
  seam lengths matched; `garment_new template=... add=true` builds an outfit in one pattern. Our own proportions,
  documented in docs/design/garment-templates.md. Their seams read by name in the Pattern window ("Left front inseam
  <-> Left back inseam", "Left sleeve cuff <-> ..."), as the T-shirt's do; mirrored panels keep the names. **Printing
  patterns at home**: `garment_export` writes tiled PDF (or one SVG per page) for A4 or Letter, portrait or landscape:
  trim lines, half triangles that complete across each join, page names (A1, A2, ... B1), the 50 mm check square on
  A1; blank pages are left out and a mirrored or repeated piece prints once, marked "cut 2, 1 reversed". The
  whole-sheet SVG and the DXF for cutters stay. Guide chapter [Garments](docs/guide/garments.md).
- **Generate 3D candidates**: **Candidates** (1-3) makes several shapes in one go, side by side as a shaded thumbnail
  over a flat black silhouette, so the strongest form is picked before any sculpting. Free and local services start at
  3; fal.ai, Meshy and Hyper3D start at 1 (each candidate is one generation on your own key, and the window says how
  many are billed). The pick becomes a Part (only an untouched untitled scene is replaced); the others are discarded
  or, with **Keep the others as hidden Parts**, kept hidden. "Same shape as A" when a service returns one shape twice.
- **Use as sculpting base** (Generate 3D): one click after picking runs Voxel Remesh, then Quad Remesh (**Then Quad
  Remesh**, on by default), for a clean, even mesh with one subdivision level. **Keep a high-detail copy (hidden)**
  keeps the model as generated as a hidden Part below it; **Project Detail from the high-detail copy** brings its
  detail back after Add Level.
- **Pose all Parts** (Tool > Parts, `figure_pose_begin` / `figure_pose_apply` / `figure_pose_cancel`): the visible
  Parts become one light Pose Mesh (each Part reduced to its share of 300k triangles, one face group per Part, so Mask
  by Face group picks Parts; a Part with subdivision levels joins from a lower level, so it is ready in seconds). Pose
  it with the Gizmo, masks, soft joints and symmetry; Undo steps back through the pose. Apply Pose moves every Part at
  full resolution the same way (sculpt layers, subdivision and micro levels follow), as one undo step across all
  Parts; Cancel Pose leaves everything as it was. Requested by @ABHITAR.
- **Tube shapes** (Tool > Tube > Shape): Circle, Square (sharp corners), Triangle and Ribbon cross-sections, Thickness
  for ribbons, Turn, and Taper start / Taper end; they set new tubes and the selected Tube Part (live while a slider
  is held, one undo step), and the Symmetry X copy is the exact mirror image. `tube_new` / `tube_set` take `profile`,
  `thickness`, `turn`, `up`, `taper_start`, `taper_end`. Requested by GABO on Discord.
- **Point spacing** (Tool > Tube > Stroke) sets how far apart a drawn tube's points are, and **Simplify** (Tool > Tube
  > Edit, `tube_simplify`) takes about a third of a tube's points out per press, the ones the curve needs least.
  Requested by GABO on Discord.
- **View toggles on the right shelf**: Turntable (View > Orbit lock: Y or Free), Ortho (Numpad 5), Floor (View > Floor
  grid) and Flat (Render > Materials > Smooth | Flat), lit while on. Customised layouts get them below Rotate and
  Paint. In a window too short for the column they fold into one View button (a list), and shorter still the column's
  buttons shrink to their icons: nothing is cut off. Thanks foirgairwolf on Discord.
- **Live brush ring on the Size slider**: while the top shelf's, the Draw palette's or the quick menu's Size slider
  drags, the brush ring shows on the canvas at the new size (where the cursor last lay on the model, else the middle
  of the view) and fades out about half a second after release. Thanks ABHITAR on Discord.
- **Sandboxed plugins** (#20): a pack's `plugins/` folder may hold `.sfplugin` files, WebAssembly modules that turn a
  mesh into a mesh (deformers: one undo step, mask-aware; generators: a new Part). They run in the wasmtime sandbox
  with no imports at all (no files, network, clock or system access), a fresh instance per run, a time limit (20 s,
  plus Stop), a work limit and a memory cap; one that crashes or runs too long is turned off with the reason, and the
  mesh is never touched. Their settings come from the plugin's manifest and are drawn by SculptForge; the pack review
  shows each plugin with "Permissions: none". They run only when you run them (never on install, when a project opens,
  from a macro or from an AI agent). `plugin_list`, `plugin_run`, `plugin_enable`; a sample Noise Displace plugin, a C
  header (sdk/plugin) and tools/plugin/sfplugin.py for authors. Thanks to @bribblej-web for the request.
- **Finer UI scale steps** (Preferences > Interface): 110%, 115% and 135% between 100% and 150%, and 250% and 300% for
  5K and 5K2K monitors run at their native resolution. Thanks @fenixpoints for the suggestion.
- **Masked only** (Tool > Geometry > Merge by Distance): only masked points merge, with each other; the count and the
  orange preview dots follow it. `weld_points masked_only=true` for scripts. Thanks foirgairwolf on Discord.
- Quad Remesh, Voxel Remesh, Decimate and Merge by Distance ask before working on a partly hidden Part, in the app:
  **Unhide and continue** shows everything and goes on (Undo hides it again), **Cancel** changes nothing. Merge by
  Distance with Masked only and the mask shown doesn't ask. Thanks @TheLycanFenrir (#163).
- **Preferences > Tablet > Troubleshooting details**: the SDL version, the video driver (wayland or x11 on Linux), the
  session and package, the pen's events since launch, lost pressure samples, the system's own mouse events while the
  pen was in range, the last pressure and the last stroke's range; **Copy details** copies them. Running through
  XWayland, it says how to start SculptForge on Wayland (`SDL_VIDEO_DRIVER=wayland`). **Classic pen timing** there
  (off by default) brings back the pen timing of 0.11.15 and before on every platform, a one-click workaround should
  the new timing misbehave with a tablet.

### Changed
- Generate 3D no longer remeshes as part of generating: generate for form, then Use as sculpting base for topology.
  The Remesh drop-down is replaced by the Sculpting base section; the CLI's image_to_3d / text_to_3d
  (remesh=quad|voxel|false) are unchanged.
- **Gizmo look** (fenix on Discord's design, @fenixpoints): All (Shift+W) is cleaner and easier to read. Each axis is
  a thin line with its scale ball part way out and its move arrow at the end, with clear space before the rings (the
  scale boxes past the rings are gone); rings seen edge-on and their back halves fade so they don't pile up over the
  centre; the plane squares are lighter; the centre, view ring and even-scale tabs are light grey (charcoal on a light
  flat background) so the yellow highlight stands out on every handle. Move and Scale use the same arrows and balls,
  and every handle has a dark edge so it reads on light backgrounds too. Keys, handles and behaviour are unchanged.
- **Tube**: **Snap to surfaces** is on by default, so a stroke drawn across a model follows its surface instead of
  sinking into it, and pulled off the model it carries on into the air from the edge. With **Draw Tube** on, a plain
  drag always draws, even over an old tube's dot; Shift+drag (or Ctrl, Alt) edits the dot. Reported by GABO on
  Discord.
- **Tool > Reshape** tidied (foirgairwolf on Discord): **Size**, then the **Stack**, each under its heading. The
  Polish / Relax / Smooth / Balloon sliders and "Smooth keeps volume" above the Stack are removed. Polish, Relax,
  Smooth and Balloon are now steps in Tool > Reshape > Stack (Add step > Surface); their menu items and keys still run
  them at 50. Smooth's step has **Keep volume**; the `deform_polish`, `deform_relax`, `deform_smooth` and
  `deform_balloon` commands are unchanged.
- The interface's font texture is about 5x smaller (6 MB instead of 32 MB at 100%, 40 MB instead of 256 MB at 300%):
  only the icons the app uses are loaded.
- Tool sub-palettes renamed and reordered by task: Reshape, Texture Image and Viewport Look (were the generic deform,
  texture and display names); Reshape ordered Smooth, Relax, Polish, Balloon; Mirror moved to Tool > Geometry >
  Symmetry; Make Shell (Extract's button), Find Problems (Tool > Geometry > Cleanup, also in F3), Preferences > Saving
  & Layouts. Sub-palette and action ids are unchanged (tool.deformation, tool.texture, tool.display,
  preferences.config, deformation.mirror, part.extract), so saved layouts, hotkeys, shelves and scripts keep working;
  translations updated (Spanish, Traditional and Simplified Chinese).
- Headless runs (the offscreen or dummy video driver, UI test scripts, or `SF_NO_DIALOGS=1`) never open a system file
  dialog, a message box or the browser: every one goes through one wrapper, which logs the request and answers cancel
  (or a test's scripted path). A source check (`native_dialogs`) fails on any direct call.
- No press on a floating card or panel over the 3D view starts a stroke underneath, even before the UI has seen the
  pointer arrive (the first-run cards, the Quick Tour, banners).
- **Quad Remesh is faster**, most of all on small models (reported by factoberplay on YouTube): most of it used to run
  on one core. Its solvers (the multigrid setup, the conjugate-gradient passes, the grid map's matrix assembly), the
  proxy surface's new vertices and the BVH build of the sculpt now run on all threads. Measured on the floor-tier
  laptop at the defaults (5000 quads, median of 5): 1k triangles 1242 to 740 ms, 10k 1544 to 1001 ms, 100k 1524 to
  1087 ms, 1M 2562 to 1793 ms, 10M 11.9 to 7.3 s. Smooth forms (no hard edges) also get a coarser helper surface,
  which they remesh as well on (14 test sculpts: distance to the sculpt, poles, angles and edge spread the same or
  better): 1k 1242 to 541 ms, 10k 1544 to 709 ms, 100k 1524 to 794 ms. Models with hard edges keep the denser one and
  the same mesh as before.
- **Voxel Remesh and the legacy Quad Remesh are faster on big sculpts**: the open-border check, the shell
  rasterisation and the BVH build run on all threads (Voxel Remesh at 10M triangles 4.0 to 1.6 s, 1M 546 to 352 ms;
  legacy Quad Remesh at 10M 11.0 to 7.1 s). Same results.

### Fixed
- **Leaving the gizmo**: Esc, or picking a brush, now leaves Move, Scale, Rotate and All; before, strokes kept driving
  the gizmo until Draw (Q) was picked.
- Cut: the flat cap and the walls a cut leaves were fans of long thin triangles between the outline's points (the cut
  looked messy in Wire and only a remesh fixed it). They are now filled with even triangles about the mesh's own edge
  length, and the triangles inside each cut mesh triangle are rearranged the same way. The outline stays exactly where
  it was, so the result is as watertight as before (thanks dm4nd on Discord).
- The Arch package builds with strict compiler flags (`-Werror=format-security`, as CachyOS's makepkg sets them): text
  and tooltips are drawn as plain text, never read as printf formats, so a translation or name holding `%` can't
  garble a label or crash (thanks @itotochi1107, #162). Every Linux and macOS build now fails on a non-literal format,
  so it stays fixed.
- Text and icons were soft on Retina and other 2x displays (5K monitors, scaled Wayland outputs): the font atlas was
  rasterised at 1x and stretched. It now follows the window's pixel density, and moving the window between a 1x and a
  2x monitor rebuilds it.
- Picking a brush, Draw, Move, Scale or Rotate leaves **Brush > Capture from view** while it waits for its square;
  before, the next drag on the model captured instead of sculpting.
- After **Tool > Forge Spheres > New Forge Sphere**, picking a brush, Draw, Move, Scale or Rotate, or pressing Esc
  goes back to the Part you were sculpting (a Forge Sphere Part isn't sculpted until Make Mesh); before, brushes did
  nothing until you picked that Part again.
- Picking a brush, Draw, Move, Scale or Rotate leaves **Color > Line Gradient** (a gradient just painted stays as it
  is); before, drags on the model kept drawing gradient lines after another brush was picked.
- The **Quad Remesh Guides** brush is left by Esc and by Draw, Move, Scale and Rotate too (before, only another brush
  left it), and the status bar then says so instead of still describing the Guides brush.
- **Tool > Facial Shapes > Place Landmarks** is left by Esc, any brush and Draw, Move, Scale or Rotate (before, clicks
  kept placing landmarks after another brush was picked).
- With a menu or pop-up open (a palette from the top menu or a task menu, the command palette, a right-click menu), a
  click on a shelf brush, a tool button or a stroke on the model now does what it says and closes the menu; before,
  the first click (and with the top menus every click on the brush shelf) only closed it, or did nothing.
- Esc closes the **Export timelapse** dialog (Sculpt Timeline), like the other dialogs.
- Paint mode ignored the Intensity slider: Intensity 1 and 100 painted the same, with every stroke type, with or
  without an alpha. The slider set the sculpt strength, which Paint doesn't use. In Paint mode Intensity is now the
  Colour intensity (the same value as I); sculpting keeps its own Intensity, and RGB while sculpting still paints at
  the Colour intensity (#164). Thanks @fxrtst
- **Quad Remesh on thin, pointed parts** (reported by Oslen on Discord): a long part that tapers to a sharp tip, like
  a horn, a claw or a blade, could take a very long time at high **Target Quads** and come out with folded, tangled
  quads along its whole length, and the quads stopped short of the point. The tip now gets its own handling: the quads
  converge on it like a pencil's and end on the point. Measured on a 2.5 m horn (41k triangles) on our floor-tier
  laptop: at 5,000 quads 3.5 s to 2.4 s, the distance to the sculpt 7.9 % to 0.5 % of its size, poles 1,533 to 846; at
  20,000 quads 16.1 s to 7.1 s, 6.7 % to 0.4 %, 6,036 to 4,580 poles; at 50,000 quads 45.6 s to 13.3 s, 0.5 % to 0.3
  %, 18,714 to 13,430 poles. Models without sharp tips give the same mesh as before; the full-body starter's
  fingertips fit closer (1.5 % to 1.1 %).
- **Starter meshes**: the Human Head and Stylised Head had two thin spikes hanging below the neck at every subdivision
  level; the cut now follows one of the base mesh's edge loops, so the open rim is an even ring. The Bust's chest and
  arm cuts, the Hand's wrist and the Ear's skin edge are clean too, and the Torso now ends in a ring round each upper
  thigh and at the top of each upper arm. The faces themselves are unchanged.
- The first-run tier card ("Tuned for your machine"): **Got it** could do nothing on Linux, and the card came back on
  every start (#161, thanks @chipset-tech). A press that lands on the card the same frame the pointer gets there (a
  trackpad tap, a pen touching down, a click in one batch of events with the move) now always reaches its buttons, and
  never the model underneath; the card also has a close button and goes away with Esc or Enter. It is remembered for
  each graphics card a laptop starts on, and for memory sizes the driver reports a little differently between starts.
- **Tube**: Ctrl+Z (or Redo) in the middle of a tube stroke or a point drag left the tube's mesh and its points out of
  step (two tubes on screen, one set of points, and later edits refused). Esc, Undo and Redo now drop the stroke or
  put the point back. Esc during a stroke also drops it now instead of making the tube.
- **Tube**: with a pen, a tube always started at full thickness however lightly it touched down (the pressure from
  before the touch was used); it starts at the pen's first real pressure now. Reported by GABO on Discord.
- Draw Tube (Tool > Tube) and Parts > Append > Insert on the model stayed on after picking another brush or tool, so
  the next drag still drew a tube or inserted a mesh and the other tools seemed dead. Any brush (shelf, picker,
  Library, its key, the same brush again), Draw / Move / Scale / Rotate, or Esc now leaves both; with a Tube Part
  selected by its points, a brush goes back to the Part before it. Reported by GABO on Discord.
- **Pen pressure on Wayland and X11** (Huguillon on YouTube): the Linux packages now carry SDL 3.4.18 (was 3.2.30) and
  the AUR package needs it: a Wayland pen no longer counts as a new pen each time it comes into range, and its eraser
  end inverts as set in Preferences > Tablet instead of drawing as the tip. A stroke sample's dabs now get that
  sample's own pressure: SDL sends the motion before the pressure (every platform), and the stroke took the sample
  before's. On Linux a sample whose pressure SDL lost (X11 valuators left out, a Wayland frame with a hover distance)
  keeps the last pressure instead of dropping to 0 mid-stroke; a NaN or infinite pressure is ignored everywhere. Touch
  events SDL made from the pen are off, so a finger on a pen display beside the pen no longer ends the stroke as a
  two-finger gesture.
- **Merge by Distance** (Tool > Geometry): the orange dots for the points that would merge show only while the
  distance is dragged, hovered or focused with the keyboard, and fade out after. Before, they showed whenever the
  panel was open, which on a dense model looked like a rendering fault.

### Security
- Plugins: the design and threat model (sandbox escape, denial of service, spoofing, supply chain) are in
  docs/design/plugins.md. The runtime is wasmtime 50.0.1, pinned by SHA-256 and updated every release.
- Interface text, translations and tooltips are never interpreted as printf formats (#162).

## [0.11.16] - 2026-11-07

### Added
- **Gizmo All mode** (Shift+W, top shelf, Sculpt > Symmetry & Gizmo; the `gizmo_mode` command): move, rotate and scale
  handles at once, with clear priorities where they cross and no overlaps at any zoom or UI scale. Snapping, the
  readout, posing with a mask, Alt+drag for the pivot and one undo step per drag work as in the single modes. Idea by
  fenix on Discord (thanks @fenixpoints, #118).
- **Keep original** checkbox under **Tool > Parts > Split** (Hidden / Masked / Unmasked; `keep=true` on
  `part_split_hidden`, `part_split_masked`, `part_split_unmasked`): the triangles are copied into the new Part (UVs,
  face groups, vertex paint, sculpt layers; the copy is cut at the current subdivision level) and the source Part
  stays untouched, levels and mask included. One undo step removes the copy. Requested by _tfx on Discord.
- Website: **Most-wanted brushes** on the brushes page (sculptforge.app/brushes.html#requests): brush requests from
  the #ideas forum on our Discord, ranked by 👍 votes and refreshed every 30 minutes, with shipped ones marked. The
  data is also published as sculptforge.app/brush-requests.json.

### Changed
- Release packages are built once per set of build inputs: a commit whose packaged files are byte for byte an earlier
  green build's (a website or release-paperwork change) reuses that build's packages, verified and attested as before,
  instead of building them again (docs/releasing.md, "Build once, promote").
- **Monthly challenge** on Discord: submissions close on the 27th at 23:59, then everyone votes in a Discord poll
  until the end of the month; the winner (Featured Artist and a spot on sculptforge.app) is announced on the 1st. The
  website and the guide's Discord page say so.
- **Member builds** in the app now come from the SculptForge organization; update to keep signing in.
- Tool > Geometry is reorganised by task (Levels, Micro Detail, Resolution, Cleanup, Symmetry) with clearer names;
  your hotkeys, scripts and search keep working.
- Membership wording in the app, the guide and the README now matches the membership page: **Member Requests** are one
  request a month, built first and credited to you (Help > Support, the welcome screen and the membership card;
  Spanish and Chinese too). Bugs are always free, and every idea goes in the public feature queue.

### Fixed
- Blender input style: Ctrl+Shift did nothing on the model (Ctrl is Blender's invert, so Ctrl+Shift became an inverted
  smooth), so the Cut shapes and the Ctrl+Shift hide/isolate gestures were out of reach. Ctrl+Shift now keeps its
  meaning in every style (drag: hide or cut; add Alt: inside / the other side; Ctrl+Shift+click the brush tile or
  Ctrl+Shift+B: the selection and Cut shapes). Ctrl alone still inverts, Shift alone still smooths. Alt+Q (pick the
  Part under the cursor, Blender's own key) is now listed with the Blender keys, since Alt+click masks there (thanks
  dm4nd on Discord).
- Cut with symmetry on: a shape whose mirror image overlaps it (a rectangle across the middle, a centred one seen at
  an angle) sometimes cut one side only, In and Add went deeper on one side, and a later cut across those caps could
  leave a crack. The mirror image now measures its depth on the Part as it was, cuts stop at once instead of leaving
  one side done, and the zero-area slivers the overlap left in the cap are cleaned up so the next cut closes (thanks
  dm4nd on Discord).
- **Tool > Parts > Extract** and **Project** labels were cut off in a narrow tray (since 0.11.11). The settings now
  read **Thickness**, **Edge Smooth**, **Both Sides**, **Corners** and **Border**; a pair shares a row only when both
  labels fit, else each takes its own, and Both Sides / Corners / Border wrap. Scripts use `triangle_corners` /
  `triangle_border`; the old argument and action names still work.
- macOS: **SculptForge > Preferences...** in the app menu was greyed out; it now opens Preferences, as Cmd+, and Edit
  > Preferences do (#111, thanks @fenixpoints).
- Popups, menus, tooltips, the Command Palette, the Quick Menu and floating windows are fully opaque in every look
  (Classic, Forge Terminal and its schemes, Phosphor, Blueprint); at 200% the Preferences popup showed the Sculpt
  Timeline's "Save with project" and the shelf text through it. Overlays on the 3D view keep their translucency.

## [0.11.15] - 2026-11-07

### Added
- **Tube** (Tool > Tube): draw tubes freely in 3D space, like a 3D pen. Strokes lie on a plane facing the view (at the
  surface where the stroke starts, the pivot, or a fixed distance), optionally snapped onto surfaces; pen pressure
  sets the radius and the stroke is smoothed into a curve. The tube is swept along it with rings placed closer in
  bends and frames that never twist, round or flat ends, and Symmetry X. Each stroke is a Tube Part whose points are
  dragged (Ctrl: thickness, Alt+click: delete), inserted and deleted until **Bake**, or goes straight into the active
  Part with even edge lengths for dynamic topology; one undo step each. Script and AI commands `tube_new`,
  `tube_list`, `tube_set_point`, `tube_insert_point`, `tube_delete_point`, `tube_set`, `tube_bake`. Guide chapter
  "Tube: draw in 3D space". Requested by GABO on Discord.
- **Hardware tiers** (Edit > Preferences > Performance): the detected tier and why ("RTX 3060, 12 GB VRAM, 32 GB RAM:
  High"), what it turns on, Auto or any tier by hand. The Essential tier works exactly as before; Standard and up keep
  more Focus Detail in memory, and High and up allow 16K paint and bake textures. A small card on first launch (and
  after a hardware change) shows the tier once; the chip in the top bar opens the panel. A memory guard steps the tier
  down a level when free memory runs low, and back up when there is room. **Turbo** (the bolt in the top bar, View >
  Turbo, Ctrl+Alt+T): antialiasing off and a lighter view while you sculpt and orbit, the detected tier's top budgets;
  full quality when the view stops, and Off changes nothing you set. Remembered per computer. **Graphics card** picker
  on computers with two (applies on the next start, through the system's own setting; a card that fails to start falls
  back to the system's choice). **Compute: Auto / CPU / GPU**, with each task's path shown (all CPU for now).
  SF_HW_SIMULATE=floor|standard|high|extreme, SF_TIER_<NAME>, SF_COMPUTE=cpu|gpu, SF_TURBO=1 for benches. **Memory in
  the top bar**, beside the triangles and frame rate: SculptForge's RAM and the system's free RAM, and the graphics
  card's memory in use where its driver reports it (NVIDIA; AMD shows what's free), updated once a second; hover for
  the detail. Thanks, Oslen on Discord.
- **Split > Hidden / Masked / Unmasked** (Tool > Parts; `part_split_hidden`, `part_split_masked`,
  `part_split_unmasked`): the triangles leave the active Part for a new Part below it (same folder, visibility and
  shading), one undo step that also removes the new Part. A triangle is masked when its corners' average mask is above
  50%. UVs, face groups, vertex paint and sculpt layers carry over; subdivision levels are cut at the current level
  (undo restores them). Thanks foirgairwolf on Discord.
- **Delete masked** (Tool > Visibility; `delete_masked`), the mirror of Remove Hidden. Thanks foirgairwolf on Discord.
- A per-Part shading mark in the Parts list (Scene / Smooth / Flat; `part_shading`). Thanks foirgairwolf on Discord.
- **Merge by Distance** (Tool > Geometry; `weld_points distance=... preview=true`): the points of the active Part
  within the distance merge into the nearest kept one; collapsed triangles go; one undo step. The count follows the
  slider and the points that would merge show in orange. Thanks foirgairwolf on Discord.
- **Find Problems** (Tool > Geometry; `mesh_check`, `mesh_fix issue=...`): non-manifold edges (Fix loosens the extra
  triangles), holes (capped as Fill Holes), duplicate and degenerate triangles (deleted), zero-area triangles
  (shortest edge collapsed), flipped triangles and inside-out closed pieces (rewound), isolated points (removed). Fix
  all fixes everything except holes, as one undo step. Thanks foirgairwolf on Discord.
- **Recent colours** (Oslen on Discord): under the left shelf's two swatches, the last eight paint colours a stroke or
  Fill used, newest first, in rows of four; click one to paint with it. Kept in the preferences, so they survive a
  restart.
- **View speed** (Preferences > Tablet): how far the pen turns, pans and zooms the view per pixel, 0.10 to 2.00 (1.00,
  the default, moves it as the mouse does). A tablet spreads its whole area over the screen, so a short pen movement
  crosses many pixels and orbiting seemed far faster than with the mouse (Huion on Windows; thanks to
  GonzaloHernandez3D on Reddit). Saved in the preferences; Tablet defaults sets it back to 1.00.

### Fixed
- Holding a rebound Smaller brush / Larger brush key (and the 1 px Shift steps) repeats again, like [ and ] always
  did; after a rebind it changed the size once and stopped. Those keys also step through an insert set. Not while
  typing in a field (thanks Ziel on Discord).
- Forge Spheres with Symmetry on: a new sphere placed near the centre line (closer than its own radius) now snaps onto
  it as one sphere instead of two overlapping twins that skinned as separate branches. Spheres growing from a mirrored
  arm or leg still get their twin (thanks dm4nd on Discord).
- **Frame** (F, the Frame button), a new model and **Reset View** fit the model into the canvas the open Library and
  the Sculpt Timeline strip leave free: at 200 % on a 1080p screen the sphere's top sat under them. Opening or closing
  the Library doesn't move the view; the next Frame uses the new free area.
- The left shelf's brush tiles and colour picker shrink to fit its column (and the wheel scrolls it past that): at 150
  % on a 1080p screen the colour swatches ran under the bottom shelf.
- Pen taps on menus and buttons work the first time, also a tap within one frame or right after the pen comes into
  range, with Windows Ink and with Huion's extra mouse events (reported by GonzaloHernandez3D on Reddit; fixed by the
  pen click rework in 0.10.9, now covered by a test).
- **Micro levels**: big Clay, Clay Block, Flatten and Trim strokes on a Part with a Micro level could break the
  surface into shards across the whole brush (since 0.11.10), and sculpting there had become much slower on very dense
  meshes. Both are back to how 0.11.9 worked, and so is its one known issue: where several Clay strokes end on the
  same spot of a rough surface, a few short spikes can show. A proper fix for that comes in 0.11.16.
- The side columns (the shelf with Undo and Redo, the brush and colour shelf) and the trays no longer scroll sideways.
  At some UI scales their tiles were a few pixels wider than the column, so a sideways swipe or scroll moved them; the
  tiles now fit the column and the trays only scroll up and down (dm4nd on Discord).

## [0.11.14] - 2026-11-07

### Added
- **Deformation stack** (Tool > Reshape > Stack, requested by foirgairwolf on Discord): thirteen whole-Part shape
  operations in four groups (Transform: Move, Turn, Scale, Squash; Bend & Twist: Bend, Twist, Taper, Shear; Shape:
  Round, Box, Flatten, Sag, Depth; plus the Surface ones), each along any of X, Y and Z about the Part's centre (or
  the gizmo's placed pivot), with Direction for Bend and Shear and Soft for an eased profile. The preview is the stack
  applied as one undo step and follows each change; Apply, Apply Selected, Reset and Repeat. The mask holds what it
  covers. Commands `deform_move` ... `deform_depth` and `deform_stack` for scripts and the AI.
- **Size** (Tool > Reshape, requested by foirgairwolf on Discord): the active Part's X, Y and Z dimensions in
  scene units, to drag or type exactly; it resizes about its centre (Uniform: in proportion), one undo step. Command
  `deform_size`.
- Top bar heart (Help > Support SculptForge); a small badge for verified members. Hidden in studio builds and before
  it would crowd a narrow top bar.
- Note fragments take `member_request: true` (and `member_credit: @handle` when the member opted in): What's New tags
  the change "Requested by a member".
- Website: **Feature queue** (sculptforge.app/queue.html, footer link on the membership page): every feature idea with
  its status (building, queued, shipped, already in the app, declined) and a member flag.

### Changed
- **Blender add-on and Maya script have their own versions** and can be released on their own, as soon as they change
  (GitHub releases `blender-vX.Y.Z` / `maya-vX.Y.Z`); the website's download links follow the newest one. The add-on
  is now 1.0.0 (it used to carry the app's version). Each SculptForge release still includes both.
- Membership card: milestone moments (10th start, 10 hours of stroke time, 100th save; local counts only, nothing
  sent), an optional honest line from the update feed's `support` block (funded this month, Founding Members taken,
  member requests this release), and a backoff (monthly after the 3rd "Not now", only after an update after the 6th).
  Every existing rule stays: never modal, never mid-stroke or during a job, never in tests, renders or CI, never for
  members, at most once a week.
- **Compact bars** (factoberplay on YouTube): the Library strip and the Sculpt Timeline take 158 logical px instead of
  228 (31% less). The Library's thumbnails are 64 px by default (were 96) and its tab row 26 px; drag the strip's edge
  toward the canvas to size them (48-128 px, kept with the layout; also **Edit > Preferences > Library >
  Thumbnails**). The timeline is one row (step count, track, icon buttons) with thin branch lanes; the full strip with
  its header row comes back from the unfold icon or **Edit > Preferences > Interface > Compact timeline**.
- The membership cards link to the membership terms (**Terms & refunds**, sculptforge.app/terms.html), and open only
  their fixed links.
- The built-in **Stone Carve** brush (Sculpt > Brush, and the community gallery) has a name of our own. Shelves, key
  bindings, pie menus and scripts saved with its old name still find it.
- Website: **How requests work** on the membership page (sculptforge.app/support.html#requests): bugs are always free;
  every idea goes in a public queue; members' requests are built first, one guaranteed request a month each (built and
  credited); Founding Members and Studio go first; a monthly member vote sets the order; popular ideas from everyone
  still get built. A "Built for members" list shows what member requests became.
- Website: Studio membership now lists your own private repository and build (a branch with the features and fixes you
  ask for, rebased onto every release), a private Discord space for your team and a seat on the Studio steering
  committee (one representative per studio).

### Fixed
- The one-line Linux installer (`curl -fsSL .../install/install.sh | sh`) downloads the AppImage again: it asked for
  `SculptForge-X.Y.Z-linux-x86_64.AppImage` (and `linux-arm64`) while releases name it
  `SculptForge-X.Y.Z-x86_64.AppImage` and `-aarch64.AppImage`, so it stopped with a 404. Checked against
  SHA256SUMS.txt as before. A test and a release check now fail when an install script asks for an asset the release
  doesn't have (#159, thanks @justblack1556).

## [0.11.13] - 2026-11-07

### Added
- **Generate 3D > Remove flat background** (on by default): a thin wall behind or ground under the subject, covering
  most of the model's bounds, is removed from the generated mesh before remeshing, as its own undo step; a relief or a
  coin on its own is kept. `image_to_3d` / `text_to_3d` take `remove_background=false`, and the new
  `remove_flat_background` command does it on the active Part. Requested by fenix on Discord.
- **Linked Duplicates** (#94, asked for by ebarranco; the idea of placing copies on their own by NicTanghe): **Tool >
  Parts > Linked Duplicate** adds a Part sharing the active one's mesh, undo history and GPU buffers, with its own
  transform. Strokes, masking and painting on any copy edit the shared mesh (symmetry about the copy's own axes); the
  Gizmo and `transform` move a linked copy as a whole (a mask poses the shared mesh instead); **Make Unique** breaks
  the link; deleting one keeps the others. The Parts list shows a link and the count. Projects keep the links (project
  format 8); glTF reuses one mesh with a node per copy, USD writes instanceable prims referencing the first copy (and
  reads them back), OBJ / STL / FBX / PLY write each copy where it is. Commands `part_duplicate_linked` and
  `part_make_unique`. 500 linked copies use about the memory of one mesh.
- **Orbit lock** (View > Orbit lock, a request from foirgairwolf on Discord): besides Free and Y (the turntable),
  rotation drags can turn the view about the world X or Z axis only, with no drift over long drags. A key for each
  (Alt+Shift+F / Y / X / Z) and the `orbit_lock axis=free|y|x|z` command; the axis gizmo draws the locked axis through
  its disc with a lock badge. Shift still snaps to side views. Saved with the preferences (also Preferences >
  Interface / Input > Rotation; older versions read Y as Turntable).
- Website: **Jobs** (sculptforge.app/jobs.html, footer link): open sculpting and 3D modeling roles worldwide (games,
  film and VFX, animation, collectibles, 3D printing, jewelry and dental CAD, AR/VR) from the companies' own public
  job feeds, filtered by region, sector, role, Remote and contract. A daily GitHub Action (tools/jobs/fetch.py,
  sources in tools/jobs/studios.yaml) refreshes it; titles, companies and places only, never job descriptions.

### Changed
- The window title starts with the project name and a "*" for unsaved changes (taskbars stay readable), then
  SculptForge and its version, and the top bar shows the version, small and dim, beside the name in both layouts (a
  narrow window drops it). A narrow window or a high UI scale (a 1024 px window at 200 %) never draws top bar items
  over each other any more: the version goes first, then the layout presets and Save Snapshot, the search field
  shrinks to its icon, and the menus that don't fit open from a >> button. Betas show their tag ("0.12.0 beta.2") in
  the accent colour; builds from a git checkout show "dev" and their commit.

### Fixed
- The membership card now shows the Studio membership's flat price for any number of artists.
- **Rebuild Lower Levels** (Tool > Geometry): the levels it builds keep each face inside one UV island when the imported
  high-poly's seams run through the lower level's faces (UVs made on the high-poly, automatic unwraps with overlapping
  islands). Such faces used to take each corner's UV from a different island and stretch across UDIM tiles.
  Reconstructing again on such a mesh also finds the right lower level now. Thanks @RodTDai for the report, the
  screenshots and the diagnosis that pointed to the fix (#145).
- Timelapse: a PBR timelapse of a high-detail sculpt flickered a little in the video (not in the view): after each
  step of the history the frames switched between the full mesh and its lighter preview levels. Timelapse frames and
  `--render` turntables now always draw the full mesh. Thanks @ebarranco.
- The Sculpt Timeline strip's header no longer runs under **Save with project** in a narrow window or at a high UI
  scale (a 1024 px window at 200 %): the step count, branches, step name and message are shortened with "..." to fit.
- **Member builds sign-in** accepts GitHub's longer tokens (its new ~520-character format, and up to 4096 characters):
  before, a long token was refused and the sign-in failed without a word. On Windows, where one Credential Manager
  entry holds at most 2560 bytes, a longer sign-in is kept across several entries (studio sign-ins too); sign-ins
  stored by earlier versions still load.

## [0.11.12] - 2026-11-07

### Added
- **Garments, part 1** (scripting and the AI assistant for now; the Pattern window follows): pattern panels at real
  size (millimetres, curves, notches, grain line, seam allowance) saved in the project, a T-shirt template (front,
  back, two sleeves, sewn), seams with length and direction checks, even triangulation at a chosen particle distance
  with seams matched point for point, export as a real-size SVG for printing and sewing (with a 50 mm scale square) or
  DXF for cutters, and SVG panels read back in. Commands: garment_new, garment_info, garment_add_panel, garment_sew,
  garment_export, garment_import and more.

### Changed
- The app icon is the orange outline cube again, as it was before 0.11 (window, taskbar, dock, Start menu, Linux
  packages).
- Linux packaging: every AppImage build checks that it starts on 4, 16 and 64 KiB memory pages (no bundled jemalloc,
  64 KiB ELF alignment on ARM64). On Apple Silicon Linux (Asahi) the guide points to the ARM64 build: the x86_64 one
  runs there only through the FEX emulator, whose own jemalloc stops with "Unsupported system page size".
- **Maya Live link** (#42): on very large meshes the mid-stroke updates to Maya come less often (at most about 4% of
  the app's time), so sculpting stays smooth; the link is now tested on Windows' named pipe as well.
- A check (tools/check_public_email.py, in CI and the test suite) keeps our email address off the website, docs and
  README.
- Site: Richard Throgmorton (MakIt3D) is credited as our first Founding Member (members page, membership page; Help >
  About in the next app build).
- Site: favicons and the press kit's app icon are the orange outline cube again, as it was before 0.11.
- Guide: SculptForge installs from FlatPark (x86_64 and ARM64) and then updates with `flatpak update`; the package
  table, the Flatpak section and the press kit's platform list say so.
- Site: our email address is no longer in any public page; the Studios page's "Start a Studio membership" and "email
  us" links build it when clicked (Discord without JavaScript), and the guide points to the SculptForge Discord.
- Studio membership is now a personal quote for the whole studio, any number of artists (no per-artist charge);
  Founding Studio is for the first 10 studios. The Studios and Membership pages get a direct Studio button.

### Fixed
- Text people type (Part, folder, layer and brush-set names, file names, Library items, pasted text) with a character
  outside the bundled fonts drew as "?": the Chinese fonts carry only the interface's own characters. Such a character
  is now taken from the system's fonts the first time it is drawn (Windows: Microsoft YaHei, JhengHei, Yu Gothic,
  Malgun Gothic; macOS: PingFang, Hiragino, Apple SD Gothic Neo; Linux: fontconfig, e.g. Noto Sans CJK), including
  characters past U+FFFF such as 𠀋. Nothing is loaded while no such text is shown, and the interface uses about 15 MB
  less memory (the fonts are no longer copied per size). Shortened names (the title bar) no longer end in a broken
  character when cut in Chinese.
- The new-version notice in a Flatpak from FlatPark shows `flatpak update` (with a Copy button) instead of telling you
  to download a new file.
- Focus Detail (experimental, `--focus-detail`): the app loop now loads full detail where the camera looks (it only
  did in UI tests); a stroke that widened the displacement range left the tiles not yet loaded at the old scale (they
  now follow, and Save writes them at the new scale).
- macOS: the app's small icon (Finder's Get Info thumbnail, list view, 16 and 32 px) was noise; the .icns now stores
  those sizes in the classic RGB + mask form Finder draws everywhere (#156, thanks @tristratos).
- The window's size and place and project.json (recent files, Discord and autosave settings) are written to a
  temporary file and then renamed, so a quit that ends mid-write (a stalled disk) keeps the last whole copy.
- Linux AppImage: after Restart to update, the previous version hid its window and never quit, so it kept running in
  the background (and, with Show SculptForge on Discord on, kept "Playing SculptForge" on your profile after you
  closed SculptForge). It now quits as soon as the new version is up. Updating from 0.11.10 or earlier, the new
  version ends the previous one itself (thanks @ebarranco).
- Show SculptForge on Discord: quitting clears it first and it never comes back during the teardown; a quit that
  stalls ends the process after 15 s; the status shows the outline cube icon instead of the old SF letters.
- **SpaceMouse**: turning the cap slowly no longer ends in a zoom that flies the view away (3DxWare's scrolling got
  through while the cap was inside the dead zone, and just after the cap was let go). Thanks @fenixpoints.
- **Stencil** edges sculpt as clean grooves instead of a beaded zipper: a built-in pattern made into a Stencil (**Use
  alpha**) is generated again at 1024 px instead of the alpha's 128, whose pixels showed as stair-steps along every
  edge it sculpted.
- **Stencil** photos on lighter meshes sculpt and paint evenly instead of as noise: where a dab's vertices are many
  image pixels apart, each reads the average of a disc as wide as their spacing (from the image or a half / quarter
  size copy, never below 512 px), not the one pixel it lands on, so a fine photo doesn't speckle or shimmer as you
  move the stencil.

## [0.11.11] - 2026-11-06

### Added
- **Brush sets** (#143, asked for by @NicTanghe): **Sculpt > Brush > Brush set > Save** keeps the bottom shelf's
  brushes, in order, and their keys as a named set in your brush library; picking a set (the Brush palette, the bottom
  shelf's right-click menu **Brush set**, or **Brush Set: Wood** in the command palette) swaps the shelf and the keys
  in one step, and the set you switched to comes back at the next start. Custom and pack brushes on the bottom shelf
  can now hold a key too (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+click the tile, then press the key). Commands: `brush_set`,
  `brush_set_save`, `brush_set_delete`.
- **Creature bones** (Append > Insert on the model, #154): a built-in insert set of 13 original fantasy creature bones
  (Skull, Jaw, Fang, Blade tooth, Swept horn, Spiral horn, Claw, Vertebra, Tail vertebrae, Rib, Limb bone, Wing bone,
  Wing finger), clean closed quad meshes for dividing and sculpting, generated in-house by tools/creature-bones.
  Commands: `insert_set_items set=builtin:creature-bones`, `insert_mesh set=builtin:creature-bones index=<n>`.
  Translated piece names. Thanks @kenttumanda123-netizen.
- **Floor grid** (#115, **View > Floor grid**, also **Tool > Viewport Look** and the command palette): a faint grid on the
  floor under the model (its lowest point, Y up; it moves when a stroke or a move ends), the X and Z axes through the
  origin marked, squares stepping by ten with the zoom and fading into the distance. It never draws over the model.
  Off by default; remembered in the preferences. Suggested by @fenixpoints.
- **Maya Live** (#42, thanks @tristratos): **File > Maya > Live** sends the Parts a stroke, undo or edit changed to
  the exchange folder by itself once the scene is still for 300 ms (never mid-stroke), written in the background; the
  Maya shelf's new **Live** button does the same for Maya edits (node-dirty callbacks, debounced). Echo guard:
  manifests carry the writer's session id, a Get is never sent back, and an object that comes back unchanged is
  skipped (no undo step). Both sides pick up sends every 250 ms (was once a second); OBJs are written to a temporary
  name and renamed.
- **Maya Live link** (#42): opt-in, off at every start and never remembered; a warning every time it is turned on; an
  ember **Live link on** chip in the top bar (and the Forge status bar) turns it off. A per-user Unix socket or named
  pipe (never a TCP or UDP port), a 128-bit pairing code (**File > Maya > Copy pairing code**, pasted into the shelf's
  new **Link** button), one client at a time, mesh data only in strictly parsed frames (1 GiB cap, timeouts,
  fuzz-tested). SculptForge streams the vertices a stroke moves about ten times a second and sends whole meshes when
  faces change; Maya edits come back as whole meshes. Studios can forbid it with `"maya": {"link": "never"}`. Guide:
  Working with Maya > Live, Live link.
- **Stencil** (Sculpt > Alpha > Stencil, #155, thanks @kenttumanda123-netizen): an image over the view (loaded like an
  alpha, or the brush's alpha) that the brushes work through. It stays put on screen while the model turns under it;
  every brush that takes an alpha (built-in, custom and Community brushes, the Paint brush, micro levels) takes its
  brightness (sculpt) or its colours (Vertex Paint, or its brightness masking the paint colour) at the place each
  vertex shows, and nothing off the image. Adjust: drag to move, a corner to scale, the round handle to turn; arrows,
  - =, , . on the keyboard. Invert, Tile, Opacity, Hide while navigating. Symmetry mirrors it. Commands
  `stencil_load`, `stencil_set`, `stencil_clear`. Texture painting doesn't take it yet.

### Changed
- Install guide: a **Package managers** table with each one's status (Homebrew available; winget and Omarchy in
  review; AUR ready, not published yet; apt and dnf repositories built, live once their signing key exists). Asked for
  by @NicTanghe (#149).
- Big brushes on dense meshes keep a shorter queue of pending dabs when each dab is slow (about 150 ms of work, at
  least one dab, instead of always four): a big Clay stroke on a dense scan lags less and settles sooner after pen-up,
  with the same stroke; small brushes are unchanged.
- Site: the README links to GitHub Releases and the guide on GitHub for networks that block sculptforge.app;
  sculptforge.app/security.txt (RFC 9116) points to GitHub private vulnerability reporting.

### Fixed
- Dynamic topology: after strokes in several places (zooming in between them makes many more triangles), the view
  could draw a long spike out of the mesh and a patch of dark, broken or missing faces until the next Undo or a full
  redraw. When the renderer's buffers for the remeshed areas grew, the areas drawn before kept their vertices but lost
  their triangles, which then drew whatever the new buffer held. The mesh itself was never damaged. Thanks
  @editordenis4-collab (#153).

### Security
- New local listener, the Maya Live link: per-user socket / pipe only, opt-in with a warning each time, pairing code,
  mesh data only (SECURITY.md).

## [0.11.10] - 2026-11-06

### Added
- **Benchmark takes** (`sculptforge --benchmark-script take.sfui [project]`): a UI test script's strokes, orbits, keys
  and waits played in real time (wall-clock pacing, 240 Hz stroke samples) in the interactive loop, with the benchmark
  HUD, the benchmark video path and a per-frame CSV (frame ms, stroke lag) beside it. Steps a take can't play in real
  time (shots, expectations) are skipped; steps that run commands or read other files are refused. docs/benchmark.md.
- **Insert sets** (Parts > Append > Insert on the model): a model file with several objects (`.obj`, `.glb`) or a
  folder of `.obj` / `.ply` / `.glb` files becomes a set to insert from, one item at a time, with a thumbnail picker;
  `[` and `]` step to the previous / next item while inserting. Symmetry, undo and the up axis work as with one mesh.
  Commands `insert_mesh set=<path> index=<n>` and `insert_set_items set=<path>`. Asked by a viewer on askNK's video.
- **Sculpt the Part under the cursor** (Alt+Q in every input style, the same key as Blender's; Preferences > Hotkeys
  changes it; in the command palette): the visible Part under the pointer becomes the active one, without moving the
  camera; each Part keeps its mask. The status bar says "Sculpting: <Part>", or that no Part is under the cursor.
  Asked for by ziel9627 on Discord.
- **Units** (Edit > Preferences > Interface, #148, thanks @Swar55): sizes show in mm, cm, m or inches: the brush size,
  the active Part's width x height x depth under its name in Tool, and the size exports write in File > Import /
  Export. **OBJ/PLY in** reads the numbers in OBJ and PLY files (which have no units) as mm, cm, m (the default) or
  inches; `open`, `open_obj` and `part_append` take `unit=` for scripts, and STL files may be read as inches too.

### Changed
- **OBJ and PLY exported from an STL are now the right size: 1000x bigger than in 0.11.9.** 0.11.9 read the STL in
  millimetres but wrote OBJ and PLY in metres, so a 50 mm part came out as 0.05 (#148, thanks @Swar55). A scene opened
  from an STL, OBJ or PLY now writes OBJ and PLY in that file's own unit, an STL opened in another unit is written
  back in it, and decimal sizes come back exactly (12.7 mm stays 12.7, not 12.700001). Projects remember the unit. If
  you scaled these exports by 1000 in another app, you no longer need to.
- **USD stages in centimetres now open at their true size: 100x smaller than in 0.11.9.** 0.11.9 ignored
  `metersPerUnit`, so a stage from Maya or Houdini (`metersPerUnit = 0.01`) opened 100x too large: a 180 cm figure was
  180 m. It is now 1.8 m (#148, thanks @NicTanghe). Stages in metres, and USD files SculptForge wrote, open as before.
- Frames overlap the CPU and the GPU: the processor builds the next frame while the graphics card draws the last, at
  most one frame ahead, so the input lag doesn't grow. Reading each frame's GPU time used to wait for the whole frame
  on some drivers (Mesa on Apple silicon), which made CPU and GPU take turns. Floor tier, a 28M-triangle scan: orbit
  56 to 90 fps; a 200M-triangle scene: orbit 84 to 186 fps, big-brush strokes 51 to 191 fps.

### Fixed
- **Translations**: about 430 labels showed in English in Spanish, Traditional and Simplified Chinese, most visibly
  the whole **Generate 3D** panel in zh-CN; they now go through the translator in every language. The i18n test now
  fails on any label that skips it (only product names may), so this can't come back unnoticed.
- Micro levels: fewer spiky shards from Clay (and the other plane brushes: Clay Block, Flatten, Trim) where a stroke's
  dabs pile up over rough, folded surface such as strands meeting skin, also on the symmetric side. A big brush's dab
  that would fold the base mesh over now sculpts the detail instead, and the detail's own plane brushes no longer push
  points they can't bring to the plane. Clay over rough, leaning strands can still leave small steps; a fuller fix is
  coming.
- Vertex paint ignored the brush alpha: Drag Stamp, Slide Stamp, Dots and Spray painted a soft round blob with any
  alpha (texture painting already followed it). The paint dab now samples the alpha on the view plane, turned as
  sculpt dabs turn it, and reaches into the stamp's corners (#152, thanks @fxrtst).
- Adding a paint layer on a dense top subdivision level (4M+ triangles) could leave the model drawn at its coarse
  preview level at rest, looking like level 1, through level changes and project reloads until a restart (#151, thanks
  @fxrtst). The GPU time used to decide whether full detail fits a still frame no longer counts the CPU work of the
  frame that added the layer, and one slow frame can no longer tip it.
- The bottom shelf's **Add a brush** button draws its + exactly in the middle of the circle at every UI scale and on
  Retina screens; it was a font glyph that sat off centre (#150, thanks @tristratos).
- SpaceMouse beside a pen (Discord, @fenixpoints, the first report from a real SpaceMouse): while the cap is pushed,
  the pointer motion and wheel a SpaceMouse driver sends for programs it doesn't know (3DxWare's defaults) no longer
  move the cursor off the pen or zoom toward it; with Hold during strokes off, a Move, Tendril or KelvinGrab drag
  no longer pulls the grabbed part across the view when the view turns under a still pen; gizmo, selection and stamp
  drags hold the view whatever the setting. Guide: Navigation > SpaceMouse troubleshooting.

## [0.11.9] - 2026-11-06

### Added
- **Line Gradient** (Color, #99, requested by @Devon0209): a screen-space colour ramp for vertex paint and textures,
  its ends adjustable before you keep it (Enter; Esc takes it back); respects the mask, one undo step. Script:
  `paint_gradient`.
- **Part folders** (#96, thanks @ebarranco): folders in the Parts list; drag Parts in and out, fold, rename, hide and
  show, and move a whole folder with the gizmo's new **Folder** option. Saved in projects; older versions open them
  without folders.
- **Hyper3D Rodin (direct)** in Generate 3D and the `image_to_3d` / `text_to_3d` commands (`service=hyper3d`, `model=`
  a Gen-2.5 tier): Hyper3D's own API with your key (system keychain only; no environment variable, no shared or trial
  key). One pinned https host for the API, the key sent nowhere else; the GLB only from Hyper3D's domains, capped at
  200 MB and checked before import, kept in a private temporary folder deleted after import; polling backs off to 30
  s. Studios: provider id `hyper3d` in the policy, one audit log line per generation. Thanks to ElgoogUdiab for
  suggesting it (#123); re-implemented in house from Hyper3D's public API documentation.
- **Cancel** for Auto UV (Tool > Texture Image), beside its progress bar.

### Changed
- The console keeps one line for a job's progress ("Auto UV: 42%") instead of one line per percent.

### Fixed
- Dense meshes over the triangle budget lost their vertex colour (paint layers included) and mask while the view moved
  (the coarse level 0.11.7 draws then had none) and showed them again at rest. The coarse level now carries each
  cell's mean colour and mask from the full mesh, updated when a paint stroke ends.
- The input style's keys for the Size slider, the Material picker and Save Snapshot came back as the Classic defaults
  after a restart (Blender style: F no longer showed the Size slider, S and M opened the Size slider and the Material
  picker) until the style was picked again in Preferences > Input; your own rebinds were not affected (#147, thanks
  @Velisariy).
- Auto UV from the console, a script or an AI tool (`uv_auto`) froze the app while it unwrapped: about 10 s on a
  327k-triangle sculpt. It now runs on the same worker as the Auto UV button, so frames keep drawing (longest frame
  under 100 ms, floor tier included). The next statement on the line, the AI tool's reply and a UI test's next step
  wait for the UVs, so `uv_auto; texture_create` still works in one go. Macros keep running it in place.
- UV Editor > Pack froze the app on UDIM grids (about 18 s for a 10 x 2 grid on the lion head on a laptop, 11 s for 4
  x 3): the shape packer's search now runs several densities at once, coarse first, stops as soon as an island can't
  be kept whole, and keeps its quarter-resolution layout instead of packing everything again at full size. 10 x 2 on
  the lion: 18 s -> 0.04 s. Pack, Pack at Density and every Unwrap now run on a worker thread with a progress bar and
  Cancel under the view.
- Packing could shrink some islands and lay them over their neighbours: the shape packer's quarter turns mirror an
  island, which the fit back onto the island couldn't follow. Islands are now only turned to their smallest box first;
  layouts are up to 6% denser and no longer overlap.
- Pack's status line could report more than 100% of the space used (an island bigger than a tile is shrunk to fit
  one); it is now measured.

## [0.11.8] - 2026-11-06

### Changed
- The app icon is an orange cube on a dark tile (a new drawing, with a small cut for 16-32 px and the macOS grid):
  window, taskbar, dock, .ico, .icns, Flatpak, AppImage, title bar. The bust and anvil is the brand (About, What's
  New, site header, social previews); the SF letters are retired. docs/brand.md says which mark goes where.
- **Library**: a single click uses a brush, alpha, VDM or material. Double-click still works and applies it once.
  Models, projects, folders, images and splats still open with a double-click (#142, thanks @NicTanghe).
- Maya bridge (#42, thanks @tristratos): **Get automatically** is on once an exchange folder is chosen; a **Send to
  Maya** button sits in the top bar while the bridge is on; the Maya shelf gets **Auto** (on by default), which loads
  what SculptForge sends by itself. Both sides check only the other side's manifest (time and size), once a second;
  still no ports or connections. Reinstall the shelf (`install_shelf()`) to get the Auto button.
- **Corner axes** (Draw > Camera > Axes): positive ends are filled, lettered circles (X / Y / Z), negative ends
  smaller rings (their letter under the pointer); far ends are smaller and fainter and the nearest is drawn on top; a
  translucent disc behind them (stronger under the pointer) keeps them readable on any background. A second click on
  the end facing you snaps to the opposite view, a drag on the disc orbits, and the name of an exact side view shows
  under the axes. No brush ring over the axes. Small / Medium / Large and the UI scale still apply.
- The monthly Discord challenge posts say when it ends: entries close on the last day of the month and the winner
  (most 🔥 votes, ties picked by the team) is picked on the 1st, together with next month's theme.
- Micro levels: big brushes spend about a third less time preparing each frame's shading (a 240 px stroke on a 200
  million triangle head: 11 to under 8 ms a dab on the floor tier). Each changed patch is shaded on its own; its
  neighbours, whose shared border rarely changes, are brought up to date when the stroke ends.

### Fixed
- The guide's **Edit > Preferences** paths now say where Preferences is in the Classic layout (its own palette in the
  palette bar), and the Classic layout's **Edit** palette has **Preferences...** too. Thanks NicTanghe (#144).
- **Rebuild Lower Levels** (Tool > Geometry) on open meshes (a border, e.g. a UDIM-tiled panel) no longer reads the
  mesh's corners and face centres the wrong way round, which failed with "a face point joins 1 quads" or gave a wrong
  lower level; the lower level keeps every face's UVs across seams and UDIM tiles, and stepping back up gives back the
  imported UVs exactly (#145, thanks @RodTDai).
- **Drag Stamp / Slide Stamp with a pen** (#146, Huion RTP-700 on Windows): the stamp went weak or vanished when the
  pen lifted. A tablet's last samples before the lift fall towards 0, and the stamp is pressed again at every move; it
  now keeps the firmest pressure of the drag (Windows Ink, Wintab and Linux alike).

## [0.11.7] - 2026-11-06

### Added
- Coarse levels for dense meshes: a plain mesh over the hardware tier's triangle budget draws all of it at one lighter
  level while the view moves (the finest that fits the budget), and in full detail once the view has rested for 150
  ms, when one full frame fits the still-frame budget (100 ms); otherwise it stays light and the info line says
  **Preview detail**. A stroke draws the mesh in full detail; its edits reach the lighter level right after it.
  `SF_COARSE_LOD=0` turns it off.

### Fixed
- **Preferences > AI** and live mode's step confirmations were partly in English in Spanish and Chinese: Enable AI
  features, its description and privacy line, the Hugging Face token field, AI services & privacy, and the reasons a
  step asks first ("Writes ... outside the project folder", "Overwrites ...", "Connects to the network"...) are now
  translated. A new check stops labels from reaching the screen without going through the translator.

## [0.11.6] - 2026-11-06

### Added
- **Managed policy for studios** (docs/guide/studios.md "IT deployment"): `policy.json` in `/etc/sculptforge`,
  `/Library/Application Support/SculptForge` or `C:\ProgramData\SculptForge` (or `SF_POLICY` when there is none) locks
  AI on or off, network features, the allowed AI providers and addresses, sign-in for AI, AI tools (MCP on or off,
  never controlling the window, allowed kinds of command), the update check, channel and feed. Locked settings say
  **Managed by your studio**; a broken policy fails closed. `sculptforge-cli --policy` shows what it manages.
- **AI audit log**: every AI tool (MCP) command, refused ones too, and every Brush Lab and Generate 3D request is a
  JSON line (time, user, host, client, command, a summary of its settings, result) in a local file or a share the
  policy names, rotated by size. No artwork, keys or long text. `sculptforge-cli --audit-log` prints the path.
- **Studio sign-in** (Okta, Microsoft Entra ID, Google Workspace, Auth0, Keycloak): OpenID Connect device sign-in in
  the artist's browser, no local listener; tokens in the keychain, sent only to the studio's own AI gateway. **Edit >
  Preferences > AI > Studio sign-in**, or `sculptforge-cli --sign-in`.
- **AI provider presets** in **Edit > Preferences > AI > Provider** (also in Brush Lab): Anthropic, OpenAI, Ollama, LM
  Studio, vLLM, llama.cpp server, LiteLLM proxy (a studio gateway for Bedrock, Vertex AI and Azure OpenAI) and
  OpenRouter.
- Each release carries a CycloneDX software bill of materials (`SculptForge-<version>-sbom.cdx.json`), covered by the
  signed checksums. A one-page security overview for IT reviews is in the guide.

### Changed
- An empty shelf is hidden when **Customize Shelves** is off, and the canvas takes its space; it returns while
  customizing so items can be dropped back onto it. Saved layouts with empty shelves load as before (#139, thanks
  ebarranco).

### Security
- AI keys (Brush Lab, Hugging Face, fal.ai, Meshy) are stored in the operating system's keychain (macOS Keychain,
  Windows Credential Manager, Linux Secret Service) instead of `ai.json`; keys already in `ai.json` move there at the
  first start. Without a keychain (`SF_KEYCHAIN=none`), a key lasts for the session; environment variables still work.

## [0.11.5] - 2026-11-06

### Added
- While the **S** (Size) pop-up is open, the brush ring stays on the model at the point where it was opened and shows
  the size being set, live while dragging and before Enter while typing a number (#138). **O** (Falloff) draws the
  inner Falloff ring the same way. The ring lies under the pop-up so its number stays readable.
- **Simplified Chinese interface** (Preferences > Interface > Language): the Traditional Chinese translation by
  yoyomaimai (#114) in simplified characters, reviewed for mainland usage (鼠标, 软件, 文件, 视图, 菜单, 设置, 工具栏, 默认 and 预设, 撤销,
  rows and columns), every label covered. Brush and tool names stay in English. The characters come from a small
  built-in Noto Sans SC subset (SIL OFL), so nothing needs installing. zh-CN, zh-SG and zh-Hans codes select it;
  zh-TW, zh-HK and zh-MO keep Traditional.

### Changed
- **Help > Connect an AI tool** is the in-app guide to live mode: 1. pick your tool (Claude Code, Claude Desktop,
  Cursor, or any other in the list) with the exact command or settings for this install, now for the live-mode server
  (`sculptforge-cli --mcp --attach`, listed as `sculptforge-live` beside a headless `sculptforge` entry); 2. the
  live-mode switch; 3. what happens next; four example prompts with Copy. The plan notes moved to a **Plans and
  sign-in** tooltip; the headless server and the Claude Desktop bundle are in the user guide.
- The live-mode dialogs (**Let an AI tool control this window?**, **Allow this AI step?**) look like the app's other
  dialogs: one text width, two buttons of one width (the answer first), no close box (Deny or Escape), the code in a
  large font instead of a scaled-up small one. While the approval is open the Connect window steps aside, so two
  dialogs never stack; after Approve it closes and the badge takes over.
- **Show SculptForge on Discord** shows the new SF icon.

### Fixed
- **Show SculptForge on Discord** stays up to date. Changes made in quick succession (opening files, typing the
  challenge) used to be dropped by Discord after the fifth in 20 seconds. Now the latest always arrives. After Discord
  restarts, your status is back within seconds instead of a minute.
- Discord no longer shows SculptForge while it isn't running. Runs by scripts and test tools (benchmarks, offscreen
  checks) never show it, whatever the preferences say. On Linux, a process SculptForge starts (an AI worker) can no
  longer keep the connection, and the status, open after SculptForge quits.
- `--measure-idle` reported about 100 % of one core on Windows while the app sat idle: it timed itself with the C
  library's clock, which on Windows counts wall time, not processor time. It now reads the process's real CPU time on
  every OS. Measured from outside on Windows (RTX 3060), idle 0.11.1 and 0.11.2 (a sphere open) use 0.00 % of a core,
  and Linux uses 0.7 %: there was no busy loop. The idle tests now also fail if the app uses more than 2 % of a core
  over 30 s.
- The **Paint** menu jittered on a short screen (reported at 1280x720 fullscreen, thanks ebarranco): taller than the
  space under the menu bar, it scrolled, its colour picker shrank under the scrollbar, the menu stopped scrolling and
  grew again, every frame. A menu that scrolls now widens by its scrollbar instead.

## [0.11.4] - 2026-11-05

### Added
- **Live mode: an AI tool sculpts in the open window while you watch.** Turn on **Edit > Preferences > AI > Let AI
  tools control this window** (off by default) and connect Claude Code or any MCP client with
  `sculptforge-cli --mcp --attach`. You approve each connection (a 6-digit code), an **AI connected** badge has
  Disconnect, every step lands in Undo labelled **AI:**, and files outside the project, overwrites, scripts and the
  network ask you first. The AI can see its work (`viewport_image`, `view_turntable`, `view_set`), draw strokes in
  screen space (`stroke_screen`), block out forms from Forge Spheres in one call (`blockout`) and check proportions
  (`measure`, `scene_overview`). Local only: a socket / pipe just your user can open, no network port.

### Fixed
- **Shading after strokes**: a data race in the GPU vertex upload (several threads writing the same vertex's cavity
  bits) could leave rare wrong shading after a stroke. Each vertex is now written once.

## [0.11.3] - 2026-11-05

### Added
- **Help > Connect an AI tool** (while AI features are on): an "I have a subscription" picker (Claude, ChatGPT,
  Gemini, Grok, other tools) and, for this install, the exact command or configuration for Claude Desktop, Claude
  Code, Codex CLI, Antigravity CLI, Gemini CLI, Grok Build, Cursor, VS Code, Visual Studio, JetBrains AI Assistant,
  Zed, Windsurf (Devin Local), GitHub Copilot CLI, Cline, Continue, Kiro, Amazon Q Developer CLI, Warp, Goose,
  opencode, Rovo Dev CLI, LM Studio, Jan and the OpenAI Agents SDK, each checked against the vendor's documentation,
  with Copy buttons. Remote-only apps (the ChatGPT and Grok apps, Rovo on the web) are named as such: SculptForge runs
  no network server.
- A Claude Desktop bundle (`SculptForge-*.mcpb`) for Windows, macOS and Linux on every release, and `server.json` for
  the official MCP registry.
- The MCP server (`sculptforge-cli --mcp`) gains `viewport_image` (a clay-shaded picture of the scene from any angle,
  to check each step) and recipes as MCP prompts: a creature head, a stylised bust from a reference image, a
  game-ready asset (retopology, UVs, bake, LODs), rock variations and a step-by-step lesson. Its server info carries a
  title and clearer instructions.
- AppImage: `SculptForge.AppImage --cli ...` runs the command-line tool inside it (so MCP clients can start it).
- Guide (Scripting > AI agents): every client's setup, your own agent, and plain function calling with
  `sculptforge-cli --schema` for the OpenAI, Gemini and xAI APIs.
- Freeze Levels (`subdiv_freeze`, `dyntopo freeze_levels=true`): turning on Dynamic on a Part with subdivision levels
  offers to keep the level shown as one plain mesh and turn Dynamic on, one undo step, instead of a dead-end message.
  The Draw palette shows the same button while Dynamic waits on levels.
- View > Views: Front, Back, Left, Right, Top and Bottom buttons (Numpad 1 / 3 / 7, Ctrl for the opposite side, in
  every input style), and named saved views: Save View (Ctrl+Alt+Numpad 0), click a name to go back, Numpad 0 for the
  last one. Saved with the project.
- Mask darkness (Preferences > Interface and Tool > Masking).

### Changed
- The app icon is the orange SF mark (as on sculptforge.app) in the task bar, Dock, Start menu, launchers and the
  title bar; the bust stays as the illustration in Help > About, What's New and the membership card.
- Masked areas show as a cool dark tint with a soft edge instead of near-black, so the form stays readable.
- The wireframe fades edges shorter than a few pixels: a dense mesh shows a light veil, not a dark moire.
- Options that are on (toggles) have an accent-tinted fill in every colour scheme, not just a lighter grey.
- Quad Remesh guide curves draw smooth, with stroke smoothing while drawing and a dark outline for contrast.
- Tool > Geometry (from Discord): **Add Level** and **Subdivide (removes levels)** are named for what they
  do and sit apart: Micro in its own Micro Detail group, Subdivide under Change the Mesh (no levels). On a Part with
  levels, Subdivide asks first ("This removes your N subdivision levels"), with Don't ask again; Remove Below and
  Remove Above ask too (Ctrl+Z still brings the levels back).
- Tool > Parts > Extract says to mask first when there's no mask, instead of only greying out its buttons.

### Fixed
- **Quick Remesh** and **Tool > Remesh > Voxel Remesh** of an open Part (the Stylised Head starter, open at the neck,
  especially after a Move pull near the neck) gave a thin shell full of holes: the outside flowed in through the
  opening. Open borders are now capped before the voxels are made (only for the remesh; the Part's own surface is not
  touched), and a Part that still isn't a closed solid (borders that can't be capped) is left unchanged with a message
  pointing to **Tool > Geometry > Fill Holes**, instead of a broken result.
- **UV Editor** at UI scale 2.4 (a 4K screen): the **On model: Colours / Checker** row was cut off and **Frame** was
  drawn over it, so clicking Frame toggled Colours. The toolbar now measures each control (in the interface language)
  and wraps onto more lines when it needs to; every control is where it is drawn.
- **UV Editor**: the "No UVs yet: pick a method and Unwrap" hint was cut off on both sides in a narrow view or at a
  big UI scale (240 %); it now wraps inside the view, and it is translated.

## [0.11.2] - 2026-11-05

### Fixed
- Orbiting a dense scan with a micro level right after big strokes is smoother on slower computers: the shading
  that catches up after the strokes now takes a few milliseconds a frame while the view moves, and the rest when it
  stops (on scans of around 100 million triangles; smaller ones were already smooth).
- **Help > Benchmark** no longer stops at "settling" on slower computers when the scene takes a few seconds to open.
- Move, Scale and Rotate (the Transform gizmo and the `transform` command) with a sculpt layer active now record into
  that layer, masked or not, like a stroke (#133, thanks Devon0209): the base mesh stays, the layer's weight dials
  the move in and out, undo works. With Base mesh active they move the base and every layer, as before.
- **Micro levels: Sharp Crease, Crease and Pinch** at high intensity left prominent random noise. They now pull the
  height profile together the way the brushes pull a mesh, resampling the heights from where the pull brings the
  surface, so nothing grows from dab to dab; big brushes stay clean too (#125, reported by RodTDai).
- **Wire** on a micro level showed nothing; it now draws the edges of the level below the micro level (quad diagonals
  left out, as on a mesh) on the micro surface (#128, reported by RodTDai).
- With **Edit > Preferences > AI > Enable AI features** off, the Mesh menu still showed a **Generate 3D** section; it
  is now **From Image** and holds only the offline Relief, Inflate and Stamp (the AI entries were already gone). The
  status messages after opening an image point there too (reported by ebarranco on Discord).
- A pen lying still in range (laid on the tablet, or held still above it) kept sending a hair of tilt and sub-pixel
  motion, and each event counted as the pen in use: the mouse and trackpad could neither move the cursor nor click for
  as long as it lay there, and the pen pulled the cursor back to itself. With a Wacom, a SpaceMouse and a trackpad on
  a Mac the window seemed frozen and the mirror's X out of reach (reported by phoenix on Discord). Only touching,
  buttons, coming into range, pressure and real movement count now.

### Added
- **Rotation for vector displacement stamps** (#136, thanks DonnieAlex): with the VDM brush, **Sculpt > Brush > Vector
  Displacement > Stamp rotation** has Follow stroke direction (Drag Stamp turns with the drag; off, the drag only
  sizes the stamp), Angle and Angle jitter (a random turn per stamp), kept per brush like the alpha options.
- Brush files keep the alpha's **Angle** and **Angle jitter** as well as Follow stroke direction: Save Brush Settings
  on a custom brush writes all three into it, so shared brushes (brush codes, .sfpack) turn their alpha the same way.
- **Maya style view keys** (#134, thanks RodTDai): hold Alt, then add Ctrl, and a left drag rolls the view (left /
  right); Alt+F frames the active Part; Alt+H resets the view (front, upright, perspective, everything in view). Ctrl
  first (or both together) still masks with Ctrl+Alt, on the model and beside it.
- **Edit > Preferences > Input > Wheel zooms toward the pointer** (#134): the wheel zooms toward the point of the model
  under the pointer, which stays put. On with the Maya style; the other styles keep zooming toward the middle (the box
  turns it on in any style). **Reset view** is also an action in the Controls window, for a key of your own.
- **Help > Record a performance trace** (#127, thanks RodTDai): while on, `sculptforge-trace.log` beside
  `sculptforge.log` records every frame over 33 ms with where its time went (events, dabs, UI, GPU uploads, drawing,
  GPU time), each stroke's timings, commands that held up the frames, background jobs starting and ending, the mesh
  size, subdivision and micro level, and the GPU, driver and CPU. Off by default and costs nothing when off; two files
  of 2 MB at most (`sculptforge-trace-previous.log`); a local file only, nothing is sent anywhere.
- **Traditional Chinese interface** (#114, translation by yoyomaimai): Preferences > Interface > Language (the button
  with its Chinese name; saved as `zh-TW`). About 740 labels, Taiwan usage, brush and tool names kept in English;
  anything not translated yet stays in English. The Chinese glyphs come from a small embedded subset of Noto Sans CJK
  TC (SIL OFL), loaded only while the interface is in Chinese.
- The title bar's triangle count adds the micro triangles of the visible Parts while there are any ("20.5k + 5.24M
  micro"), and so does the classic look's ActiveTris readout (#125).

### Changed
- Micro levels: a big brush stroke on a dense scan finishes sooner after the pen lifts. The dabs still waiting at the
  lift go through the plain mesh's own batched path (exactly what the plain brush does), and the stroke stays one undo
  step.
- **UV Editor > Pack: Columns x Rows** (#135, thanks RodTDai): the UDIM Tiles slider is now a **Columns** (1-10) and
  **Rows** (1-10) grid, so a 10 x 2 layout fills 1001-1020 and 4 x 3 stays four tiles wide. Pack at Density spills
  within the Columns too. Projects keep their grid; new ones take the last one used. Scripts: `uv_pack` and
  `uv_unwrap` take `columns=` and `rows=` (`tiles=` works as before).
- New icon and logo.
- **Spanish and Traditional Chinese cover the whole interface**: about 950 labels and help texts added to each (UV
  Editor, Quick Remesh, Preferences > Input, Packs, Bake, Fill layers, Forge Spheres, SpaceMouse...), from 47% and 44%
  of the interface to 100%. A new test keeps it there: a label without both translations fails the build.
- **Tool > Remesh > Voxel Remesh**: the Resolution slider goes from 32 to 512 (was 64 to 400), as the `remesh
  resolution=` command does (asked by fxrtst on Discord). 512 is safe on 8 GB: a 28M-triangle scan in about 8 s (14 s
  on 4 cores) into about 760k triangles; a round 2M sculpt in about 3 s into about 2.5M triangles, 2.2 GB at the peak.
- **Big brushes keep up better on 6+ core machines**: with a brush of 160 px or more, the lighting now follows the
  brush's own shape while you drag, and the exact shading lands behind it and at pen-up, so big strokes stay closer to
  the pen. Machines with fewer cores keep the previous behaviour.

## [0.11.1] - 2026-11-05

### Added
- **Rename and organise your Lit Spheres** (#124, thanks Pumaman101): **Rename...** and **Move to folder** (existing
  folders, **New folder...**) in the right-click menu of the material picker, **Render > Materials** and the Library's
  Material tab rename or move the image in the Lit Spheres folder; a name in use is refused, nothing is overwritten,
  and projects that use a renamed one still find it (by its pixels). Sub-folders of the Lit Spheres folder (one level)
  are headings in all three lists. Pack, studio-folder and project-only Lit Spheres show the items greyed out with the
  reason. Scripts: `rename_litsphere`, `move_litsphere`.
- Dropping an image onto the Library's Material tab loads it as a Lit Sphere (#124); dropped on the canvas it does
  what it did before.
- **Founding Members**: the first 100 members keep a Founding Member badge, their name in the credits (Help > About,
  the website's Members page) and their price for good; the membership page counts the places left
  (website/founding.json).
- **One-click update** (the update banner's **Update** button) for the Linux AppImage and the Windows installer and
  portable zip: background download with progress and Cancel, then Restart now or Later (installs at quit). Files come
  only from SculptForge's GitHub releases (every redirect checked, TLS verified); the release's SHA256SUMS.txt must
  carry an Ed25519 signature under the key built into the app, and the package must match its checksum, before
  anything is written in place or run. The AppImage is replaced in one atomic rename with the old file kept as `.old`
  until the new version has started; a new version that doesn't start is rolled back. Flatpak, .deb/.rpm, AUR and
  Homebrew installs are never replaced (the banner names the command or says to download). macOS keeps the Download
  button for now. See the guide's Installing > Updating.
- **Member builds** (Preferences > Updates): GitHub sign-in with the device flow for the "SculptForge Member Builds"
  app, which can only read the member repository's releases; the token lives in the OS keychain (Windows Credential
  Manager, Secret Service on Linux; macOS later), never in settings or logs, and Sign out removes it. The update check
  then also lists the member releases; they are verified exactly like public ones.
- **Big-mesh tip**: shown once, the first time a scene holds more than about 20 million triangles (micro levels
  counted): what got faster on dense meshes and the settings that matter (Background Preview, View resolution), with
  **Performance settings** and **Got it**. Never during a stroke, a benchmark, the welcome, What's New or the quick
  tour; stored in project.json as soon as it shows, so it never comes back.
- **Pen pressure per brush** (#122, requested by Zoldyck-Kill): every brush has its own **Pen pressure: Size** and
  **Strength** switches, **Use global** / **On** / **Off**, in **Brush > Pen pressure**, Brush Lab and **Edit >
  Preferences > Tablet**. **Use global** follows Pressure > Size / Strength as before; **On** and **Off** override
  them for that brush. Kept per brush with its other settings (**Save Brush Settings** keeps them, **Reset Brush to
  Default** puts back the default) and in a custom brush's `.sfbrush`. Move, KelvinGrab, KelvinTwist, KelvinScale,
  Tendril and Elastic Tendril start with Size off; older saved settings load as Use global. Command:
  `brush_pen_pressure size=on|off|global strength=on|off|global`.
- **Quick Remesh** (Tool > Remesh, #121, thanks Zoldyck-Kill): with it on, Shift+R, or N held while clicking or
  dragging on the background, remeshes the active Part at the Voxel Remesh resolution in the background (progress bar
  and Cancel as the button; Keep Masked and Keep Texture apply). One undo step per remesh; a stroke or undo made while
  it runs is never overwritten (it remeshes again). Both keys are free in every key style and change in Preferences >
  Hotkeys; on the model a press stays a brush stroke.
- **Remesh after each stroke** (Tool > Remesh, off by default, #121): after pen-up, a stroke that stretched edges past
  1.6 times their length remeshes the active Part in the background; sculpting never waits for it. Not on Parts with
  subdivision levels, sculpt layers or a painted texture.
- **Rodin 2.5 (Hyper3D) via fal.ai** (#123, thanks ElgoogUdiab): **Generate 3D > fal.ai > Model** lists **Rodin 2.5**
  and **Rodin 2.5 Fast**. Image and text both work; the untextured GLB goes through the usual import and remesh. Uses
  your fal.ai key (`FAL_KEY`), nothing else is contacted. Commands: `image_to_3d service=fal
  model=fal-ai/hyper3d/rodin/v2.5`, `text_to_3d service=fal model=fal-ai/hyper3d/rodin/v2.5` (other fal models keep
  Hunyuan3D 3.1 Rapid for text).
- **Studio mode**: `--studio studio.json` (or a studio build) starts SculptForge with no outside connections: no
  public update check, AI services, community gallery or Discord presence, and network sockets only on this computer.
  Only the studio's own update channel or mirror is reached. `--offline` (or `SF_OFFLINE=1`) does the same with
  nothing allowed. See the user guide's "Offline deployment".
- **Touch screens and trackpads**: two fingers over the model pinch to zoom and twist to roll the view, and on a touch
  screen slide to pan; they never sculpt. One finger on a touch screen still sculpts. Thanks to phoenix (Discord) for
  the report.
- **Hold during strokes** (Preferences > Input > SpaceMouse, on by default): while you sculpt, paint or mask, the
  SpaceMouse leaves the view alone and its buttons do nothing, so a hand on the cap never moves the model under the
  pen or mouse. Pointer events from a SpaceMouse that the system also lists as a mouse are ignored. Thanks to phoenix
  (Discord).

### Changed
- **Faster builds from source**: on Linux the build links with mold when it is installed and precompiles the standard
  library and glm headers; app code the tests also run is a static library both link, so it compiles once. Packagers:
  `-DSCULPTFORGE_MOLD=OFF` keeps the system linker (the release packages do), `-DSCULPTFORGE_PCH=OFF` turns the
  precompiled headers off. See docs/build-speed.md.
- The command search and the Library filter also find Lit Spheres by "material capture" and "material image".
- Membership: **Member Requests** (one request per member per month: brushes, alphas, materials, small tweaks;
  "Requested by @name" on each item; out to members at month end, free for everyone a month later) replace the monthly
  brush and alpha pack, on the website, in the app, the guide and the README.
- The membership card: the full card shows on the first start only (and from Help > Support); after that a small card
  along the bottom of the canvas comes at a good moment (about 20 minutes of active sculpting in a session, a Save
  Render, the first start after an update, the monthly challenge's results), at most once a week, never mid-stroke or
  during a job. **Become a member**, **Not now** (a week) and **I'm already a member**, which signs in with GitHub
  like member builds: a member never sees it again (and gets member builds); no sign-in hides it for three months.
  Signed-in members never see it. The 10-hour reminder and the old "Maybe later" are gone.
- Memberships: Member ($5 / month or $48 / year) and Studio (a personal quote, up to 10 artists) replace Supporter,
  Insider, Studio and the one-time payment, on the website, in the support card, the Quick tour, the welcome note, the
  update banner ("Members get betas early") and the guide.
- Betas are a member perk: `X.Y.Z-beta.N` is published in the private members' repository and posted in
- **Release packages on staging**: the merge batch builds the release packages on the `staging` branch beside CI, and
  main reuses them. A release batch carries the version bump, so the release promotes packages that were already built
  and tested for the exact tagged commit: tag to published takes about 5 minutes instead of about 25.
- **Studio membership**: a personal quote for up to 10 artists (Founding Studio for the first 10 studios), now with the studio's own isolated build, a pinned version with security fixes, an offline signed
  installer and up to 3 custom items a month.
- **Testing flow** (docs/testing-flow.md): each change is tested once per tier instead of four times. T0 is
  `tools/test/impacted.py`, the tests a change can break, from the build graph. T1 is the whole suite once per merge
  batch on a GPU machine, in parallel with T2, CI on the `staging` branch; main fast-forwards only when both pass, and
  CI on main reuses that run. T3 is a nightly label and workflow for benchmarks and heavy meshes. `tools/test/run.py`
  wraps ctest with a content-hash test cache, one rerun for flaky tests (logged in tests/flaky.md), and a 20-second
  budget per test. A release bump that only adds paperwork reuses CI instead of waiting for it again.
- **Preferences save themselves** (#117, thanks fenixpoints): the key style, shortcuts, tablet, interface, performance
  and other preferences, and the radial menus, are written to ui.json half a second after they change (and at quit),
  through a temporary file. The layout is kept only by the new **Save Layout** (Edit > Preferences > Saving & Layouts). The old
  save command and its Ctrl+Shift+I key are gone; keymaps and macros that name its id (`config.store`) still load, as
  **Save Preferences Now** in the command palette.
- **SculptForge keys: I is Falloff** (as O); U stays Intensity. The Classic sculpting keys keep S size, U intensity, I
  colour intensity, O falloff (#117).
- **Plain names** for controls that carried another application's labels: Size, Intensity, Colour intensity, Falloff,
  Ctrl+hover help, Help box opacity, Customize Shelves, Reset Layout and Shortcuts, Revert to Saved Layout, Export /
  Import Interface, Lower / Higher Level, Remove Below / Above, Project Detail, Lasso Mask, Rectangle Mask, Radial
  Copies and Group from Mask. Script commands, their parameters and saved files are unchanged.

### Fixed
- Pinch and two-finger rotate did nothing on macOS trackpads and touch screens. Thanks to phoenix (Discord).
- **Big brushes on scans with micro detail**: on a micro level over a dense scan, a large Standard, Clay or Inflate
  brush now moves the base surface the way it does on a plain mesh, and the micro detail rides along untouched (one
  undo step, as before). A big Clay stroke there could freeze the app for seconds, throw spikes hundreds of units long
  and coarsen the whole level's detail; orbiting after such strokes could drop below one frame a second. Masks, hidden
  faces and alphas keep the detail brush.
- Orbiting a dense model right after sculpting no longer hitches on slower processors. The lighter copy that is drawn
  while the view moves was rebuilt in batches that a slow CPU took about 160 ms to finish, so the first frames of the
  orbit froze. Batches are now sized to fit a few milliseconds a frame. After a stroke the copy is also brought up to
  date while the view is still, so the next orbit starts with it ready (15M triangles, simulated integrated-graphics
  profile on slow cores: worst orbit frame 166 -> 24 ms).

### Security
- Release checksums (SHA256SUMS.txt) are now signed with Ed25519 (SHA256SUMS.txt.sig, a 64-byte raw signature); the
  release workflow checks the signing secret against the key compiled into the app.

## [0.11.0] - 2026-11-04

### Added
- **Fast Big Brushes (Experimental)** (Preferences > Performance, off by default): a dab that reaches more than
  150,000 vertices takes its plane from an even sample of them and turns the shading along with the move it makes
  (from the brush's own slope, no neighbour walks), and the dabs waiting for a frame go through the vertices together
  in one pass, so the normals, the picking structure and the GPU copy are updated once a frame instead of once a dab.
  Every vertex still moves by the brush itself; the exact shading follows behind the brush and when the pen lifts.
  Standard, Clay, Flatten, Crease, Pinch and Sharp Crease; Trim takes the sampled plane and shading but not the fused
  pass. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas are placed dab by dab as
  before. The result matches the dab-by-dab stroke to within about 2% of how far it moved the surface
  (tests/test_beta_boost.cpp).
- **Brush packs**: 60 built-in brushes in six packs (Clay & Form, Hard Surface, Organic & Skin, Cloth & Folds, Damage
  & Wear, Ornament), made from SculptForge's own recipe engine and procedural alphas. A pack brush picked the first
  time brings its alpha (and turns it along the stroke where that helps). Guide chapter [Brush
  packs](docs/guide/brush-packs.md).
- Six new procedural alphas: **Cobblestone**, **Leather Grain**, **Hex Plates**, **Knit**, **Bolt** and **Chips** (21
  built-in alphas in all).
- **Sort** menu on the brush grid and list, the Alpha palette, the Material picker and the Library: A-Z (the default),
  Recent, and Pack (brushes, alphas). Saved in the preferences. The Alpha palette gets a filter field.
- **Mask by peaks**, **Mask by colour** and **Mask by facing** (`mask_by_peaks`, `mask_by_color`, `mask_by_facing`),
  and `brush_use name=...` to pick a library or pack brush from scripts and macros.
- Brush recipes (.sfbrush, brush codes) may name a built-in `alpha` and `alphaFollow`; older files are unchanged.
- **Quick tour** (Help > Quick tour, the welcome, and once when the Classic sculpting keys are picked): ten slides
  with pictures of SculptForge; **Show me** opens and flashes the panel while the tour waits in a bar at the bottom.
  The last slide is about memberships; **Maybe later** closes it for good. Guide chapter **Quick tour for experienced
  sculptors** (replaces the old comparison chapter).
- Experimental toggles in Preferences > Performance, all off by default. **Live Move**: the GPU draws a Move drag from
  the grab's start positions and the whole move is applied once at pen lift (one grab, equal to the per-frame grabs to
  1e-6). It falls back to the normal Move with masks, hidden faces, sculpt layers, micro levels, Connected Only or
  View falloff (`SF_LIVE_MOVE=0/1`). **Background Preview**: the predictive preview is drawn for background dabs
  (meshes of 2M+ vertices), and the frame no longer waits for a batch; the solver's dabs are unchanged
  (`SF_BG_GHOST=0/1`). **Fast Upload**: stroke uploads are packed into persistently mapped staging buffers
  (GL_ARB_buffer_storage) and copied on the GPU (`SF_PERSISTENT_UPLOAD=0/1`). The research behind them, including a
  design for focus detail on billion-polygon assets, is in docs/design/perf-moonshots.md.
- **Cmd+, / Ctrl+, opens Preferences** (#111, suggested by fenixpoints).
- **Show SculptForge on Discord** (Preferences > Integrations, off by default; idea by ebarranco): Discord shows
  SculptForge, its icon and the elapsed time; optionally "Monthly challenge: <theme>" (typed, 64 characters at most)
  and the file's name (never its folder). Nothing else is sent. It talks only to the Discord app on the same computer
  through Discord's local connection (no network connection, no port, no sign-in), sends its status and nothing else,
  and ignores whatever Discord sends back. See the guide's "Show SculptForge on Discord".

### Changed
- **Tool > Masking** is one panel of buttons with pictures and a hint each: Shapes, Mask by and Adjust, with their
  options under **Mask by options**.
- Brushes, alphas, materials and Library files list A-Z by default (alphas and materials were in a fixed order;
  Library projects were newest first, which is still one click away under **Sort: Recent**).
- The command search (F3) finds features by plain sculpting words: remesh, voxel, retopo, quads, multires, groups,
  clip, trim, slice, folders, insert, kitbash, vertex color ("Quad Remesh (also: retopo)").
- Scripts, commands and file names use SculptForge's own names throughout (`part_*`, `forgesphere_*`, `bridge_*`,
  `facegroup_*`, `load_litsphere`, `library_open`, `layout=classic`, `input_style classic`, the `--facegroups` flag,
  the `SCULPTFORGE_LITSPHERE_PATH` variable). Scripts, macros, keymaps, radial menus, packs, projects and preferences
  from older versions still load: their old names are read once and mapped to the new ones. The old command-line flag
  and environment variable names are no longer read.
- **Micro levels on slower computers**: while a stroke runs, the shading of what it changed takes at most about 10 ms
  a frame (measured on the computer), so big strokes keep up with the pen; the rest of the shading follows right
  after, as before.

### Removed
- The library export plug-in for another sculpting app and opening its library files through it. A folder of numbered
  Bridge files still opens as one scene.

### Fixed
- **Pattern brushes on micro levels** (#120, reported by RodTDai): a brush recipe on a micro level was a plain
  Standard dab, without its surface pattern (Dragon Scales, Skin Pores, Cracks...) and building up even when the
  recipe carves. It now keeps the pattern and its depth's sign there; planes, pinch and drag still don't apply to
  micro levels.
- **Windows portable zip starts on a fresh PC** (#109, reported by git-tiger): the Visual C++ runtime (msvcp140,
  vcruntime140, vcruntime140_1) now ships next to sculptforge.exe in the zip and the installer; before, a PC without
  the Visual C++ Redistributable couldn't start it. When SculptForge can't start (no OpenGL 3.3, an old graphics
  driver) it now says why in a message box, with the log's path, instead of quietly exiting.
- **Move with Pressure > Size on a pen** (#122, reported by Zoldyck-Kill): Move and the Kelvinlet grab brushes set the
  area they grab at the press, when a pen barely touches, so with Pressure > Size on they grabbed only a few percent
  of the brush and seemed not to work. They now always grab with the full brush size; Pressure > Strength still
  applies.

[Unreleased]: https://github.com/islandmed/SculptForge/compare/v0.12.4...HEAD
