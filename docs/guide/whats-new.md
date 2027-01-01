# What's new

What changed in each version of SculptForge, newest first. The first time you start a new version, a window
shows its main features, each with a **Try it** button; **Help > What's New** opens it again. Below are the last
three versions in full, then the older ones in groups. Every detail is in the
[changelog](https://github.com/islandmed/SculptForge/blob/main/CHANGELOG.md).

## Version 0.16.27

```features
date: 2026-12-28
tagline: Fixes a crash with the Cloth brush on models of two million points or more
title: Cloth brush crash fixed
line: SculptForge could crash when you used the Cloth brush on a model of two million points or more after sculpting on a smaller one.
action: guide:sculpting.md#cloth-brush
```

- **Cloth brush**: SculptForge could crash when you used it on a model of two million points or more after sculpting on
  a smaller one. Dark speckles from the same cause are gone too.

## Version 0.16.26

```features
date: 2026-12-26
tagline: Undo of big strokes is quicker on dense models, and a stroke stays whole when you move a layer's weight right after it
title: Quicker undo of big strokes
line: On very dense models, undoing a stroke that moved a large part of the model takes less time. Nothing to switch on.
action: guide:performance.md#working-with-big-meshes
title: Strokes stay whole
line: On dense models, change a layer's weight or a face shape, or press Play on a layer, right after a stroke: the stroke keeps its shape.
action: guide:layers.md#adjust-and-preview-weights
title: Wacom Intuos Pro on Linux
line: With Wayland, short strokes could go missing; they should now all start. We haven't tried it with a real pen: tell us how it goes.
action: guide:sculpting.md#pen-pressure-and-tablets
title: Esc says what it cancelled
line: Press Esc while a stroke is still being finished: the stroke stays, and the status line keeps saying that the queued commands were cancelled.
action: guide:sculpting.md#strokes
```

- **Damaged project files**: some that used to close the app now open, and the app tells you when it had to repair
  one. Spikes from an old stroke stay in the model.
- **Wacom Intuos Pro on Linux (Wayland)**: a fix for short strokes that went missing. We haven't tried it with a real
  pen ourselves, so please tell us how it goes.
- **Strokes stay whole**: on dense models, moving a layer's weight or a face shape, or pressing Play on a layer, right
  after a stroke no longer disturbs the stroke.
- **Very heavy models**: big brushes need less time for each dab. A model of around 28 million triangles can still lag
  behind the pen, and quick strokes one right after another can get fewer dabs than in 0.16.25.
- **Undo of big strokes** is quicker on very dense models.

## Version 0.16.25

```features
date: 2026-12-24
tagline: Solo stays on while you pick Parts, and strokes keep their shape and place on dense models
highlight: Ctrl+Z undoes selections in Polygon mode
title: Solo stays on
line: Pick another Part and it becomes the solo one. Alt+S turns Solo on and off, Exit Solo at the top brings the rest back.
action: guide:parts.md#show-hide-and-solo
title: Big strokes keep their shape
line: On dense models, a very big brush keeps its shape over an edge or a second time over the same spot.
action: guide:performance.md#working-with-big-meshes
title: Strokes stay put
line: On dense models, turn the view right after you lift the pen: the stroke stays where you drew it.
action: guide:sculpting.md#strokes
title: Layer with Symmetry
line: With Symmetry on one axis and Dynamic off, the Layer brush no longer leaves a stepped line on one half of the model.
action: guide:sculpting.md#symmetry
```

- **Polygon mode**: Ctrl+Z steps back through selections, symmetry stops points at the middle and mirrors Merge and
  Collapse.
- **Solo stays on while you pick Parts**: the Part you pick becomes the solo one instead of Solo turning off. A
  **Solo: <Part>** label with an **Exit Solo** button sits at the top of the canvas while it is on, and **Alt+S**
  toggles Solo (rebindable, also in the command search).

## Version 0.16.24

```features
date: 2026-12-24
tagline: 249 new alphas in families, from skin and scales to leather, bark, rivets and ornament. Search them, star your favourites
highlight: Clip, inflate and one-sided scale on the Gizmo (requested by a member)
highlight: Curve handles, shape-keeping Resample and Push along curve (requested by a member)
highlight: Aim the gizmo, new pivot choices (requested by a member)
highlight: Primitives as brushes (requested by a member)
highlight: Patterns through UVs with no seams (requested by a member)
highlight: Twist and spread a tube point by point, subdivide before bake (requested by a member)
highlight: Exact tube thickness, XYZ rotation of repeated copies, low-poly quad bake (requested by a member)
title: 249 new alphas
line: Skin, scales, leather, bark, rivets, ornament and more, in ten families. Search by name or family, right-click to add a favourite.
action: guide:sculpting.md#the-alpha-library
title: A material per Part
line: Chrome eyes in a clay head: press M, switch Scene to This Part and pick a Lit Sphere for the active Part alone.
action: guide:vertex-paint.md#a-material-per-part
title: Unwrap all Parts
line: UV Editor > Unwrap all Parts gives every Part without UVs its UVs in one go.
action: guide:uv-editor.md#unwrap-all-parts
title: Tubes that spiral
line: Tool > Tube > Spiral (any profile but Circle): twist, spin and spread from start to end or by point, then Subdivide.
action: guide:tube.md#draw-a-tube
```

- **249 new alphas** in families: skin, scales, fabric and leather, hard surface, nature, ornament, noise, symbols and
  strips for Roll. Search them by name or family and star your favourites.
- **Gizmo keys on the scale balls**: <kbd>Alt</kbd>+drag a ball scales from the opposite side (that end stays put),
  <kbd>Ctrl</kbd>+drag flattens from that end (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>: from the far end),
  <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag inflates. <kbd>Ctrl</kbd>+drag copies with the move handles only. Rest the
  pointer on a handle to see what each key does. *Requested by a member*
- **A material per Part**: in the material picker (<kbd>M</kbd>) or **Render > Materials**, switch **Scene | This
  Part** and pick a Lit Sphere for the active Part alone: chrome eyes in a clay head. The **Scene** tile puts it back
  on the scene's material; saved in the project. *Requested by a member*
- **Console copy, fewer pop-ups, named My Panel entries**: click or drag over console lines and use **Copy selection**
  (or Ctrl+C), or **Copy all**; the Delete Part and Merge pop-ups have **Don't ask again until I quit**, with **Edit >
  Preferences > Interface** to turn the asking off or on; My Panel's right-click entry names the item (**Remove Create
  cube from My Panel**). *Requested by a member*
- **Curve handles and Push along curve**: drag Bezier handles on a curve's points, resample to a new count and keep
  the shape, and move the surface along a whole curve with one drag (**Tool > Tube**). *Requested by a member*
- **Turn the gizmo without moving the model**: hold <kbd>Alt</kbd> and drag a Move arrow and the whole gizmo swings
  toward the pointer (<kbd>Ctrl</kbd> for 15 degree steps); **Reset gizmo orientation** puts it back. **Pivot at** in
  the Gizmo panel: Unmasked centre, Centre of mass, Masked centre or Mask border centre. *Requested by a member*
- **Primitives as brushes**: the Insert shapes can go on the bottom shelf, take a key and be found in Search. The
  **Insert** bar picks **This Part** or **New Part** and where the Gizmo's pivot lands (**Base**, **Clicked point**,
  **Centre**). Drag a Library model onto the model with <kbd>Shift</kbd>, or press **Place on model**, and it stands
  where you put it, mirrored with Symmetry. *Requested by a member*
- **Patterns through UVs**: in the **Noise** window turn on **Through UVs**, or add a **Pattern** effect to a Fill
  layer, and an alpha tiles along your UVs with no seam at island borders. *Requested by a member*
- **Tube** keeps its curve: **Bake** and **Tube from curve** leave it hidden in a **Curves** folder, **Edit curve**
  brings it back and the tube follows; and **Shift+drag** a line across a model to wrap a ring round it.
- **Tube**: **Spiral** groups Twist, Spin and Spread and can set them for the whole tube, start to end or point by
  point; **Subdivide** makes the tube denser before Bake. *Requested by a member*
- **Tube**: **Set radius** gives selected points one exact thickness; **Repeat along curve** can rotate copies on X, Y
  and Z (also ramping along the curve); **Bake low-poly quads** makes a coarse all-quad mesh with a Face group per
  band. *Requested by a member*
- **Hide edge loop**: point at an edge and press **Ctrl+Shift+E** to hide the loop of faces through it; **Show edge
  loop** brings one back. Both are in **Tool > Visibility**.
- **Noise with alphas** no longer has to show a grid: the list starts with the alphas that repeat on every side,
  grouped and searchable.
- **UV Editor > Unwrap all Parts** unwraps every Part without UVs in one go, and the Parts list shows which Parts have
  them. *Requested by a member*
- **Custom alphas are remembered**: a picture you pick as an alpha stays the brush's alpha after a restart or an
  update, with its Roll, angle and tiling, without Save Brush Settings.
- **A model you add is always seen**: when an imported file lands inside the start sphere or behind your sculpt, or is
  far smaller or larger, the view frames it and a line offers **Scale to fit** or **Keep real size**.
- **AI checkpoints** go back even after a Part was set to flat shading or put in a folder.
- **Show SculptForge on Discord** is now on for new installs on macOS and Linux, and the Windows installer asks
  (ticked by default); turn it off in **Edit > Preferences > Integrations**. If you already had SculptForge, your
  setting stays as it was.
- **Parts**: Shift+click (or Alt+click) on an eye shows only that Part. Showing and hiding Parts is one **Undo** step:
  an eye click, **Alt**+click, a drag down the eye column, **Solo** or **Unhide all**. Undoing a deleted Part also
  makes it the active Part again.
- **Pen pop-ups stay open**: the size and intensity pop-ups (S, U, I, O), the Quick Menu, the stroke popup and the
  radial menus are no longer closed by a click a tablet driver sends beside a pen that only hovers; only a touch, a
  click, Esc or a pick closes them.
- **Redo**: Undo twice and Redo twice after an edit and a new Part brings both back.
- A light **Smooth** in the Deform panel no longer damages flat areas and sharp rims of a decimated model.
- **SpaceMouse**: with older models that never report letting go of the cap, the view stops when you let go instead of
  drifting on.
- **Auto UV** always ends: it shows what it is doing, **Cancel** stops it at any point, and on a mesh too detailed for
  it, it stops after 10 minutes with your model unchanged and offers **Decimate a copy**.
- Using **Fast Big Brushes** (**Preferences > Performance**)? Please switch it off: it can change the shape of strokes
  with a big brush, above all fast ones.

## Version 0.16.23

```features
date: 2026-12-22
tagline: Voxel Remesh now goes down to Resolution 4 for coarse starts, and a fix for holes down the middle in Quad Remesh with Symmetry at a high Target
title: Voxel Remesh from Resolution 4
line: Make a small closed mesh to start a sculpt from. Coarse, Medium, Fine and Very fine buttons sit under the slider.
action: guide:geometry.md#voxel-remesh
title: Quad Remesh fix with Symmetry
line: Fixes holes and slits down the middle with Symmetry at a high Target. Openings your model already has stay open.
action: guide:retopology.md#quad-remesh
```

- **Voxel Remesh Resolution** now goes down to 4 for very coarse starts, with **Coarse / Medium / Fine / Very fine**
  buttons under the slider (Medium is the default, 200). *Requested by a member*
- **iPad and Android store apps**: once you own the app, signing in with a member code no longer shows a line asking
  you to try or buy it.
- **Security, Live mode** (off by default): an AI tool you had approved could read or replace files without the app
  asking first. It now asks. If you use Live mode in 0.11.4 to 0.16.22, please update.

## Version 0.16.22

```features
date: 2026-12-22
tagline: More than 50 new materials for your sculpt, and a saved Parametric Head reopens with its sliders where you left them
title: More than 50 new materials
line: Skin tones, metals, wax, jade, ceramics, toon and ink looks. Search them, group them by family and star your favourites.
action: guide:vertex-paint.md#materials-lit-spheres
title: Parametric Head keeps your sliders
line: Save before Sculpt It, and the head reopens with every slider where you left it.
action: guide:parametric-head.md#shape-the-face
```

- **More than 50 new materials**, drawn by the app from a few numbers: nine skin tones, metals, wax, jade, ceramics,
  toon and ink looks, and reading aids such as **Form Reader**. Search them, group them by family, and star your
  favourites.
- A saved **Parametric Head** reopens with its sliders where you left them.

## Version 0.16.21

```features
date: 2026-12-21
tagline: On Android your sculpt is saved the moment you switch away and comes back as it was
title: Android keeps your sculpt
line: On Android, your sculpt is saved when you switch away and comes back as it was.
action: guide:projects.md#autosave-and-crash-recovery
```

- **Add to a shelf shows where it went**: in the 2027 interface, **Add to the top shelf** (right-click or long-press a
  control) puts it right after the tools, where you can see it, and it flashes; a folded shelf opens for it, and the
  status line says when it sits under a button.
- **Dynamic in the bar's More**: the 2027 bar's **More** has **Dynamic** (and its **Detail** while it is on), each
  with a star that puts it on the bar. **Solo** has its own button beside the view buttons again.

## Version 0.16.20

```features
date: 2026-12-21
tagline: Choosing Parts & Geometry in the Mesh menu opens the side panel again when it is closed
highlight: Menu sections always come up
title: Menu sections always come up
line: Mesh > Parts & Geometry opens again when the side panel is closed.
action: guide:parts.md
```

- **Mesh > Parts & Geometry** opens again when the side panel is closed.

## Version 0.16.19

```features
date: 2026-12-21
tagline: SculptForge opens in the new 2027 interface with more room for your model and one click back to your old layout, and Roll stroke lays your brush alpha along the stroke as one continuous strip
highlight: The 2027 interface
title: The 2027 interface
line: SculptForge now opens in it for everyone, once. Back to my layout, beside History, brings your old setup back.
action: guide:preview-2027.md#switch-it-on-and-off
title: Roll stroke
line: Your brush alpha rolls along the stroke as one continuous strip.
action: guide:sculpting.md#strokes
title: Mirror Copy follows the Gizmo
line: Move, turn or scale one copy and its twin mirrors live, as one undo step.
action: guide:linked-duplicates.md#mirror-copy
```

- **A new interface: 2027.** SculptForge now opens in it, once, for everyone: more room for your model, and one place
  for each control. Want your old setup? Press **Back to my layout** beside **History** at the top of the 3D view
  (phones: **More > Back to my layout**), or choose Classic in **Edit > Preferences > Interface**. Your own layout
  comes back exactly as it was.
- **Roll stroke** (Sculpt > Stroke, or **More** on the bar) lays a brush's alpha along the stroke like a tape, one
  whole alpha after another, end to end, so seams, stitches, chains, zips and treads come out as one strip instead of
  separate dabs. It works best with a patterned alpha (stitch, chain, belt) on gentle curves: each tile stays rigid,
  so tight turns show steps at the joins. With Dynamic on, Roll can finish a few seconds after you lift the pen on
  very dense meshes (every tile is laid, none skipped). A new **Roll Stitch** brush (Cloth & Folds) and a seamless
  **Stitch Strip** alpha start you off. *Requested by a member*
- **Blend across Parts** (Sculpt > Brush, off at first): smooth an appended Part into the one it overlaps. With
  Dynamic on, a stroke that starts on the join merges the two Parts and the seam remeshes away; with Dynamic off,
  Smooth rounds the join into a fillet and keeps the Parts apart. In the Classic layout it shows with **Show newer
  menu rows**.
- **Brush along curve** now follows the alpha's **Angle**, **Angle jitter** and **Follow stroke direction**, and a new
  **Whole stamps** option fits a whole number of stamps to the curve.
- A new install opens with a choice, **2027** or **Classic**, each with a picture. One click picks; **Preferences >
  Interface** switches any time.
- **Two-key shortcuts** switch (**Edit > Preferences > Input**, also in Search and Hotkeys): turn it off and single
  keys run the moment you press them. Keys in no two-key shortcut never wait. *Requested by a member*
- **Make Symmetric, both sides**: **Tool > Geometry > Symmetry > Both sides (average)** blends the two sides, then
  mirrors the result. **Grow visible** also answers to **Ctrl+Shift+X**.
- The experimental **Performance** settings now check there is memory for them, switch themselves back off if
  SculptForge crashed with them on, and a crash or a hang leaves more in the log.
- **Smoother trackpad zoom on macOS**: pinching follows your fingers and zooms where the pointer is; a two-finger
  slide zooms gently, by how far you slide, and no longer flies into or away from the model.
- **Polygon mode**: one Undo after **Span** puts the selection back too, and **Extrude** on a whole open plane now
  closes the back (**Close bottom**, on by default) so the result is solid.
- **My Panel** on its key stays as tall as what it holds: fold or unfold a section in it and the window follows, until
  you size it yourself. *Requested by a member*
- **Pose a Mirror Copy apart**: with **Follow** ticked the Gizmo moves, turns or scales one copy and its twin goes
  mirrored, live. Untick **Follow** under **Tool > Parts > Mirrors** and the copy and its Part move and turn each on
  their own, so the two ears can be posed differently. Strokes still change both, and **Symmetry > Local** still
  mirrors about the Part's own centre and axes. **Re-mirror** snaps the copy back. *Requested by a member*
- **Search help** (Ctrl+Shift+/) opens on every keyboard layout, including when Windows switches the input language on
  Ctrl+Shift.

## Version 0.16.17

```features
date: 2026-12-19
tagline: A parametric head to start from, Pose all Parts with brush moves, a Boolean preview while you drag, plus Render options for Blender and search in Help
highlight: Start from a parametric head
title: Start from a parametric head
line: File > New from Starter Mesh > New Parametric Head: shape a realistic head with sliders, then Sculpt It.
action: guide:parametric-head.md
```

- **Parametric Head**: **File > New from Starter Mesh > New Parametric Head** starts from a realistic head you shape
  before you sculpt (Masculine - Feminine, an Ancestry mix, Strength, named expressions, Random Face and fine
  sliders), then **Sculpt It** to sculpt it.
- **Pose all Parts carries brush moves**: Move, Clay and other brush strokes on the Pose Mesh now carry over to every
  Part at **Apply Pose**, on top of the Gizmo moves, in the same single undo step.
- **Boolean preview follows a moved cutter**: with **Tool > Parts > Boolean > Preview** on, dragging a Subtract or
  Intersect Part with the Transform gizmo now shows the cut moving with it, the cutter drawn see-through over the
  result (**See-through cutter** turns that off). **Esc** during the drag puts it back; **Make Boolean Mesh** applies
  it.
- **Eevee lighting options**: the Render window's new **Lighting options** set Eevee's own exposure, view transform,
  world (flat colour or a Sky, Sunset, Overcast or Softboxes environment with rotation) and a list of lights (angle,
  height, distance, power, size, colour, on/off), kept in the project. *Requested by a member*
- **Use viewport lighting** and a **Studio clay** look for Eevee renders: File > Render with... > Eevee > Lighting
  options > **Use viewport lighting** copies the viewport's lighting into the render's options: its lights (direction,
  colour, strength, shadow on or off), exposure and tone map, and the light of its PBR environment or its Lit Sphere,
  so the still comes out as bright and lit from the same side as the viewport. **Studio clay** is a new Look: the
  viewport's soft studio light with a soft key and a blue rim for a plasticine clay look. *Requested by a member*
- **Transform gizmo**: a thin outer ring in All mode scales the model evenly (drag out to grow, in to shrink), and
  **Sculpt > Draw & Tablet > Camera > Transform gizmo** (also **Look** in the Gizmo panel) sets Handle size, Line
  weight, Opacity and **Fade while dragging**, so the model shows through the gizmo while you drag.
- **Search help**: type what you want in your own words ("make it smoother", "lost my model") at the top of the
  right-click menu or **Help**, and get the control, its key and the guide section, with **Show me** and **Do it**.
- **Lighting presets**: **Material > Viewport Shading > Lighting presets** applies a whole lit look in one pick,
  starting with **Studio clay**. Save your own, share them as a small file.
- **Export timelapse** on Windows and macOS needs nothing installed: the video is made by the system's own encoder
  (MP4, H.264). Linux uses ffmpeg as before.
- **Polygon mode follows symmetry (first slice)**: with X, Y, Z or Local on, **Extrude, Inset, Bevel, Delete and
  Flip** and **gizmo moves, turns and scales of the selection** also act on the selection's mirror image, as one undo
  step, and the mirrored selection is drawn dimmer. The symmetry toggles are no longer greyed in Polygon mode. Radial
  mirrors the five operations but not gizmo moves yet; Edge loop, Span, Dissolve, Merge and Collapse do not mirror yet
  (they say so in the status line).
- **Polygon mode**: dragging on empty space now turns the view exactly as in sculpt mode (same speed and pivot, Lock
  camera respected), and a click there still deselects. Box-select from empty space with Shift or Ctrl held, with Lock
  camera on, or with the new **Box select from empty space** checkbox in Tool > Polygon.
- **Turntable video and GIF**: **File > Export > Turntable video...** turns your model once round into an MP4 or a
  looping GIF (or PNG frames for an editor), smooth and loop-ready.
- **2027 preview** (Edit > Preferences > Experimental): the first piece of the 2027 interface, off by default. The
  Ember look, a Tool Shelf with the brushes in seven families, and a Stroke Dock with Size, Intensity and a Falloff
  curve you can drag.
- **Open links in What's New**: a What's New line about a control now ends with a small link such as **Open Silhouette
  view**, which opens the panel that holds it and outlines it. <!--open:view.silhouette-->
- **Export timelapse** without ffmpeg now shows the steps for your computer: the install command with **Copy
  command**, **Pick ffmpeg** for a copy you already have (no settings or variables), and **Check again**, which starts
  the export.
- **Brush normal line is optional**: **Preferences > Cursor > Show brush normal line** (or the Quick Menu on
  right-click) hides the short line out of the brush ring's centre.
- **Brush size in mm is optional**: the Size slider reads "Size 60 px" again; turn on **Preferences > Interface > Show
  brush size in mm** (or right-click a Size slider) to add the real-world size.
- **My Panel** can lay its buttons out freely (**Settings > Layout > Free grid**: a button in any cell, gaps stay), is
  resizable however it opens, and can open as a popup at the cursor (**Settings > The key opens it as > A popup**)
  that closes after a click, like the Quick Menu (Space). It also takes a drag onto a window of its own again, and a
  right-click on a button lists **Remove from My Panel** once. *Requested by a member*
- **OBJ material zones.** Opening an OBJ now turns each `usemtl` material zone into a face group, so a model from
  another app keeps its skin, cloth and metal regions to mask, hide or split.
- **Mirror Copy**: **Tool > Parts > Mirror Copy** (X, Y or Z) makes a linked copy of the active Part standing as its
  mirror image. Sculpt either and both change; move or turn either and the other moves mirrored. **Apply** makes it
  real geometry. *Requested by a member*
- **Hide or show many Parts at once**: in the Parts list, drag down or up the eye column to show or hide every row you
  pass, or Alt+click an eye to show only that Part (click again to bring the others back). On touch or pen, rest on an
  eye for **Show only this / Show all**.
- **Pose all Parts never loses a pose**: Ctrl+Z right after **Apply Pose** or **Cancel Pose** brings the Pose Mesh
  back with every move, **Cancel Pose** asks first (**Keep posing** is the default), and Apply carries brush strokes
  too instead of doing nothing.
- **Smooth group borders**: one click in **Tool > Face Groups** (and **Tool > Reshape**) relaxes every face group
  border into a clean curve. Set **Strength** and **Iterations**; the border points slide along the surface, so the
  shape and size stay. The mask, hidden faces and mirror axes are respected, and it is one undo step.
- **Make Symmetric both ways**: beside the button in **Tool > Geometry > Symmetry**, pick **+ to -**, **- to +** or
  **Last stroke**, which keeps the side you sculpted last. The choice is kept for the session.
- **Sharp or smooth, point by point**: in **Tool > Tube**, select points and press **Sharp corner** (or Shift+K, or
  right-click a dot) to make them corners on a smooth curve. The tube is mitred there, a clean bend with no pinch or
  twist. Sharp points show as square dots; press again for smooth. Thanks tysoares on Discord. <!--open:tube.sharp-->
- **A View Figure that reads**: a calm head with a strong brow, a nose wedge, a jaw and ears sits in the corner under
  the compass by default, bigger and sharper, with a built-in **Anvil** too; a right click on it picks Head, Planar
  head, Skull, Anvil or Model, or hides it (**Draw > Camera > View Figure** brings it back). *Requested by a member*
- **Grow visible / Shrink visible**: with part of the mesh hidden, **Tool > Visibility > Grow visible** (**Ctrl+]**)
  shows one more ring of faces around what is shown and **Shrink visible** (**Ctrl+[**) hides the outermost ring, one
  ring a press, so you can walk the visible area out or in ring by ring; with symmetry on both sides follow. Thanks
  tysoares on Discord. <!--open:visibility.grow_ring-->
- **Parts**: adding, renaming and deleting a Part are now undo steps. **Delete...** is no longer final: undo brings
  the Part back with its mesh, its place in the list and its folder. An AI agent's batch that adds, renames or deletes
  Parts now rolls back whole when a step fails.
- **Masks show on a Part with a Boolean**: the Boolean preview draws the Part's mask on the result, in every shading
  mode.
- **Ctrl+drag a gizmo handle copies in every stroke mode**: it only worked with the Dots stroke; with Lasso, Rect,
  Circle or Polyline picked it drew a mask shape instead. It also works on a Tube Part now (the copy is a whole new
  Part, curve points included).
- **Face Group > By normals** now follows the surface instead of cutting it into patches. A smooth, curved body stays
  one group however far it bends; only a crease sharper than the angle starts a new group. A body with a flat top
  gives two groups: the flat top and the rest. *Requested by a member*
- **Hide after Dynamic topology**: hiding part of a Part you sculpted with Dynamic on no longer draws a mess of spiky
  shards.
- **Hide by shape takes what it touches**: the rectangle, lasso and circle in **Tool > Visibility** now take every
  face they touch, so a small rectangle on a big low-poly face hides or keeps it. **Faces: Centre inside** brings back
  the old rule.
- **Side panels keep their width**: drag a tray or the left shelf to the width you want and it stays, also after a
  restart. In the Left-handed layout the resize handles now follow the panel's side.
- **The gizmo moves with the object**: dragging a Move handle (or the centre) now carries the gizmo and its pivot
  along while you drag, and it stays at the new place afterwards. It used to wait at the old place until you let go.
- **Quad Remesh in one place**: its options are now only in **Tool > Remesh**, next to Voxel Remesh. **Tool >
  Geometry** keeps a small "Quad Remesh is in Remesh" row with an **Open Remesh** button.
- **Tendril** no longer folds a long pull into itself: with Dynamic off, a pull that stretches the surface now evens
  out the triangles along its trail as you drag, so the pull stays smooth and a second pull across it doesn't crease.

## Version 0.16.16

```features
date: 2026-12-18
tagline: A calmer first start, a how-to line, and steadier Smooth on dense models
title: A calmer first start
line: A new install opens straight on a clay sphere with a short line on how to sculpt, turn, zoom and undo.
action: guide:welcome.md
```

- **A line that says how to sculpt, turn, zoom, move and undo** along the bottom of the view on a new install, in the
  words of your input (mouse, Blender or Maya keys, fingers); it goes away once you have turned and zoomed.
- **A calmer first start**: a new install opens straight on a lit clay sphere with the Clay brush in hand, no welcome
  window in front. One small bar asks once whether you are new to sculpting or have sculpted before (the latter offers
  the Classic sculpting keys or Blender keys in one tap), and **New here? Your first sculpt (10 min)** sits beside the
  how-to line. **Help > Getting started** opens the welcome any time.
- **Send to Blender** keeps the place of every Part: Linked Duplicates arrive as Blender linked duplicates (one shared
  mesh, each with its own location, rotation and scale).
- **Eevee renders**: the Studio, Rim and Outdoor looks are no longer washed out; a mid-grey Part renders mid-grey and
  shadows show.
- **iPad: Save is on screen.** A labelled **Save** chip in the top bar shows whether the project has unsaved changes;
  its arrow (or a long press) has Save As.
- The strip along the top of the view says **History**, and hovering **Size** tells you what its mm means.
- **Orbiting a model with thin parts** (flaps, a visor, folds, a shell) no longer shows dark specks and lines while
  the view moves.
- **Remesh keeps what you hid**: a remesh (Voxel, Quad, Remesh after each stroke) no longer shows hidden faces again.
- **Smooth** no longer folds a narrow groove or slot on a very dense model into a knot or a zigzag.
- **Smooth** takes down a narrow fold or crease on a dense model, also where the surface there is made of much finer
  triangles than the rest.
- **Smooth** along the symmetry line is as strong as everywhere else, and **Smooth keeps volume** no longer sharpens a
  V-shaped groove.
- **Blender add-on 1.3.1**: SculptForge and Blender now say when the add-on is older than the one this SculptForge
  comes with (**File > Blender**, the add-on's panel and its preferences), with how to update it.
- **Parts list** stays put when you click a Part; **View > Show symmetry line** draws where Symmetry mirrors; **Quad
  Remesh** no longer leaves a gap along an unwelded seam and never hands back holes in a closed model.
- **Panels**: pulling a folded shelf, tray or the Library open with a drag brings it back at the size it had, as a
  click on its edge line does.
- **Brush shelf**: folding the left shelf with its edge line and opening it again keeps the brush tiles and the colour
  picker at their size.

## Version 0.16.15

```features
date: 2026-12-16
tagline: Silhouette view, a Morph Switch button, and smooth orbiting on big models
highlight: Silhouette view and saved camera angles
highlight: Morph Switch button
title: Silhouette view
line: View > Silhouette view opens a small window with your model as a flat dark outline, from the view you work in or a saved view.
action: guide:navigation.md#silhouette-view
```

- **Model pictures from the command line**: `sculptforge-cli` can now write a PNG of a model with `save_image`, with
  no window, display or GPU. Choose the view and size.
- **Brush along curve** has a **Spacing** slider: 2 lays the stamps edge to edge, so an alpha repeats along a curve as
  a pattern.
- **Morph panel**: a **Switch** button swaps the surface with the stored Morph Target, so you can keep the original as
  the surface, the detailed version as the target, and bring detail back with the Morph brush.
- **Silhouette view** (View > Silhouette view): a small window with the model as a flat dark outline, from the view
  you work in or from a saved view. **Saved views** can be renamed and updated (the ... button or a right-click), keys
  1-9 go to them, and there is a 3/4 view. The **Lens** shows degrees beside the mm, with a 24 mm preset.
- **Thin walls with Dynamic**: stroking a thin, low-detail surface at a high Detail no longer knots it.
- **Render with Eevee**: the Render window no longer lags, fits on screen, and now asks Blender for your vertex paint
  colors (Standard view transform).
- **Meshy 7.5 on fal.ai**: Generate 3D > fal.ai > Model lists Meshy 7.5, and Meshy models on fal now return the shape
  only.
- **Pose all Parts**: the Gizmo stays where you put it while you mask and sculpt on the Pose Mesh. New adjustable
  **Pose Mesh detail** above the button.
- **Orbiting a big model** no longer flickers: on a fast graphics card it stays in full detail while you turn the
  view, and where it does show its lighter view, the insides and undersides shade the same as at rest.
- **Smooth** works on a Part made with Extract and Voxel Remesh.

## Version 0.16.14

```features
date: 2026-12-14
tagline: Eevee renders from File > Render with, and a File menu that fits phones and tablets.
highlight: Eevee hero stills and turntables from File > Render with...
highlight: Generate 3D: paste a key, generate, done
highlight: File menu on phones and tablets: tabs, finger-sized rows, Save As asks for a name
highlight: Android: panels and menus stay above the navigation bar
highlight: A dense model keeps a finer shape while the view moves, instead of a few big flat facets (thanks rand_gogh on Discord)
title: Eevee renders
line: File > Render with... now offers Eevee (Blender): with Blender 3.6 or newer on your computer, one click renders a hero still or a turntable of your model in a Studio, Rim or Outdoor look.
action: guide:render-bridge.md
```

- **Generate 3D setup in three clicks**: paste a key and it is saved at once (**Key saved** with its last four
  characters), press **Generate 3D model**, then **Allow and generate** in one confirm that shows where the image goes
  and who pays (fal.ai bills your own key; see fal.ai's pricing page). Drop an image on the panel or the window to
  start; extra settings are folded under **Options**.
- **Eevee renders**: File > Render with... now offers **Eevee (Blender)** next to the other renderers. With Blender
  3.6 or newer on your computer, one click renders a **hero still** or a **turntable** of the model in one of three
  looks (**Studio**, **Rim**, **Outdoor**); the turntable plays here as a loop and its frames are kept in a folder.
  Blender runs without a window, only to render, and your sculpting view stays as it is.
- **Android**: panels and menus stay above the system's navigation bar, and a phone or tablet no longer shows the
  desktop "open in its own window" button or the "drop images on the window" hint.
- **File menu on phones and tablets**: the menu fits the screen with its sections as tabs, every row is finger-sized,
  Android's Back closes it, and **Save As** asks for a name and shows where the file goes. The brush row keeps
  readable names.

## Version 0.16.13

```features
date: 2026-12-12
tagline: On iPad in landscape, coming back to the app now fills the whole screen.
highlight: On iPad in landscape, the app fills the whole screen when you come back to it (the 0.16.12 fix missed this case)
title: iPad landscape, whole screen
line: On iPad held sideways, leaving the app and coming back still drew it in the upright shape in the top-left corner, with black on the right. The check that resizes the view never ran; now it does, and the app fills the screen.
action: guide:welcome.md
```

## Version 0.16.12

```features
date: 2026-12-12
tagline: On iPad, after you leave the app and come back, it fills the whole screen again.
highlight: On iPad, the app fills the whole screen again after you come back to it
title: Whole screen on iPad
line: On iPad held sideways, leaving the app and coming back could leave the picture at the upright shape in the top-left corner, with black on the right and the 3D view cut off at the bottom. Now it fits the whole screen again.
action: guide:welcome.md
```

- **iPad**: after you leave the app and come back, it fills the whole screen again; before, it could be drawn too
  narrow and cut off at the bottom, with black on the right.

## Version 0.16.11

```features
date: 2026-12-12
tagline: On iPad, typing in a text field keeps the keyboard up and nothing on screen moves.
highlight: Typing on iPad no longer makes the panels jump
title: Steady typing on iPad
line: On iPad, each letter typed in a search or a rename used to restart the on-screen keyboard and lay the panels out again. Now the keyboard stays up, nothing moves, and a floating window moves up just enough to stay in view. A pen tap on a text field brings the keyboard too.
action: guide:interface.md#the-library
```

- **Pickers close on a choice**: choosing an alpha or a stroke closes its menu, as the Brush and Material pickers
  already do.
- **Eyedropper**: press the model and drag, the colour shows live in the swatch and a loupe, and lifting your finger
  takes it.
- **Hide all panels**: <kbd>Shift</kbd>+<kbd>Tab</kbd> (or **View > Hide all panels**) hides every shelf, tray and
  edge grabber at once; the same key brings them back as they were. *Requested by a member*

## Version 0.16.10

```features
date: 2026-12-12
tagline: On tablets and phones, the Welcome window waits for the first-start screens, and its buttons work with a tap.
highlight: The Welcome window's buttons work with a tap on tablets and phones
title: Welcome, with a tap
line: On a tablet or a phone, the Welcome window used to open under the first-start screens, so its X, Close and Membership buttons did nothing. Now it waits for them and sits between the bars, and every button works with a tap.
action: guide:welcome.md
```

## Version 0.16.9

```features
date: 2026-12-11
tagline: With the Library open on a phone, the side shelf and the rail start below it.
highlight: The open Library no longer covers the side shelf and rail on phones
highlight: Curves and tubes: turn the view while placing points, select and thicken several points
title: Library clear on phones
line: On a phone, the open Library used to cover the tops of the left shelf and the right rail. Now they start below it, held upright or sideways, so every tool stays in reach while you browse.
action: guide:interface.md#the-library
```

- **Curves and tubes, smoother to draw and edit.** Placing points no longer locks the view: drag to turn it, click to
  place a point. Select all, Grow, Shrink and a Ctrl+Shift loop pick a curve's points; Thickness scales the selected
  points' radii (or all of them) at once; Keep on surface holds a curve's points on the model while you move them; a
  Curve shows the tube it will make while you move its points; and Repeat along curve has buttons to jump between the
  curve, the source Part and the result.
- **Library on phones**: the open Library no longer covers the tops of the side shelf and the rail.
- **Brush picker on a tablet held upright**: the "Sort: A-Z" button in the picker's header is whole again (it was cut
  to "S"); the hint beside it gives way instead.
- **Phone first start**: the one-time "Tap to show the tools" hint no longer covers the view's name under the corner
  axes.

## Version 0.16.8

```features
date: 2026-12-11
tagline: Every shelf, tray and the Library keeps a thin line on its edge toward the model.
highlight: One edge for every panel: click it to open or close, drag it to resize
highlight: Click an edge to open or close a panel, drag it to resize
title: One edge for every panel
line: Each shelf, tray and the Library now has the same thin line on its edge toward the model, open or folded, with no boxes on top. Click or tap it to open or close the panel, drag it to resize; a shelf and a tray on one side share the edge. The menu size now follows your screen by itself.
action: guide:interface.md#the-shelves
```

- **One edge for every panel**: each shelf, tray and the Library keeps a thin line on its edge toward the model. Click
  it to open or close the panel, drag it to resize; a shelf and a tray on one side share the edge (solid half for the
  shelf, dotted half for the tray). The size of the menus now follows your screen by itself.

## Version 0.16.7

```features
date: 2026-12-11
tagline: One dab smooths the same distance at a hundred thousand or ten million triangles.
highlight: Smooth is as strong on a dense mesh as on a light one
title: Smooth that keeps up
line: Smooth used to do less and less as a mesh got denser, so Intensity 100 barely moved a sculpt of several million triangles. Now one dab smooths about the same distance on a dense mesh as on a light one, and meshes it already smoothed well are unchanged.
action: guide:sculpting.md#smooths-own-intensity
```

- **Insert on the model** can mask the original and leave the new piece free, and **Append** can put the Gizmo's pivot
  on the inserted piece. *Requested by a member*

## Version 0.16.6

```features
date: 2026-12-11
tagline: Fold every panel away and keep only a slim grabber on the window edge.
highlight: Folded panels leave a thin edge grabber, so the model gets all the room
title: A thin edge grabber
line: A folded shelf or Tool panel now keeps only a slim accent grabber on the window edge, with dots and a small arrow, instead of the wide Show buttons. It widens a little under the pointer and its tooltip says what it brings back; click it, or pull it toward the model, to open the panel.
action: guide:interface.md#fullscreen-hiding-panels-and-the-camera-notch
```

## Version 0.16.5

```features
date: 2026-12-10
tagline: Every shelf folds away with one tap, and the menus take the size that suits your screen.
highlight: Fold any menu away, and make the menus smaller or larger
highlight: Dissolve, Merge and Collapse in Polygon mode
highlight: Smaller brush tiles, more room for the model
title: Fold the menus away
line: Every shelf now has a small tab on its edge: one tap folds it, and a bright pill on the edge of the model brings it back. Menu size (the Aa chip, or Preferences > Interface) makes the shelves, tiles and text Compact, Normal or Large.
action: guide:interface.md#fullscreen-hiding-panels-and-the-camera-notch
```

- Repo tooling only.
- **Polygon mode: Dissolve, Merge and Collapse, and a gizmo that follows the surface**: **Dissolve** removes selected
  edges and whole edge loops and keeps the surface, **Merge** and **Collapse** weld points, edges or faces to one
  point, and Move, Scale and Rotate now work along the selection's average normal (**World** switches it off).
- **Quad Remesh**: **Target Quads** now goes down to 16 (it stopped at 100), for very simple blockout meshes. A box
  takes 16 quads, a ball about 18; a head or creature blockout needs 60 to 130 for a clean layout, so a lower number
  is raised until it holds and the status line says so. The **50%** button and scripts (`qremesh`) take the same
  floor.
- **Menu size**: **Preferences > Interface > Menu size** (and the **Aa** chip beside the left edge of the model, or
  typing "menu size" in the search) makes the shelves, tiles, text and spacing of the menus smaller or larger
  together: Compact 85 %, Normal 100 %, Large 120 % or anything from 70 to 130 % (a phone up to 110 %), with Reset to
  go back.
- **Fold the menus away, and see how**: every shelf now has a small tab on its edge, always visible: one tap folds the
  shelf, and the bright pill that takes its place on the edge of the model brings it back. A new install on a phone
  starts with the side shelves folded (and, held sideways, the brush row and tool strip too), so the model gets nearly
  the whole screen, and a one-time bubble says what the pill does.
- **Drag the menus to the size you want**: the grip of a tray, a bottom sheet or the left shelf lets go on Compact or
  Full (dashed lines show where) and folds the menu if you pull it narrower than Compact; the choice is kept on this
  device.
- **Menus ease, and open with a swipe**: shelves and trays now ease open and shut instead of jumping (not with Reduce
  motion on), and on a touch screen a finger sliding in from the very edge of the window opens the side shelf folded
  there; on a phone the first stroke says so once.
- **Smaller brush tiles**: the brush, stroke, alpha and material pickers use smaller tiles (56 px, 48 on a small
  phone, 64 before), so more fit on screen and a phone's six columns fit its width.
- **More room for the model on a tablet or phone**: a new install on an Android tablet or phone starts with the right
  tray folded away; a handle with an arrow on its edge opens and folds it with one tap (the choice is kept), and
  asking for one of its palettes (for example **Tool** in the menu bar) opens it. On a tablet held sideways the model
  gets about 74 % of the screen instead of 60 %.

## Version 0.16.4

```features
date: 2026-12-09
tagline: Move with symmetry stays responsive again, even with a big brush.
highlight: Move with symmetry no longer freezes with Front faces only and a big brush
highlight: Duplicate several Parts, whole folders, or a piece with the Gizmo (requested by a member)
title: Move no longer freezes
line: Move with X symmetry, Front faces only and a big brush could freeze SculptForge and fill the memory near the edge of the model. It now stays responsive. Thanks to a member on Discord for the report.
action: guide:sculpting.md#auto-masking
```

- **Duplicate Parts, folders and pieces**: **Duplicate** (Ctrl+Shift+D) copies every Part you Ctrl+click in the Parts
  list at once, and a folder's right-click menu has **Duplicate folder** (its Parts in a new folder, same order). With
  the Gizmo, Ctrl+drag a handle copies the unmasked part inside the same Part, in a new face group; the original stays
  where it was, masked. Pressing **Ctrl+W** again gives the new face group another colour. *Requested by a member*

## Version 0.16.3

```features
date: 2026-12-09
tagline: Still Render, and a calm Welcome back after a crash.
highlight: Still Render
highlight: A calm Welcome back after a crash
highlight: Apply Displacement Map
highlight: A fresh Quick tour
highlight: Insert shapes in the brush picker
highlight: Insert and kitbash sets in the brush picker
highlight: Still Render: clean edges, soft environment shadows and depth of field
highlight: Displacement maps up to 16K and 32K
title: Still Render
line: Render > Materials > Still Render builds a finished picture from many frames of the view: clean edges and smooth light, saved as PNG or EXR.
action: guide:pbr-painting.md#still-render
```

- Repo tooling only.
- **Insert is where you look for it.** Press **B** and the brush picker has an **Insert** group: every shape, **Insert
  set...** and the built-in kitbash sets as tiles. Pick one, then drag on the model. Type `kitbash` in the picker (or
  `insert` in the Brush palette's filter) to find them. Three new built-in sets join Creature bones: **Eyes**, **Ears
  and fins** and **Hard-surface bits**.
- **Quick tour** (**Help > Quick tour**): twelve stops now. Benches and the right-click Quick Menu join the first,
  Voxel and Quad Remesh share one, and new stops show how to build with Parts (Booleans, Arrays, Mannequins), pose and
  reshape, and render and share. On a phone held sideways the slide scrolls instead of running off the screen.
- **Still Render** (**Render > Materials**, under Save Render, and in the Render Bench): build a finished still from
  many frames of the view. Edges come out clean, shadows are soft and follow the light of the environment you picked,
  and depth of field is one switch. Press **Render Still**, watch the picture clear up, **Stop** when it looks right,
  then **Save PNG** or **Save EXR**. **Turntable...** renders a ring of stills into a folder. Nothing runs until you
  press it, so the view stays as fast as before.
- **Displacement maps**: **Tool > Reshape > Apply Displacement Map...** moves a Part along its normals by a height map
  read through its UVs (PNG, EXR or TIFF, up to 16K or 32K a side, UDIM sets too), and brush alphas can now be big
  images.
- Repo tooling only.
- **First-start pop-ups**: the welcome, the "Tuned for your machine" card, the quick tour offer, the language note and
  the tips now appear one at a time, in one place along the bottom of the 3D view and inside the safe area, bigger and
  finger sized on iPad and phones. On an iPad or tablet held upright the membership, What's New and appeal cards are a
  sheet you can read.
- **Surface distance** (Sculpt > Brush) no longer pinches the lip you pull: the pull eases down over the wall behind
  the rim, not within the few edges of the rim itself. *Requested by a member*
- Repeat along curve now follows Symmetry X: the mirror curve gets the same copies, mirrored. Turn and Twist along say
  exactly which way they turn and what they count.

## Version 0.16.2

```features
date: 2026-12-08
tagline: 16K textures, and portrait on the iPad and upright phones.
highlight: 16K textures
highlight: Portrait on the iPad and upright phones
highlight: Insert preview follows the pointer
highlight: Surface distance keeps to the lip you grab
highlight: Finger-sized close buttons on tablets and phones
highlight: The iPad in portrait
title: 16K textures
line: Paint, bake and export textures up to 16384 x 16384 where your graphics card and memory carry them. 2K stays the default, and a computer that can't carry 16K says what it would need.
action: guide:texture-painting.md#16k-textures
```

- **Insert preview**: choosing a shape under Append > Insert on the model now shows a ghost of it following the
  pointer over the model, sized and turned by your drag, before you let go. *Requested by a member*
- **Portrait on the iPad, and on upright phones and tablets**: the iPad turns to portrait as well as landscape (all
  four ways up), and on any upright screen a tray opens as a sheet along the bottom with the 3D view keeping more than
  half of the height.
- **Rising Star**: SourceForge named SculptForge a Rising Star project; **Help > About SculptForge** shows its badge,
  and a click opens the project's page there.
- **16K textures**: paint, bake and export textures up to 16384 x 16384 where your graphics card and memory carry them
  (Tool > Texture Image > size, and the Bake size). 2K stays the default; a computer that can't carry 16K says what it
  would need.
- **Phone-sized cards**: on a phone the membership card, What's New, the launch card and the small cards at the bottom
  fit the screen, scroll with a finger and keep their buttons (Become a member, Not now, Maybe later, Close) in reach.
  Their X is bigger on touch screens.
- **The welcome window on a phone** is a real phone layout: full width, text at the normal touch size instead of a
  third of it, rows that wrap, finger-sized buttons, a body that scrolls with a finger and Support SculptForge and
  Close always in view.
- **Surface distance** (Sculpt > Brush) keeps to the lip you grab: the wall behind a lip, the inside of a fold and the
  other lip where two touch stay put with Move and Elastic Grab, and Move's grabbed point follows the pen in full.
  *Requested by a member*
- **Close buttons on tablets and phones** are finger sized: the X and the Close, Got it, Not now and Later buttons on
  the welcome window, What's New, the membership cards, the first-run notes and the update banner each take a 44 px
  tap, however small they are drawn.

## Version 0.16.1

```features
date: 2026-12-07
tagline: Restart to update works again, and symmetry follows a posed character.
highlight: Restart to update works again on Linux and macOS
highlight: Symmetry follows a posed character
highlight: Gizmo arrows outside the rings, as an option
highlight: Loaded alpha images stay in the picker
highlight: Timelapse frames the whole model
highlight: Symmetry follows a posed character (requested by a member)
title: Symmetry follows a posed character
line: On a posed rigged Part, a mirrored stroke lands where the other side is in the bind pose: raise one arm, sculpt the other, and the strokes mirror onto the raised arm.
action: guide:parts.md#pose-with-a-skeleton
```

- **Arrows outside** (Gizmo panel, in All mode): puts the move arrows' heads outside the rings, at the end of each
  axis. Off by default. *Requested by a member*
- **Symmetry follows the bind pose**: on a posed rigged Part, a mirrored stroke lands where the other side is in the
  bind pose, not across the world plane. Raise one arm, sculpt the other and the strokes mirror onto the raised arm. A
  **Symmetry follows bind pose** checkbox sits under **Pose joints** (on by default; off gives the old world-plane
  mirror). Requested by Hameron. *Requested by a member*
- **SpaceMouse**: when a 3Dconnexion driver keeps the cap's input to itself, Preferences now says so plainly, with the
  one thing to do.
- **A rigged Part keeps its skeleton through Subdivide and the subdivision levels**: Subdivide, Add Level, Lower Level
  and Higher Level carry the skin weights to the new points, so you can pose at any level.

## Version 0.16.0

```features
date: 2026-12-07
tagline: Pose rigged USD characters by their joints, with Benches for each stage of your work and ArtCraft models in and out.
highlight: Pose rigged USD characters by their joints
highlight: Benches: one click per stage of your work
highlight: Open ArtCraft models and send GLBs back
highlight: Polyline Mask and a tap-to-pick Eyedropper
highlight: Drag Parts to reorder
highlight: Benches: one click per stage of your work (requested by a member)
highlight: Pose rigged USD characters by their joints (requested by a member)
highlight: Grab one lip without the other (Surface distance)
title: Pose with a skeleton
line: A rigged USD model opens with its skeleton: tick Pose joints under the Parts list, click a joint and turn it with the gizmo's rings, and its branch follows the skin weights.
action: guide:parts.md#pose-with-a-skeleton
```

- **Android is coming to Google Play** for members (7-day free trial, then $5 a month or $48 a year). There is no
  `.apk` to download any more; Windows, macOS and Linux stay free for everyone.
- **Work with ArtCraft**: **File > ArtCraft > Open from ArtCraft...** lists the models ArtCraft saved in a folder you
  choose and opens the one you pick, then a **Clean up** step fixes mesh problems, remeshes to an even surface,
  centres it, scales it to a new sphere's size and drops it to the floor. **Send to ArtCraft...** writes your Parts as
  a GLB to a folder you choose, ready to drop into ArtCraft. Files only: no connection, and nothing is read until you
  choose a folder.
- **Benches**: tabs under the menu bar switch the trays and shelves to a stage of your work (Sculpt, Paint, Pose,
  Topology, Render or your own) with one click or **Ctrl+1** to **Ctrl+5**. Every tool stays in the menus and search.
  Turn them on in **View > Bench tabs**. *Requested by a member*
- **Eyedropper** button under **Fill** (left shelf and the **Paint** menu): press it, then tap or click the model to
  take the colour there. Works with touch and pen, and your brush stays as it was.
- **Drag Parts to reorder**: drag a Part's row between two others in the Parts list; a line shows where it lands.
- **Pose with a skeleton**: a rigged USD model opens with its skeleton. Tick **Pose joints** under the Parts list,
  click a joint and turn it with the gizmo's rings: its branch follows the skin weights, X symmetry turns the other
  side by joint name, and **Reset pose**, **Rest pose**, **Save pose...**, **Load pose...** and **Apply as Part**
  finish the job. Requested by Hameron. *Requested by a member*
- **Elastic Grab** now ends at the brush circle, and **Surface distance** (Sculpt > Brush) measures Move and Elastic
  Grab on one mesh along the surface, so the other lip stays when you grab one.
- **Polyline Mask** (Tool > Masking): Ctrl+click points and close the polygon to mask inside it, like Cut Polyline;
  Backspace takes back the last point. *Requested by a member*

## Version 0.15.9

```features
date: 2026-12-06
tagline: Forge Notes for client markup in any browser, Gizmo handles in the side views and safer USD import.
highlight: Forge Notes: client markup with no server and no account
highlight: Gizmo handles on every axis in the Front, Side and Top views
highlight: UV seams survive Make Symmetric and Mirror
highlight: Damaged USD files are rejected safely
title: Forge Notes
line: File > Export Forge Notes... writes one page your client opens in any browser to draw, pin comments and save views on your model; File > Import Forge Notes... shows their notes on your sculpt.
action: guide:forge-notes.md#send-it
```

- **Forge Notes**: **File > Export Forge Notes...** writes one page your client opens in any browser, offline, with
  nothing to install and no account. They draw on the model, add arrows, circles, text and pins with comment threads,
  save views and wipe between versions; **File > Import Forge Notes...** shows their notes on your model and **Play
  notes** flies from one to the next. Your mesh is never changed.
- **Gizmo**: in the Front, Side and Top views every axis has a handle (All, Move and Scale). The axis pointing at you
  gets its arrow and scale ball on a diagonal, and a ring seen edge-on has a dot at each end of its line to drag.

## Version 0.15.8

```features
date: 2026-12-06
tagline: SculptForge on Google Play for members, hard-surface panels from a face group or a mask, cut with a tube, plus fixes asked for by the community.
highlight: SculptForge on Google Play for members (7-day free trial)
highlight: Cut a Part with a tube drawn on its surface
highlight: glTF and GLB models open with their colour
highlight: Booleans keep their quads again
highlight: Hard-surface panels from a face group or a mask
title: Hard-surface panels
line: Tool > Parts > Extract > Make panel turns a face group, the masked area or the strip along the mask's edge into a panel Part.
action: guide:parts.md#panel-strips
```

- **Cut with tube**: draw a tube along a surface, click Cut with tube, and the Part is shown carved by it. Drag the
  tube's points, thicken it or change its shape and the groove or channel follows; Make Boolean Mesh keeps the result.
  *Requested by a member*
- **Panel strips**: **Make panel** under **Tool > Parts > Extract** turns a face group, the masked area or the strip
  along the mask's edge into a thick inset panel: cut along its border with a **Gap**, pushed out or in by **Depth**,
  the visible edge bevelled (**Bevel**, **Segments**), its outline evened out (**Edge Smooth**). The Part shows the
  panel live while you drag a slider, even on a million-triangle sculpt; **As new Part** makes it a closed solid of
  its own. One undo step.
- **glTF and GLB** models now open with their colour: the base colour image and colour factor of the material are
  read, so a textured model no longer loads grey.

## Version 0.15.7

```features
date: 2026-12-05
tagline: Brush along any curve, ready-made Boolean cutters and posable mannequins, plus more asked for by the community.
highlight: Any brush along an editable curve
highlight: Ready-made cutters for Booleans
highlight: Posable mannequins to start a figure from
highlight: Bridge two curves into a live strip
highlight: Chains and stitches that follow the curve
highlight: Right-click any slider: Reset to default
highlight: Sculpt under your cuts
highlight: A better fit on big Android tablets
title: Posable mannequins
line: Library > Tool > Mannequins (or F3) inserts a ready-made body, hand, head, animal or bird; Pose mode turns a joint, X symmetry mirrors it, and Make Mesh turns it into a sculpt.
action: guide:mannequins.md#add-a-mannequin
title: Brush along a curve
line: Tool > Tube > Brush along curve sculpts with any brush along a curve you draw on the model, and follows the curve as you edit it.
action: guide:tube.md#brush-along-curve-sculpt-along-a-line
```

- **Android**: the app's native libraries now run on phones and tablets that use 16 KB memory pages (Android 15 and
  newer on recent hardware).
- **Lessons and a page for artists switching over**: **Help > User Guide** now has a lesson series (view, brush and
  symmetry; block out, then remesh) and **Coming from another sculpting app**, which sets up the Classic sculpting
  keys and says where each everyday task lives.
- **AI tools stay connected**: in Live mode, an AI tool whose link drops comes back on its next step without asking
  you again (within 10 minutes, once), and the **Allow this AI step?** dialog offers **Allow for this session** for
  sculpt and edit steps, listed in the AI connected badge with **Revoke**. *Requested by a member*
- **Sculpt the base of a heavy Boolean scene and keep the cuts in view**: on scenes too heavy for the Boolean preview
  to follow every stroke, sculpting the base now moves the result you see, cuts and all, instead of switching back to
  the bare Parts, and the new result comes in without a pause when you let go.
- **Cutter presets**: **Add cutter...** in the **Boolean** row (**Tool > Parts**) holds a rounded slot, a countersunk
  hole, a chamfered pocket, a cylinder bore and a panel groove. Click or drag on the model and the cutter stands on
  the surface, set to Subtract, sized with a readout in your unit. **Save active Part as cutter...** keeps your own
  shapes in the Library.
- **Bridge curves**: join two curves with a strip of quads (**Tool > Tube > Bridge to another curve**), as an open
  sheet or a closed solid with a thickness. The strip is a new Part that follows both curves while you move, add or
  resize their points; **Follow surface** lays it over a model for curves drawn on it.
- **Brush along curve** (Tool > Tube): sculpt with any brush along a curve drawn on the model, a crease down a seam or
  an inflate along a vein; move the curve's points and press again, and the stroke follows the new line.
- **Brush along curve** follows the curve as you edit it: drag a dot of the curve and let go, and its stroke is made
  again along the new line (one undo step with the move). **Hide curve after apply** keeps the curve from covering its
  stroke up close.
- **Repeat along curve** now follows the curve: drag a point and the chain, stitches or rivets move with it. Copies
  can taper, follow the curve's thickness, twist along it and stand on the surface under it.
- **Mannequins**: ready-made posable figures in **Library > Tool > Mannequins** (or <kbd>F3</kbd> *mannequin*): three
  adult bodies, a hand, a head, a four-legged animal and a bird. **Pose** mode turns a joint with everything growing
  from it, starter poses (A-pose, T-pose, Standing, Sitting, Walking) and your own saved poses apply in one click, and
  **Make Mesh** turns the posed figure into a Part to sculpt.
- **Reset to default**: right-click any slider or drag number and choose **Reset to default** to put it back to its
  standard value (Size, Intensity, Falloff, the preferences and most panel settings). *Requested by a member*
- **Mask the inserted piece**: **Append > Insert on the model > Mask the inserted piece** masks what you insert (and
  its mirrored copy), so you can sculpt around it without touching it. *Requested by a member*
- **Visible surface only for mask shapes**: **Tool > Masking** has **Visible surface only** for Lasso, Rectangle and
  Circle Mask. Kept between sessions; the cursor's tag says whether it is on. *Requested by a member*
- **Export button**: the Tool panel has **Export** beside Open, Save and Import, with the export formats in a list.
  *Requested by a member*
- **Undo for leaving a tray**: taking a palette out of its tray shows a note with **Undo** that puts it back where it
  was. *Requested by a member*
- **Android tablets**: the interface now fits a big tablet's screen (a 12-inch 2560 x 1600 tablet in landscape shows
  both trays and every panel), and the interface size is one tap away: **Interface size** on the welcome, **Interface
  size...** in the **Edit** section of the **Edit** menu, or **Edit > Preferences > Interface > UI scale**.
- **Phone scans need no ffmpeg**: the phone cuts your scan video into photos before sending, so training a splat from
  a phone-link video works without installing anything on the computer.
- **Videos for splats say how to get ffmpeg**: when ffmpeg is missing, a window gives the exact install command for
  your computer with a Copy button, Check again (no restart) and a way to use a folder of photos instead.

## Version 0.15.6

```features
date: 2026-12-05
tagline: Booleans with soft blends that keep up on heavy scenes, one window at a time, plus more fixes asked for by the community.
highlight: Soft blends on Booleans
highlight: Booleans that keep up with many cutters
highlight: One window, no second Restore Autosave
highlight: Fill Holes finds the holes in torn shells
highlight: Clean Booleans on touching shapes
highlight: Touch screen with a pen: fingers navigate, the pen sculpts
title: Soft blends on Booleans
line: The Blend slider under Tool > Parts > Boolean rounds the seam where Parts meet, live in the preview.
action: guide:parts.md#blend-a-soft-seam
```

- **Booleans follow you on heavy scenes**: the Boolean preview keeps up with a moved cutter or a stroke on much
  heavier scenes, many cutters cost little more than one, and on scenes too heavy to follow every move the last result
  stays while the cutter you drag is drawn over it, so the view never stalls.
- **Boolean blend**: the **Blend** slider under **Tool > Parts > Boolean** rounds the seam where a Part meets the
  Parts above it with a soft fillet of that radius; Add fills the crease, Subtract and Intersect round the rim. Live
  in the preview, applied by Make Boolean Mesh, saved with the Part.
- **Fingers navigate, pen sculpts**: on a touch screen with a pen, one finger turns the view, two fingers pan, pinch
  and twist it, a two-finger tap undoes, and the pen sculpts. It starts on once a pen has been used on the computer;
  **Edit > Preferences > Input > Fingers navigate, pen sculpts** turns it on or off.
- **Booleans on touching shapes**: a Boolean no longer leaves zero-area triangles where a cutter ends exactly on a
  ring of vertices, or a peak touches the surface at its vertices.
- **Fixes from a member's report**: starting SculptForge again brings the open window to the front instead of opening
  a second copy with a Restore Autosave question; **Tool > Texture Image > Ignore vertex colour** stops the vertex
  paint from darkening a texture baked from it; Auto UV works on small meshes and dense scans that used to give "no
  charts".

## Version 0.15.5

```features
date: 2026-12-04
tagline: A two-way 3ds Max bridge, smooth Voxel Remesh on torn scans, a clean Quad Remesh symmetry seam, plus more fixes asked for by the community.
highlight: A two-way 3ds Max bridge (requested by a member)
highlight: Voxel Remesh is smooth on scans with flipped faces
highlight: Quad Remesh with symmetry keeps a clean seam (thanks @SonicBlue555)
highlight: Mask with View falloff and Back faces skips covered surface
highlight: Brush Lab never overwrites your brush
highlight: A two-way 3ds Max bridge (requested by a member) (requested by a member)
title: 3ds Max bridge
line: File > 3ds Max sends your sculpt back into the same 3ds Max objects; transform, material and modifiers stay.
action: guide:max.md
```

- **3ds Max bridge**: sculpt your 3ds Max meshes in SculptForge and send them back into the same objects. Choose
  **File > 3ds Max > Exchange folder...** (and the same folder in the SculptForge script in 3ds Max), send from Max,
  sculpt, then **File > 3ds Max > Send to 3ds Max**. Requested by a member. *Requested by a member*
- **Brush Lab never overwrites your brush**: a refine that comes back under the same name is saved as "NAME
  (refined)", and a new brush with a taken name gets a number. *Requested by a member*
- **Mask brush with View falloff**: with **Back faces** ticked, a mask stroke no longer reaches the surface the model
  covers (the chest under the chin from the top view). **Ctrl**+drag on the background says it zooms while nothing is
  masked.
- **Polygon mode**: the symmetry toggles (X, Y, Z, R, Local) are greyed out while Polygon mode is on, and their
  tooltip says why: polygon operations and moves with the gizmo don't mirror yet.

## Version 0.15.4

```features
date: 2026-12-03
tagline: Holes close on scans, Voxel Remesh seals torn models, plus more fixes asked for by the community.
highlight: Holes > Fix closes far more holes on scans and generated models
highlight: Voxel Remesh seals torn and scanned models
highlight: Mask shapes follow Back faces, View angle and Visible surface only (requested by a member)
highlight: Brush Lab Scrape and Fill recipes follow Invert
highlight: TRELLIS.2 asks for a Hugging Face PRO token instead of switching models
title: Holes close on scans
line: Tool > Geometry > Find Problems > Holes > Fix loosens extra triangles standing on an edge first, so many more holes close on scanned and generated models.
action: guide:geometry.md#find-problems
```

- **Find Problems > Holes > Fix** also handles holes beside extra triangles standing on an edge (scans and generated models): it loosens those triangles first (nothing is deleted), so many more holes close, and the status says which holes stay open and why. Reported by Fenix.
- **Voxel Remesh of a torn or scanned model**: a Part with many cracks and loose flaps now comes out whole at every Resolution, not as a lumpy core. Reported by Fenix.
- **Mask shapes follow Back faces, View angle and Visible surface only**: a <kbd>Ctrl</kbd>-drag rectangle, Lasso Mask or Circle Mask no longer masks through the model when you ticked them. Requested by a member.
- **Brush Lab recipes with a Scrape or Fill plane follow Invert** (Alt, or the pen's eraser end): an inverted Scrape fills the low spots, an inverted Fill scrapes the high ones. Reported by Fenix.
- **Gizmo, All mode**: rest the pointer on the end of a ring seen edge-on and the status bar says to use **Rotate** (R) or turn the view a little. Reported by Fenix.
- **Generate 3D with TRELLIS.2**: works with the Space's new interface; without a Hugging Face PRO token it stops and asks you to pick another model, instead of running Hunyuan3D 2.1 on its own.

## Version 0.15.3

```features
date: 2026-12-02
tagline: Per-brush auto-masking, Freeze Levels, a Noise window, USD files that stay in step and Multires in Blender, plus many fixes asked for by the community.
highlight: Per-brush auto-masking
highlight: Freeze Levels: remesh the base cage and keep the sculpted detail
highlight: Noise window: procedural or alpha noise with a curve and live preview
highlight: Watch a USD file
highlight: Divide levels become a Multires modifier in Blender and back
highlight: Frozen views to compare angles
highlight: Watch a USD file (requested by a member)
title: Auto-masking
line: Sculpt > Brush > Auto-masking keeps each brush to the surface you want, without painting a mask: back faces, cavities, a face group, the connected surface or the view angle.
action: guide:sculpting.md#auto-masking
title: Freeze Levels
line: Tool > Geometry > Freeze Levels lets you remesh or edit the base of a Part with levels; Unfreeze Levels puts the sculpted detail back.
action: guide:subdivision-levels.md#freeze-levels-change-the-base-keep-the-detail
title: Noise window
line: Tool > Reshape > Noise > Make Noise adds Bumps, Ridges, Cells or a tiled alpha over the Part, with a curve and a live preview until Apply.
action: guide:sculpting.md#noise
```

- **Auto-masking** (**Sculpt > Brush > Auto-masking**): keeps each brush to the surface you want, without painting a mask: back faces, cavities (or ridges), the face group where the stroke begins, the connected surface, or the view angle, each with its own strength and curve. Every brush keeps its own. Requested by foirgairwolf; the Mask brush takes them too, reported by a member.
- **Freeze Levels**: change the base of a Part with subdivision levels (remesh it, edit its polygons) and **Unfreeze Levels** puts the sculpted detail back on new levels (**Tool > Geometry**, Levels).
- **Noise** (**Tool > Reshape > Noise > Make Noise**): Bumps, Ridges, Cells or a tiled alpha over the whole Part, with a curve, a live preview that changes nothing until **Apply**, **Mask** and **Unmask by noise**, and presets you can save in the Library. Works on micro levels too.
- **Watch a USD file** (**File > Watch USD file...**): opens a USD file as Parts and reloads them each time the file is saved again, so a scene from another program stays in step while you sculpt. A Part you changed here asks first.
- **Divide levels in Blender**: send a Part with Divide levels to Blender and it arrives with a **Multires** modifier of the same number of levels; a Multires modifier's levels come back as Divide levels.
- **Frozen views** (**View > Frozen views > Stamp view**): freeze the current view as a picture at the edge of the canvas, turn the model and stamp again to compare angles side by side.
- **Cut > Split** (**Tool > Cut**): draw a line or a shape and the faces it crosses are cut along it; what lies inside becomes a new Face group. Nothing is removed.
- **Symmetry in the Quick Menu**: X, Y, Z and R under the X-Ray controls. Requested by Fenix.
- **Forge Spheres**: a **Child size** slider sets how big a new sphere is, and **Drag places child** shows faint in-between spheres along the link as you place it.
- **Frame (F)** fits only what you can see: hidden Parts, Solo, Isolate and hidden areas no longer count, and the model fills the view with a smaller border.
- **Holes close on imported scenes**: **Find Problems > Holes > Fix** now closes the small gaps an imported mesh has and says how many could not be closed and why.
- **Quad Remesh with symmetry no longer tears** on the quad sphere or the starter heads, and **a whole slit seam** comes through from end to end (Blender add-on 1.2.1). Reported by @maxyui77.
- **Voxel Remesh with Keep Masked** after Dynamic strokes next to the mask no longer leaves spiky fans along the seam.
- **Selection Sets after a remesh**: Decimate, Remesh, Dynamic strokes and removed levels clear the sets they leave behind (with a note; Undo brings them back), so projects no longer keep sets sized for an old mesh.
- **Dynamic topology** takes a knot of small triangles apart a little more readily.
- **Voxel Remesh** with **Keep Masked** after Dynamic strokes next to the mask no longer leaves spiky fans along the
  seam, so redrawing the mask isn't needed.
- **Quad Remesh keeps a whole slit seam**: a seam that ends inside a UV island now comes through from end to end, with
  no stray edges, in the remeshed Part and in Blender (add-on 1.2.1).
- The **Quick Menu** has the symmetry switches **X**, **Y**, **Z** and **R** under the X-Ray controls. *Requested by a
  member*

## Version 0.15.2

```features
date: 2026-12-01
tagline: New scenes start with the classic sphere again.
highlight: New scenes start with the classic sphere again (Quad Sphere under Parts > Append)
title: The classic sphere is back
line: New scenes start with the classic sphere again; the Quad Sphere is under Parts > Append.
action: guide:parts.md
```

- **New scenes start with the classic sphere again; the Quad Sphere is under Parts > Append.** Quad Remesh with X symmetry on 0.15.1's quad start sphere left poles and stretched quads along the mirror seam. Reported by Fenix.

## Version 0.15.1

```features
date: 2026-12-01
tagline: Arrays, a Morph panel, fly navigation, Tube grooves and your own interface colours, plus many fixes asked for by the community.
highlight: Arrays: live rings, rows, grids and spirals of a Part
highlight: Morph panel: store a shape, blend back to it
highlight: Fly through the scene with W A S D
highlight: Carve grooves with the Tube tool
highlight: Custom interface colours
highlight: Fold guides: steer where cloth folds (requested by a member)
highlight: Hide and show each shelf on its own
highlight: Stored masks: keep, merge and reorder
highlight: Tube: star profile and rounded square corners
highlight: Pick the View Figure: head, skull or your own model
title: Arrays
line: Tool > Parts > Array shows the active Part as live copies in a ring, a row, a grid or a spiral. Sculpt the Part and every copy changes.
action: guide:linked-duplicates.md#arrays
title: Morph panel
line: Tool > Morph stores a Part's shape. The Morph slider blends back to it, per axis, and Project Morph snaps onto it.
action: guide:selection-sets.md#the-morph-panel
title: Fly through the scene
line: Tap Ctrl+Shift+F, then W A S D move, Q and E go down and up, and the mouse looks around. Esc or a click lands.
action: guide:navigation.md#fly-through-the-scene
```

- **Arrays**: **Tool > Parts > Array** shows the active Part as live copies in a ring, a row, a grid or a spiral. Sculpt the Part and every copy changes; **Apply** makes them linked Parts, **Merge** one mesh.
- **Morph panel** (**Tool > Morph**): store a Part's shape, then blend back to it with the Morph slider, per axis with Width, Height and Distance, or snap onto it with **Project Morph**.
- **Fly through the scene**: tap <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> (rebind it in **Edit > Preferences > Navigation**), then W A S D move, Q / E go down and up, the mouse looks around, the wheel sets the speed and Shift is faster. Esc or a click lands.
- **Tube > Result > Subtract**: draw a tube that carves into the active Part, a groove as deep as the tube is wide, with a live preview.
- **Star tubes and rounded squares**: **Tool > Tube > Shape** has a **Star** profile with 3 to 12 points, and **Square** gets a **Corner** slider from sharp to a full circle.
- **Custom colours** (**Edit > Preferences > Interface > Look**): pick an accent, a panel and a text colour of your own, in any look and either layout, with a warning when they fall below WCAG AA contrast.
- **Fold guides** (**Tool > Cloth**): draw curves on a cloth Part and the Cloth brush and Drape fold the fabric along them.
- **Stored Masks** (**Tool > Stored Masks**): keep masks by name, load them back with Replace, Union, Intersect or Subtract, merge several into one, flatten soft edges, reorder, delete or wipe them.
- **Visible surface only** (**Sculpt > Brush**, off at first): a brush moves only the surface you can see, so a stroke across an eye or the mouth no longer reaches the hidden inside of the opening. Requested by a member.
- **Mask strokes follow the stroke type and the alpha**: <kbd>Ctrl</kbd>+drag with Drag Stamp, Slide Stamp, Spray or Lazy Stroke masks the way those sculpt, and the brush's alpha shapes the mask.
- **View Figure** can be the head, a built-in skull or your own model: **Draw > Camera > View Figure**.
- **File > Export FBX...** saves the visible Parts as a plain FBX with no LOD copies, so the file stays small, and **File > Active Part only** makes every export write just the Part you're on.
- **Screencast keys** (**Sculpt > Draw & Tablet > Camera**): the keys, mouse buttons and pen buttons you press show in a corner of the canvas, for talks and tutorials.
- **Frame, edge to edge**: press <kbd>F</kbd> a second time and the model fills the view, fitted by its outline on screen. Requested by a member.
- **Hide any shelf, any combination**: <kbd>Tab</kbd> over a shelf hides that shelf alone; a small tab on the canvas edge, or **Edit > Preferences**, brings each back. Thanks to ebarranco (#169).
- **Tooltips show the key**: hover Size, Intensity, Falloff or any button and its tooltip names the key, like "Size (S)", following your own bindings. Thanks to DorienG.
- **Quad start sphere**: new scenes start with an even quad sphere instead of a triangle ball, so strokes no longer spike at its poles. Requested by @SonicBlue555 (#212).
- **See-through slider in the Quick Menu**, under the X-Ray button. Requested by Fenix.
- **Models with mixed triangle windings open clean**: an OBJ, glTF, FBX or USD file whose triangles face different ways no longer shows holes; opening turns them the right way and the status line says how many. Requested by Fenix.
- **Four-finger tap on Android** hides the panels for a clean canvas, and a second tap brings them back. Requested by ebarranco.
- **Dynamic topology** no longer knots a detailed head into a hub of thin triangles that freezes the brush. Thanks to @cheteron (#244).
- **Voxel Remesh repeated keeps its detail**: remeshing again on a surface you haven't changed gives the same wireframe and the same creases.
- **Short seams survive Quad Remesh**, with the UVs split along them.
- **Split Groups** and **Split Parts** keep the Part's glass and shading on every piece.
- **Tool > Geometry** puts Symmetry right under Levels, so a flip no longer needs a scroll to the bottom of the tray.
- Button labels on the orange accent are now dark for easier reading (Classic and Streamlined).
- **What's New** reads better on a new install: cards without a picture show their words alone, and the What's New card no longer blinks while it opens.
- **File > Active Part only** makes exports write just the Part you're on, not every visible Part.
- **Readable buttons on the orange**: the label on an orange button (Got it, Unwrap, Become a member, the active tool
  and mode buttons) is dark, so it reads clearly in every look and colour scheme.
- The **Quick Menu** has the X-Ray **See-through** slider under the X-Ray button. *Requested by a member*

## Version 0.15.0

```features
date: 2026-11-30
tagline: Glass, water and diamond Parts, a Face group brush, Paint blend modes, 18 new primitives and many requests from the community.
highlight: Glass, water and diamond Parts
highlight: Face group brush: paint face groups straight onto the model
highlight: Paint blend modes: Multiply, Screen, Overlay and more on the Paint brush
highlight: 18 new primitives: gears, bevelled boxes, coils, stairs and more
highlight: Quad Remesh fuses a kitbash in one click
highlight: Touch gestures for undo, redo, fullscreen, brush Size and Intensity (requested by a member)
highlight: Accumulate off, so a stroke never piles up over itself
highlight: Paint face groups with a brush
highlight: Glass, water and diamond Parts (requested by a member)
highlight: Bind a key tapped twice (A then A) (requested by a member)
highlight: Paint brush blend modes: Multiply, Screen, Overlay, Add and more
highlight: Curves from edge loops, and Fit Smooth (requested by a member)
highlight: See which faces From mask will take
title: Glass, water and diamond
line: Render > Materials > This Part makes a Part see-through, with an index of refraction that bends the scene behind it, like water, glass or diamond.
action: guide:pbr-painting.md
title: Face group brush
line: Pick Face Group in the brush picker and drag over the surface: the triangles under the brush join the group.
action: guide:sculpting.md
title: Paint blend modes
line: Blend in Sculpt > Draw & Tablet sets how the Paint brush's colour mixes with what is there: Multiply, Screen, Overlay, Add, Darken, Lighten, or Erase.
action: guide:vertex-paint.md
```

- **Glass, water and diamond**: **Render > Materials > This Part** makes a Part see-through, with an index of refraction (water, glass, diamond) that bends the scene behind it.
- **Shape pack**: **Tool > Parts > Append** has 18 more primitives: rounded and bevelled boxes, gears, coils, stairs and more.
- **Curves from edge loops**: **Tool > Geometry > Edges > Curve from Edges**, ready for Resample and Tube from curve, and **Fit Smooth**.
- **Fuse Overlapping Pieces** (**Tool > Remesh > Quad Remesh**) fuses pieces that cross or sit inside one another.
- **Remesh after each stroke** keeps a painted texture and asks first on a Part with levels.
- **Face group brush**: paint face groups straight onto the model: pick **Face Group** in the brush picker (or **Tool > Face Groups**) and drag over the surface.
- **Paint blend modes**: **Blend** in Sculpt > Draw & Tablet sets how the Paint brush's colour mixes with what is there: Multiply, Screen, Overlay, Add, Darken, Lighten and more, or Erase.
- **Accumulate** (Sculpt > Brush): off, a stroke that crosses itself or turns back no longer piles up on the building brushes.
- **Touch gestures** on a touch screen: two fingers undo, three redo, four go fullscreen; three-finger drags set the brush Size and Strength. *Requested by a member*
- **Mask Pen** (<kbd>Ctrl</kbd>+drag) masks only what faces you; untick **Tool > Masking > Front faces only** to paint through.
- **From mask preview**: hover **Face groups > From mask** and the faces it will take are outlined.
- **Place at origin** (**Parts > Append**): a new Part's centre lands on the world origin, so symmetry works at once. *Requested by a member*
- **Quick Menu view toggles**: **X-Ray**, **Cursor** and **PBR** under the Brush, Stroke, Alpha and Material tiles. *Requested by a member*
- **Same key twice**: a two-key shortcut can be one key tapped twice, like A then A. *Requested by a member*
- **Micro** button on the right shelf hides the micro detail to see the surface under it.
- **F twice frames tighter**; **Tab over a shelf** hides only that shelf.
- **Strokes on heavy meshes** follow the pen more closely, with no fewer dabs.
- **Voxel Remesh** with **Keep Masked** joins a finely detailed mask with an even strip at a low Resolution.
- **Fixed**: Redo after undoing Make Boolean Mesh brings the Part back; a project saved on Smooth no longer hands Smooth's settings to the next brush; a generator command that exits with an error after writing its mesh is imported with a note.
- **Downloads carry their version** in the file name.
- **Curves, part 3**: **Tool > Geometry > Edges > Curve from Edges** makes a curve along the selected edges of the
  model (an edge loop stays a closed loop, smooth where it meets itself), ready for Resample and Tube from curve;
  **Tool > Tube > Fit Smooth** turns a polyline of many points into a smooth curve with as few points as it needs.
  *Requested by a member*
- **Tab over a shelf**: with the cursor over a shelf, <kbd>Tab</kbd> hides only that shelf; <kbd>Tab</kbd> anywhere
  else still hides every shelf and tray, and <kbd>Tab</kbd> again brings back what it hid.
- **Brush after Smooth**: a project saved on Smooth no longer hands Smooth's size, falloff and tip to the next brush
  you pick.
- **My generator command**: a command that exits with an error code after writing its mesh is imported with a note,
  and a failure says the exit code and the last line it printed.
- **Redo after undoing Make Boolean Mesh** brings the made Part back (it stayed gone before).

## Version 0.14.8

```features
date: 2026-11-30
tagline: Quad Remesh keeps your UV map, and Bridge sends to the other app again.
highlight: Quad Remesh keeps the UV map: islands and seams come back on the remeshed Part and in Blender (#246)
highlight: Bridge sends a model to the other app again on Windows and macOS (#245)
title: UV maps survive Quad Remesh
line: The UV map and its islands come back on the remeshed Part, and in Blender, with the seams where they were and no island bleeding into the next.
action: guide:blender.md
```

- **Quad Remesh keeps the UV map**: the islands come back on the remeshed Part (and in Blender), the seams stay where
  they were, and other UV maps carried along are welded beside the seams (#246).
- **Bridge**: sending a model to the other app works again on Windows and macOS (#245). Thanks @infinder.

## Version 0.14.7

```features
date: 2026-11-30
tagline: Focus Detail draws on Macs again, Android updates install in place, and Keep Masked rebuilds right up to the mask.
highlight: macOS: very dense Micro levels with Focus Detail draw again (reported by Fenix)
highlight: Android: release builds are signed with a stable key, so a new version installs over the previous one
highlight: Voxel Remesh with Keep Masked rebuilds the whole unmasked surface up to an even seam (#244)
highlight: Quad Remesh shows its progress in Clean view and handles long thin horns
title: Focus Detail on a Mac
line: Very dense Micro levels streamed with Focus Detail drew nothing on a Mac. They draw again, as on Windows and Linux.
action: guide:performance.md
title: Android updates in place
line: Release builds of the Android app are now signed with a stable key: a new version installs over the previous one and keeps your projects.
action: guide:installing.md#android-early
title: Keep Masked, even seam
line: Voxel Remesh with Keep Masked on a sparse mesh rebuilds the whole unmasked surface right up to the mask, joined by an even strip.
action: guide:geometry.md
```

- **macOS: Focus Detail** draws very dense Micro levels again (levels streamed from a detail file, or a project saved with a
  `.sfdetail` file). Reported by Fenix.
- **Android**: release builds are signed with a stable key, so a new version installs over the previous one.
- **Voxel Remesh** with **Keep Masked** on a sparse mesh rebuilds the whole unmasked surface up to an even seam, and
  the seam no longer folds on Quad Remesh (#244).
- **Quad Remesh**: progress shows again in Clean view, and long thin horns no longer break it.
- **From mask** keeps quads whole along the group border; after **Bake Micro** your strokes land on the baked Part.
- **Brush rings**: with a small brush, the Size, Strength or Falloff bar no longer covers the ring you are tuning.
- **No freeze** after every stroke while Tool > Geometry is open on a dense Part.
- **Membership ask**: "I'm already a member" without a sign-in hides it for 3 days (it was 30).
- **Fixed**: big frames on Windows Subsystem for Linux no longer lose the graphics device; damaged FBX files are
  rejected safely.
- **I'm already a member** without a sign-in now hides the membership ask for 3 days (it was 30), then it comes back.
- Setting **Size**, **Strength** or **Falloff** with a small brush: the number bar now sits just below the ring
  instead of on it, so you can see the ring while you tune it. *Requested by a member*

## Version 0.14.6

```features
date: 2026-11-29
tagline: Six new interface languages, pen drags that stay smooth on sliders and colour pickers, and Mirror for every Part.
highlight: Six new interface languages: Italian, Brazilian Portuguese, French, German, Russian and Korean
highlight: Slow pen and finger drags on sliders, the light ball and colour pickers work again
highlight: Mirror can flip every visible Part together, and Transform with symmetry moves each side on its own
highlight: No GitHub? A member key from the welcome mail turns membership asks off
highlight: French and German interface
title: Six new languages
line: Edit > Preferences > Interface > Language now has Italian, Brazilian Portuguese, French, German, Russian and Korean. They are machine translations: native speakers are welcome to suggest better words in #testers on Discord or in an issue.
action: guide:interface.md
title: Member key
line: Members without a GitHub account can paste the member key from their welcome mail under I'm already a member; it is checked on the computer, with nothing sent.
action: guide:support.md
```

- **Six new interface languages**: Italian, Brazilian Portuguese, French, German, Russian and Korean, in **Edit >
  Preferences > Interface > Language**; a computer set to one of them starts in it. They are machine translations, and
  native speakers are welcome to review them (#testers on Discord, or an issue).
- **Pen and touch**: slow drags on sliders, the light ball, the colour square and hue strip and the Vertex Paint wheel
  work again, and a pen drag on a detached panel's scroll bar scrolls it.
- **Symmetry**: Mirror can flip every visible Part together, so the Eyes follow the head; Transform with symmetry moves
  each side on its own; symmetry follows a Part's turned axes.
- **Wireframe** (Shift+F): layered Parts no longer flicker into each other.
- **Member key**: paste the key from your welcome mail and membership asks stop on that computer. A membership appeal
  now opens at start for anyone who isn't a member; one click closes it.
- **Blender add-on**: Carry seams and UV maps keeps an object's seams and other UV maps when SculptForge remeshes it.
- **Fixed**: quitting during a network request no longer crashes, and a faint cavity seam along cluster borders after a
  stroke is gone. Damaged PNG, PLY splat, USDZ and project files open safely.
- **Masking guide**: how to get a harder mask edge (lower Falloff, lasso or Sharpen), and that X symmetry mirrors mask
  strokes.
- **French and German**: the whole interface in **Français** and **Deutsch**, from **Edit > Preferences > Interface >
  Language**; computers set to French or German start in it. A machine translation, native review welcome.
- **Russian and Korean**: **Edit > Preferences > Interface > Language** has two more languages, machine translations
  that native speakers are welcome to review. A computer set to Russian or Korean starts in them.
- A membership appeal opens each time you start SculptForge (one click closes it; members never see it).
- No GitHub? Paste the member key from your welcome mail and membership asks stop for good.
- **Carry seams and UV maps** (Blender add-on): keep an object's seams and other UV maps when SculptForge remeshes it.
- **Italiano and Português (Brasil)**: **Edit > Preferences > Interface > Language** has two more languages, machine
  translations that native speakers are welcome to review. A computer set to Italian or Portuguese starts in them.

## Version 0.14.5

```features
date: 2026-11-28
tagline: Voxel Remesh follows deep creases, game controller buttons run any action, and X-Ray gets a See-through slider.
highlight: Voxel Remesh follows deep, narrow creases and keeps them clean (#240)
highlight: Project Detail no longer leaves shards along crevices or pinches a pocket into a star
highlight: Game controller buttons as shortcuts (requested by a member)
highlight: See-through strength for X-Ray (requested by a member)
highlight: Resetting the layout can't wipe your setup any more
title: Creases stay creases
line: Voxel Remesh now follows deep, narrow creases (wrinkles, eye bags, folds) all the way down and keeps a closed lip line or fold as one clean seam.
action: guide:quick-tour.md#voxel-and-quad-remesh
title: Controller buttons
line: In Edit > Preferences > Hotkeys, click the controller button beside an action and press a button on a game controller or SpaceMouse; pie menus and the Quick Menu follow it as they follow a key.
action: guide:shortcuts.md#controller-buttons
title: See-through
line: With X-Ray on, the See-through slider under Solo and X-Ray sets how much it lets through, from solid to a faint ghost.
action: guide:parts.md
```

- **Voxel Remesh** follows deep, narrow creases all the way down, keeps a closed lip line or fold as one seam, and leaves
  no dotted rim or loose bits of voxels along a crease (#240).
- **Project Detail** no longer leaves shards and fins along crevices and plate borders, and a concave pocket no longer
  pinches into a star. The default settings are clean now.
- **Controller buttons**: any button of a game controller or SpaceMouse can run any action (**Edit > Preferences >
  Hotkeys**). Nothing changes without a controller. *Requested by a member*
- **See-through**: a slider under **Solo** and **X-Ray** (Parts panel, and View > Render) sets X-Ray's strength.
  *Requested by a member*
- **Saving & Layouts, safer**: every reset asks once and keeps what it replaces; **Undo last reset** puts it back.
- **Each blur widens** (Tool > Masking): consecutive Blur clicks reach further each time. *Requested by a member*
- **Quad Remesh**: **50%** and **200%** halve and double the Target Quads, click after click. *Requested by a member*
- **Quick Menu in the Classic layout** has Quick Remesh, Quad Remesh and Remove Hidden too. *Requested by a member*
- **Stack buttons stay put** (Tool > Reshape > Stack): Repeat, Remove and Apply sit at the top and the steps scroll
  below them. *Requested by a member*
- **Fixed**: the app no longer closes after typing a slider's number with Alt held over a palette, and **Fast
  Navigation** says when Turbo is what keeps the view light. Thanks @HG4Science (#184).
- **Fast Navigation** (Preferences > Performance) says when **Turbo** is what keeps the view light while it moves,
  with a button to turn Turbo off.

## Version 0.14.4

```features
date: 2026-11-27
tagline: Both sides of a mirrored Micro stroke shade as you sculpt, and Monochrome reaches the last orange corners.
highlight: Micro levels: both sides of a mirrored stroke shade while you sculpt, not only on release (#184)
highlight: Monochrome colours reach the Command palette, the radial menu and context menus (requested by a member)
highlight: Monochrome: shortcut boxes, selected text, the guide's search highlight and the Library's page buttons lose the last orange
title: Both sides shade live
line: On a dense Micro level with X symmetry, the side under the brush and its mirror both pick up the shading while the pen is down, not only when you lift it.
action: guide:performance.md
title: Monochrome everywhere
line: With Monochrome colours, the Command palette (F3), the radial menu, context menus, shortcut boxes and selected text are grey and white too.
action: guide:interface.md
```

- **Micro levels**: with X symmetry on a dense Micro level, both sides of a stroke shade while you sculpt; before, the
  mirrored side often waited until you lifted the pen. The shading per frame is the same. Thanks @HG4Science (#184).
- **Monochrome colours**: the Command palette's frame and highlighted row, shortcut boxes, the radial menu's highlight,
  the corner gizmo's hover dot, the guide's search highlight, selected text and the Library's page buttons take the
  white accent instead of orange. *Requested by a member*

## Version 0.14.3

```features
date: 2026-11-27
tagline: SculptForge on Android as a free early build, HDRIs of your own, a Clean view, Monochrome colours and Focus Detail on Windows.
highlight: Focus Detail streams very dense Micro levels on Windows too
highlight: SculptForge on Android (early test build, free): tablets, phones and Chromebooks, a sideloaded .apk
highlight: Add your own HDRIs, and Clean view: fullscreen with only the 3D view (requested by a member)
highlight: Monochrome colours and Paint > Layers in the Color palette (requested by members)
highlight: Voxel Remesh keeps vertex paint smooth
highlight: Wax and Oil Stain Material Recipes (requested by a member)
title: SculptForge on Android
line: An early test build for tablets, phones and Chromebooks, free for everyone: download the .apk from the latest release and sideload it. It checks once a day for a newer version, and Edit > Preferences > Updates turns that off.
action: guide:installing.md#android-early
title: Your own HDRIs
line: Add HDRI... in the PBR view's Environment list picks a .hdr or .exr file of your own and remembers it; Fixed in the world or Follows the view sets how it moves while you orbit.
action: guide:pbr-painting.md
title: Clean view
line: View > Clean view (Shift+F11) goes fullscreen with only the 3D view; the same key or Esc brings everything back.
action: guide:interface.md
```

- **SculptForge on Android** (early test build): free for everyone, a sideloaded `.apk` for tablets, phones and
  Chromebooks from the latest release. It checks once a day for a newer version and shows the usual banner; **Edit >
  Preferences > Updates** or the welcome window turns that off. Members still get builds first.
- **Add HDRI...** in the PBR view's Environment list: a `.hdr` or `.exr` of your own, listed and remembered. The
  environment can stay **Fixed in the world** or **Follow the view**.
- **Clean view** (**View > Clean view**, <kbd>Shift</kbd>+<kbd>F11</kbd>): fullscreen with only the 3D view.
  *Requested by a member*
- **Monochrome colours** (**Edit > Preferences > Interface > Look > Colours**): a grey-only scheme with a white accent,
  and **Paint > Layers** in the Color palette: each paint layer's eye, blend mode and opacity. *Requested by members*
- **Focus Detail** streams very dense Micro levels on Windows too, and keeps up while you sculpt and orbit.
- **Voxel Remesh** keeps vertex paint smooth instead of blocky.
- **Polygon mode**: the selection on the far side of the model shows dimmer (**Tool > Polygon > Show hidden
  selection**), and Bevel on faces rounds only the outline of the selected faces.
- **Wax** and **Oil Stain** Material Recipes, and every button, slider and box can now go on a shelf or My Panel.
- A latched Line, Lasso or Rectangle shape turns off with Esc, by picking it again, or with its own button.
- **Android early build**: free for everyone; download the `.apk` from the latest release on GitHub (Installing).
  Members still get builds first.
- **Android update check**: SculptForge for Android checks once a day whether a newer version is out and shows the
  usual banner with a link to the download page. **Edit > Preferences > Updates** (and the welcome window) turns it
  off.
- **Paint > Layers**: a compact list of the paint layers above the material channels, with each layer's eye, blend
  mode and opacity, so painting stays in one palette. *Requested by a member*
- **Wax and Oil Stain Material Recipes**: in **Tool > Paint Layers > Material Recipe**, Wax lays semi-glossy candle
  wax with a soft build-up and glossier edges; Oil Stain lays darker, more saturated patches with a soft edge, glossy
  in the middle and rougher toward the rim. *Requested by a member*
- **What's New** ends with one quiet line about memberships after an update (free and stays free; members get a say,
  their requests first, their name in the credits), with a **Membership** link to the membership page. Members, Studio
  builds and builds without update checks never see it, and it replaces the separate start-up note for that version.
- **Polygon mode Bevel on faces** rounds only the outline of the selected faces (one side of a gridded box keeps its
  inner cells), and **Extrude > Inset** is now a share of the selected faces' width.
- **Hidden selection in Polygon mode**: selected points, edges and faces on the far side of the model are drawn too,
  dimmer than the visible ones. **Tool > Polygon > Show hidden selection** turns it off.
- **Turning off a latched Mask, Select or Cut shape**: a Line, Lasso or Rectangle picked in the stroke popup stays on
  for every drag until you turn it off, and now there are three ways: press Esc, pick it again, or press its own
  button in Tool > Masking, Visibility or Cut. A label in the corner of the canvas shows what is on and that Esc turns
  it off.
- **Every control on a shelf**: **Remove Hidden** and about 45 more buttons, sliders and boxes (Face Groups, Masking,
  Parts, Color, Export, Visibility) can now go on a shelf or My Panel with Alt+drag or a long press, like the rest.
- **Threads (next start)** counts every thread of your computer, even when an earlier start of the app saw fewer.
- **Voxel Remesh and vertex paint**: the paint now follows the old surface smoothly (edges no longer come out in
  blocks), and the status line says when a coarser result softens fine paint.

## Version 0.14.2

```features
date: 2026-11-26
tagline: Dynamic keeps your painted texture, pinching cuts hold smooth walls, and dense Micro levels shade closer behind the brush.
highlight: Dynamic keeps a painted Part's texture: sculpt with Dynamic on and the paint stays
highlight: Crease Line, Engrave and the other pinching cuts keep smooth walls over repeated passes
highlight: Dense Micro levels shade the surface right behind the brush (#184)
highlight: Add any control to a shelf or My Panel by touch: long-press it (requested by a member)
title: Dynamic keeps your paint
line: Turn Dynamic on over a painted Part and sculpt: the texture stays where you painted it, and Undo brings back every detail.
action: guide:dynamic-topology.md
title: Smooth walls on repeated cuts
line: Crease Line, Engrave and the other pinching cuts stop deepening once the mesh can't hold the groove; untick Stop at mesh depth to cut on.
action: guide:brush-lab.md
title: Add to a shelf by touch
line: On a tablet, long-press a control, a button or a section's title and pick Add to My Panel or a shelf; with a mouse, right-click it.
action: guide:interface.md
```

- **Add to a shelf by touch**: on a tablet, long-press a control, a button or a section's title and choose **Add to My
  Panel** or a shelf from the small menu. With a mouse, right-click it. *Requested by a member*
- **Crease Line, Engrave and the other pinching cuts**: repeated passes over one line no longer saw the groove's walls
  into teeth. The groove stops deepening once the mesh can't hold it; untick **Brush > Edit recipe > Stop at mesh
  depth** or turn on Dynamic to cut deeper.
- **Dynamic** keeps a painted Part's texture: sculpting with Dynamic on no longer erases the paint.
- **Cmd+W, Cmd+H and Cmd+M on macOS**: Cmd+W (Group from Mask) also asked to close the window and Cmd+H (View Mask)
  also hid the app; now only SculptForge's own action runs. A Shift, Ctrl or Alt release that a macOS menu or another
  app took is now noticed, so the key no longer stays held down.

## Version 0.14.1

```features
date: 2026-11-25
tagline: Up to four lights of your own with a shadow strength, any control on any shelf, and one place for the camera's navigation bindings.
highlight: Up to four lights of your own, balanced to one light's exposure, and a Shadow strength slider
highlight: Any control on any shelf: hold Alt and drag a checkbox, slider or readout where you want it
highlight: Navigation bindings: hold a key and drag to orbit, pan or zoom, set up in one place
highlight: Primitive settings for appended Parts, and Solidify gives a flat Part thickness
highlight: Keep Face Groups through Voxel Remesh, and N-drag refreshes stretched topology under the brush
highlight: UI scale from 70% to 300%, remembered per monitor
highlight: One-click update on macOS
highlight: Any control in My Panel (requested by a member)
highlight: Hold any key and drag to orbit, pan or zoom (requested by a member)
highlight: Blockout primitives with live settings, and Solidify
highlight: Face groups survive Voxel Remesh; N-drag refreshes stretched topology (requested by a member)
highlight: Up to four lights of your own, and deeper shadows (requested by a member)
highlight: Any option on a shelf (requested by a member)
highlight: UI scale down to 70% for high-resolution screens (requested by a member)
title: Lights of your own
line: Render > Materials > Light > Lights adds up to four lights on top of the environment; together they keep one light's exposure, and Shadow strength sets how dark the cast shadows are.
action: guide:pbr-painting.md
title: Any control on any shelf
line: Hold Alt and drag a checkbox, slider, choice or readout from a palette onto a shelf or My Panel; it works there just as it does in its palette.
action: guide:interface.md
title: Navigation bindings
line: Edit > Preferences > Navigation: hold a key and drag to orbit, pan or zoom, set drag gestures and the pen's Zoom view, with a warning for every clash.
action: guide:navigation.md
```

- **Lights** (**Render > Materials > Light > Lights**): up to four directional lights on top of the environment, balanced so
  together they add one light's worth of exposure; **Shadow strength** sets how dark cast shadows are.
- **Shelves and My Panel**: any single control can go on any shelf or on My Panel; a floating My Panel keeps its size.
- **Navigation bindings** (**Edit > Preferences > Navigation**): hold-to-orbit, pan and zoom keys, drag gestures and the
  pen's Zoom view in one place; the status bar shows the held key.
- **Parts**: **Primitive settings** for a Part from Append, and **Solidify** (**Tool > Parts > Extract**) gives a flat,
  single-sided Part thickness. **Tool > Cloth** gathers the Cloth brush and Drape settings in one section.
- **Remesh**: **Keep Face Groups** carries face groups through Voxel Remesh; with Quick Remesh on, hold <kbd>N</kbd> and
  drag to refresh stretched topology under the brush. Narrow creases come out cleaner (#240).
- **View**: **UI scale** from 70% to 300%, a **Floor grid at Y=0**, <kbd>Alt</kbd>+middle click centres the view on the
  pointer, and Duplicate numbers the copies.
- **Fixes**: Android on some Mali phones and tablets draws large models and Micro levels; Dynamic + Smooth no longer
  leaves a hair-thin strand (#238); Clay keeps a slot's lip clean; Stencil strokes outside the image work; Trim
  Intensity scales all the way down; typing 1 in the Intensity pop-up means 1%, and a decimal comma works; layered
  Parts no longer flicker against the body.
- "**Tool > Cloth**: the Cloth brush settings and Drape together in one place; **Cloth settings...** under the Cloth
  brush and under Drape opens it. **Wind for Drape**: speed, heading, lift and gusts, live while it runs." *Requested
  by a member*
- **Show SculptForge on Discord** (Edit > Preferences > Integrations) now shows one word for what you're doing,
  **Sculpting**, **Painting** or **Idle**, and nothing from your scene: the file name and monthly challenge options
  are gone.
- **One-click update on macOS**: the update banner's **Update** button now works for the Mac app too. It downloads the
  new release, checks it, and **Restart now** swaps it into place; the old version is kept until the new one has
  started.
- **My Panel takes single controls**: hold <kbd>Alt</kbd> and drag any slider, checkbox, choice or readout (**Backface
  culling**, the brush **Size**, the triangle count, **Edit > Preferences > Input** options) from any palette into
  **Edit > My Panel**, next to the buttons and sections it already holds. Reorder and remove them the same way; saved
  with the layout; in both setups. *Requested by a member*
- **Blockout primitives with settings** (Tool > Parts > Append): Cylinder, Cone, Torus, Capsule and the new Pipe come
  with Segments, Rings, Cap rings, Quad caps, Radius and Height sliders that stay editable until you sculpt; a
  **Low-poly** switch in the Append menu gives the clean quad cages Polygon mode starts from.
- **Solidify** (Tool > Parts > Extract): gives a flat, single-sided Part real thickness in place, both sides joined by
  a rim of quads.
- **Keep Face Groups** (Tool > Remesh, under Voxel Remesh): the new surface keeps your face groups with hard borders.
  **Refresh the topology under the brush**: hold <kbd>N</kbd> and drag over stretched triangles to even them out at
  the Part's detail, no dialog, one undo step (on the background <kbd>N</kbd> still remeshes the whole Part).
  Requested by members. *Requested by a member*
- **Shelves for every option**: hold <kbd>Alt</kbd> and drag any checkbox, slider, choice, readout or button from any
  palette (**Backface culling**, the brush **Size**, **Edit > Preferences > Input > Orbit around the pointer**,
  **Subdivide**) onto any of the four shelves around the canvas, no Customize mode needed; a line shows where it
  lands. It stays the palette's own control, live. Rearrange with Customize Shelves as before, right-click to remove,
  saved with the layout, in both setups. *Requested by a member*
- **UI scale** (**Edit > Preferences > Interface**) now goes down to **70%** for 4K and 5K screens: a slider from 70%
  to 300%, text built sharp at every size, and the size remembered per monitor. *Requested by a member*
- **Floor grid at Y=0** (**View > Display**, next to Floor grid): keep the grid at the world's height zero instead of
  under the model. *Requested by a member*
- **Centre view on the pointer**: <kbd>Alt</kbd>+middle click on the canvas slides the point under the pointer to the
  middle of the view, zoom and angle unchanged; the view then turns about it. Can take a key (Controls window,
  <kbd>F1</kbd>). *Requested by a member*
- **Numbered duplicates**: **Duplicate** names copies `Head.01`, `Head.02`, ... (a copy of a copy counts on), no more
  `copy copy`. *Requested by a member*
- **Clay** builds a smooth slab along the lip of a squeezed band or a deep fold: passes no longer leave ribs at the
  edge of the brush.
- **Smooth with Dynamic on** now melts away a hair-thin strand (a Tendril pulled long and thin) instead of leaving a
  line of triangles standing out of the surface.
- **AI agents (MCP)**: a checkpoint restore now notices more cases where the checkpoint can't be reached exactly (the
  start of a history the undo budget has trimmed, selection sets, paint layers, UV seams, splat edits) and leaves your
  scene as it was.
- **Stencil**: a stroke past the image's edge now sculpts and paints as if there were no Stencil; **Outside the image:
  Block** keeps the old behaviour.
- **Voxel Remesh** keeps creases and hard edges 1.5-3 voxels wide cleaner; finer creases need a higher Resolution, and
  Remesh now tells you which.
- **Layered Parts at rest**: a garment, Shell, Drape result or Duplicate lying close over or under the body no longer
  flickers or shows through in patches when the view stands still.

## Version 0.14.0

```features
date: 2026-11-24
tagline: Polygon mode lets you pick Points, Edges or Faces, then Extrude, Inset, Bevel, Edge loops and Span, and Split view shows a second live view of your scene.
highlight: Polygon mode: pick Points, Edges or Faces, then Extrude, Inset, Bevel, Edge loops and Span
highlight: Split view shows a second live view of your scene, each with its own camera
highlight: Place curves point by point, straight or smooth, and edit their points with the Gizmo
highlight: An orientation widget in the canvas corner: click a dot to look from that side
highlight: Remesh one click away: right-click or Space for Quick Remesh, Quad Remesh and Remove Hidden
highlight: Generate 3D: one clear choice, and AI output tagged with its provenance
highlight: Polyline curves, edited with the gizmo (requested by a member)
highlight: Orientation widget: click a dot to turn there, drag to orbit, double-click to frame (requested by a member)
highlight: Polygon mode: model with points, edges and faces (requested by a member)
highlight: Split view: sculpt from the side, watch the front
highlight: Remesh one right click away; Cancel answers at once (requested by a member)
title: Polygon mode
line: Tool > Polygon: select Points, Edges or Faces on the model, move them with the Gizmo, then Extrude, Inset, Bevel, add Edge loops or Span a gap, each one undo step.
action: guide:polygon-mode.md
title: Split view
line: View > Split view (Shift+V): a second live view beside or below the first, each with its own camera; sculpt in one and watch the other follow.
action: guide:navigation.md
title: Curves, point by point
line: Tool > Tube > Draw > Points places a curve point by point; Straight keeps the corners, Smooth curves through them, and the Gizmo moves selected points.
action: guide:tube.md
```

- **Polygon mode** (**Tool > Polygon**): select Points, Edges or Faces of a Part on the model, move them with the
  Gizmo and run **Extrude**, **Inset**, **Bevel**, **Edge loops** and **Span** on them, each one undo step.
- **Split view** (**View > Split view**, <kbd>Shift</kbd>+<kbd>V</kbd>): a second live view of your scene beside or
  below the first, each with its own camera.
- **Curves**: **Tool > Tube > Draw > Points** places a curve point by point; **Line: Straight** keeps the corners and
  **Smooth** curves through the same points; select points and move them with the Gizmo.
- **Orientation widget**: the axes in the canvas corner; click a dot to look from that side, drag it to orbit.
- **Remesh one click away**: right-click the canvas (or press <kbd>Space</kbd>) for Quick Remesh, Quad Remesh and
  Remove Hidden. Quick Remesh is on in the SculptForge layout; in Classic, tick **Tool > Remesh > Quick Remesh**.
- **Generate 3D** asks one question under **Result**: **Sculpting base** or **Reference**, and every Part it made
  carries a provenance tag (provider, model, date, app version, pass).
- **Text fields**: single-letter shortcuts no longer fire while you type in a field (Ctrl+A in a slider's typed
  value no longer runs Mask All).
- **AI agents (MCP)**: restoring a checkpoint that is no longer in the undo history fails cleanly and leaves the
  scene as it was.
- **Extrude** (Polygon mode): push selected faces out or in with quad side walls, as one region or face by face;
  selected open border edges extrude into a strip.
- **Inset** (Polygon mode): shrink selected faces inward with a rim of quads, and sink them in or raise them with
  Depth, as one shape or each face by itself.
- **Edge loops** (Polygon mode): add one or more loops across the ring of quads through the selected edge, with a live
  preview of where they go.
- **Span** (Polygon mode): join two edge loops or two sides of a model with a band of quads, a tunnel through a block
  or a handle between two shells.
- **Curves, part 2**: **Tool > Tube > Draw > Points** places a curve point by point; **Line: Straight** keeps the
  corners (a polyline) and **Smooth** curves through the same points, switch any time; **Shift+click** selects points
  and the Move / Scale / Rotate gizmo moves, turns and scales them; **Snap points to surface** lays a curve on the
  model. *Requested by a member*
- **Bevel** (Polygon mode): round or chamfer selected edges or points with a width, segments and a profile; the width
  is held back so cuts never cross. *Requested by a member*
- **Remesh and Remove Hidden one click away**: right-click the canvas (or press <kbd>Space</kbd>) for Quick Remesh,
  Quad Remesh and Remove Hidden; <kbd>Shift</kbd>+<kbd>R</kbd> remeshes without a visit to Tool > Remesh (SculptForge
  layout; Classic keeps the Tool > Remesh > Quick Remesh checkbox off until you tick it), and
  <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>H</kbd> removes the hidden part. Cancel stops a Voxel Remesh at once.
  *Requested by a member*

## Version 0.13.14

```features
date: 2026-11-24
tagline: Scatter covers a Part with copies and Keep apart stops them overlapping, Trim keeps the far wall of thin Parts, and Make Shell rims come out smooth.
highlight: Scatter covers a Part or its masked area with copies, and Keep apart stops them overlapping
highlight: Trim keeps the far wall of thin Parts, and Make Shell rims come out smooth
highlight: Fill layer mask sliders keep the value you drag to
highlight: Scatter copies over a surface, kept apart
title: Scatter
line: Tool > Scatter covers a Part, or its masked area, with copies of a pebble, a cube, a hex or any other Part; Keep apart stops them overlapping.
action: guide:scatter.md
title: Trim on thin Parts
line: On a shell or a thin wing, Trim trims the side you see and leaves the wall behind it alone.
action: guide:sculpting.md
```

- **Scatter** (Tool > Scatter): copies of a pebble, a cube, a hex or any other Part over a Part or its masked area,
  each at a random size and turn. **Keep apart** slides them over the surface until no two overlap.
- **Trim** no longer tears holes in thin walls: on a shell or a thin wing it trims the side you see and stops short
  of the wall behind it, and along a thin edge it no longer saws the rim into spikes.
- **Make Shell** rims come out smooth, with no spikes or ridged walls.
- **Fill layers**: mask effect sliders (Noise, Levels, Blur...) and the material sliders keep the value you drag to.
- **Android**: if a graphics driver can't draw a texture, the model stays visible without it and the status bar
  says so.
- **Stencil**: a stroke that starts where the Stencil's image is dark or off the model now says so in the status bar,
  and how to remove the Stencil.
- **A model never disappears after New Texture on Android**: if a phone or tablet's graphics driver rejects drawing
  the texture, the model now stays visible without it and the status bar and the Texture Image panel say so. Painting
  still goes into the texture.
- **Paint > Material** lists every material channel as soon as the Part has a texture; tick one there to add it, no
  trip to **Tool > Texture Image**. *Requested by a member*

## Version 0.13.13

```features
date: 2026-11-23
tagline: Contact facing keeps your brush off the far wall of a slot, Engrave walls stay smooth, dense Micro levels shade Undo and Move at once, and Shift smooths every painted channel.
highlight: Contact facing keeps your brush off the far wall of a slot or the other side of a fold
highlight: Engrave and Crease Line keep smooth walls when one stroke runs up and down the same line
highlight: Dense Micro levels show Undo, Redo and Move at once, with fewer pauses as strokes start and end
highlight: Shift with the Paint brush smooths every channel you paint, across UV seams too
highlight: Texture painting works on more Android phones and tablets
title: Contact facing
line: A new brush falloff option: sculpt one side of a narrow slot or fold and the far wall stays put.
action: guide:sculpting.md
title: Smooth carved walls
line: Engrave, Crease Line and the other pinching carve brushes keep clean walls on strokes that go back and forth.
action: guide:sculpting.md
title: Instant shading on Micro levels
line: Undo, Redo and Move on a dense Micro level show their new shading on the next frame.
action: guide:micro-levels.md
```

- **Contact facing** (Sculpt > Brush, off at first): the surface under the cursor decides what moves, so the far
  wall of a narrow slot or the other side of a fold stays put. In the Classic layout it shows with **Show newer menu rows**.
- **Carving brushes** that pinch (Engrave, Crease Line, Panel Groove...) keep smooth walls when one stroke goes up
  and down the same line.
- **Dense Micro levels**: Undo, Redo and Move show the new shading at once, and strokes pause less as they start and
  end (#184). Reported by @HG4Science.
- **Texture painting**: Shift with the Paint brush smooths Roughness, Metallic, Normal and Height strokes as well as
  colour, across UV seams too. Reported by Fenix on Discord.
- **Android**: texture painting works on phones and tablets with small texture buffers; where a chip still can't
  show a texture, the status bar says so.
- **Brush thumbnails** stay put after you pick a brush that carries its own alpha (Hard Cut, Flat Plane, Engrave...).
- **Focus Detail**: opening a detail file shows its fine detail at once, and **Open** lists .sfdetail files.
- **Chinese, Japanese and Korean** Part and layer names are readable in the title strip's info line.
- **Move** honours **Front faces only**: with View falloff on, the far side of a one-piece model stays put.
- **Tendril** is now its name everywhere, and old saved brushes still load.
- **Plugin sandbox updated**: plugins now run on wasmtime 51.0.0. Nothing changes for plugins or their limits.
- "**Contact facing**: a new brush falloff option. The surface under the cursor decides what moves, so the far wall of
  a narrow slot or the other side of a fold stays put while you sculpt one side. Reported on Discord."
- **Texture painting on Android**: a Part with many triangles can now show its texture on phones and tablets whose
  graphics chips have small texture buffers (it went dark and strokes left nothing). Where a chip still cannot show
  it, the status bar and the Texture Image panel say so.
- **Chinese, Japanese and Korean names**: a Part or layer named in those scripts is readable in the title strip's info
  line (it is drawn in the regular size, not the small one).
- "**Move** honours **Front faces only**: with View falloff on, Move now leaves the far side of a one-piece model
  alone when Front faces only is on."
- **Shift smooths every channel you paint**: with the Paint brush, Shift now softens Roughness, Metallic, Normal and
  Height strokes as well as the colour, across UV seams too.

## Version 0.13.12

```features
date: 2026-11-22
tagline: Tendril pulls round horns with Dynamic on, Palette Knife strokes cross without creasing, the Gizmo stays smooth on heavy Parts, and Nudge and Layer stay off the far side.
highlight: Tendril pulls round, tapering horns, even with Dynamic on
highlight: Palette Knife strokes cross and stack without creasing
highlight: The Gizmo stays smooth on multi-million triangle Parts, with a clearer All mode
highlight: Nudge and Layer leave the far side alone under View falloff, and a Level slider click switches at once
title: Round Tendril horns
line: With Dynamic on, a long Tendril pull stays a round, tapering tube instead of thinning into a flat sheet.
action: guide:sculpting.md
title: Clean Palette Knife
line: Crossing and stacked knife strokes, big brushes and mirrored strokes leave the surface smooth, with no dark creases.
action: guide:sculpting.md
title: Smooth Gizmo on heavy Parts
line: Dragging a Gizmo handle on a multi-million triangle Part stays as smooth as turning the view.
action: guide:gizmo.md
```

- **Tendril**: with Dynamic on, long pulls stay round tubes; with **View falloff** on, the far side stays put.
  Reported by @Tpqz_.
- **Palette Knife** no longer creases where strokes overlap, with big brushes and mirrored strokes too (#198).
- **Gizmo**: dragging a handle on a multi-million triangle Part stays as smooth as turning the view; in **All** mode
  a ring seen edge-on fades and can't be pressed by mistake. Idea by Fenix on Discord.
- **Nudge and Layer** with **View falloff** work only the surface facing you; Move and Grab still reach through.
- **Level slider**: a click switches the level at once again; a double-click still opens the number field.
- **Classic layout**: File > Render with..., Preferences > Scripts and > Render bridge show when you turn on
  **Preferences > Interface > Show newer menu rows**.
- **Remesh after each stroke** says why it skipped a Part and names the key that remeshes it anyway.
- **Texture painting**: Alt-erase on the Base also clears metal; **Forge Spheres**: a selecting click adds no
  empty undo step.
- "**Clearer gizmo (All mode)**: a ring seen edge-on fades and is not pressed by mistake, a ring turned a little picks
  out at its rim past the arrows, and an arrow pointing at you fades. Idea by Fenix on Discord."
- **Classic menus keep their old rows**: File > Render with..., Preferences > Scripts and > Render bridge show in the
  SculptForge layout; in Classic, turn them on with **Preferences > Interface > Show newer menu rows**.
- **Palette Knife no longer creases where strokes overlap**: crossing and stacked strokes, big brushes and mirrored
  strokes too, stay clean.
- **Gizmo on heavy Parts**: pressing and dragging a handle (arrows, balls, rings, squares) stays as smooth as turning
  the view, also on multi-million triangle Parts.
- **Nudge and Layer with View falloff** only work the surface facing you: the far side of a thick part no longer moves
  with it. Move and Grab still carry everything inside the circle.
- **Tendril tip**: for long pulls, turn on **Dynamic** on the top shelf so the surface adds detail as it stretches.

## Version 0.13.11

```features
date: 2026-11-21
tagline: Forge Sphere chains stay smooth while you drag, Shift blends colour on textured Parts, View falloff stays off the far side, and pen orbit is steady again.
highlight: Forge Sphere chains stay smooth while you drag, even with hundreds of spheres
highlight: Shift with the Paint brush blends colour on textured Parts and never moves the shape
highlight: View falloff keeps Standard, Inflate and Crease off the far side of your model
highlight: Pen side-button orbit and pan move steadily again, and Inflate swells evenly at tube ends
highlight: Bakes tell you when the search distance is too short, with one click to bake again
title: Smooth Forge Sphere chains
line: Moving a sphere follows the pointer smoothly on any armature size, and picks, delete and undo answer right after you let go.
action: guide:forge-spheres.md
title: Smooth colour on textures
line: With the Paint brush, hold Shift to blend texture colour into its neighbours, across UV seams; the shape stays put.
action: guide:texture-painting.md
title: View falloff stays in front
line: With View falloff on, Standard, Inflate, Crease and Pinch fade out behind the surface; Move and grab brushes still reach through.
action: guide:sculpting.md
```

- **Forge Spheres**: moving a sphere follows the pointer smoothly on big armatures.
- **Smooth colour on textures**: with the Paint brush, **Shift** blends texture colour like vertex colour, across UV
  seams, and never moves the shape.
- **View falloff**: Standard, Inflate, Crease, Pinch and Sharp Crease no longer change the far side of the model;
  Move and the grab brushes still reach through.
- **Pen side buttons** (KDE on Wayland): orbit and pan follow the pen steadily again (#216).
- **Bake**: when the search distance is too short, the Bake panel says how much of the map missed and offers
  **Bake Again with Suggested Distance**.
- **Stroke popup**: the Sub, Smooth, Mask and Select keys follow your input style (#233). Reported by @Velisariy.
- **Inflate** swells evenly at the ends of tubes; **Save Visible Parts As** keeps PBR, environment and exposure.
- **Parts**: a press that lands on a Part in front of the one you're sculpting says so in the status line.
- **macOS**: Voxel Remesh no longer refuses modest jobs on Macs running the Intel build.
- **Forge Spheres move smoothly**: a dragged sphere stays under the pointer at its depth, even on long chains; hold
  **Shift** to swing it around the sphere it grows from (its link keeps its length), **Tool > Forge Spheres > Snap to
  Surface** seats it on the sphere under the pointer, and **Move Branch** brings what grows from it along.
- **Membership card, yearly first**: the Member plan shows $48 a year ($4 a month, billed yearly); $5 a month is one
  small link away.
- **Bake search distance**: a bake whose search distance was too short now says how much of the map found no surface
  and which distance fixes it, with a **Bake Again with Suggested Distance** button.
- **Inflate and deflate on thin tubes**: a big brush over a coarse tube or limb now thickens (Inflate) or thins (Sub,
  or Alt) it evenly, each point along its own normal, instead of moving the area as one lump.
- **A Part inside another Part** (an eye in its socket): the brush says why when the pointer is over the Part in front
  ("Head is in front: Alt+Q selects it"), and **Frame Part** says when the view ended up inside another Part.
- **Shift with the Paint brush** never changes the shape any more, on any Part. On a Part that paints into a texture
  it smooths the colour in the texture (it used to smooth the shape and dent it).
- The **stroke popup** shows the keys of your input style: with the Blender style Sub reads Ctrl and Mask reads Alt,
  with Maya Mask reads Ctrl+Alt.
- **Save Visible Parts As** keeps your material look: the copy opens with the same shading (PBR, environment,
  exposure, Lit Sphere), view and settings as a normal Save As.

## Version 0.13.10

```features
date: 2026-11-20
tagline: Sculpt layers travel to Blender and back as shape keys, Shift blends colour with the Paint brush, long Clay strokes respond faster on dense Micro levels, and 16 new Creature Skin brushes arrive.
highlight: Sculpt layers travel to Blender and back as shape keys, with names and order kept
highlight: Hold Shift with the Paint brush to blend colours smoothly
highlight: Long Clay strokes on dense Micro levels respond faster
highlight: Voxel Remesh lets you proceed when memory is tight, and timelapses keep your Micro level strokes
highlight: 16 new Creature Skin brushes for scales, hide and pores, made by request
title: Layers to Blender and back
line: Shape keys sent from Blender arrive as sculpt layers with their names, values and order, and go back as shape keys; glTF, FBX and USD exports keep the same layers.
action: guide:layers.md
title: Smooth colour with Shift
line: With the Paint brush, hold Shift to blend the vertex colours under the brush into their neighbours; the shape stays put.
action: guide:vertex-paint.md
title: Creature Skin brushes
line: Sixteen brushes for scales, hide, folds and pores, each with its own full-precision alpha.
action: guide:brush-packs.md
```

- **Creature Skin brushes**: sixteen high-resolution brushes for hide wrinkles, snake and lizard scales, croc plates,
  skin and nose pores and fine skin, tuned to read at micro level 3 or 4 (**Sculpt > Brush**, pack Creature Skin).
  Requested by @RodTDai.
- **Alphas from 16-bit PNG and OpenEXR** keep their full precision: smooth height maps no longer step.
- **Layers round trip**: shape keys sent from Blender arrive as sculpt layers (names, values, order kept), and layers
  go back as shape keys; glTF, FBX and USD files exported from SculptForge open with the same layers.
- **AI agents see progress and can cancel**: long steps (remesh, subdivide, decimate, LOD export, 3D generation)
  report how far they are, and an agent can stop one; the scene stays as it was.
- **Smooth colour**: with the Paint brush, hold **Shift** to blend the vertex colours under the brush into their
  neighbours. The shape stays put. Requested by fxrtst and others in the community.
- **Member builds**: "Open the invitations page" now opens the organization invitation, so members can accept it.
- **AI tools**: AI clients that never refresh their tool list (ChatGPT) now see every SculptForge tool as soon as they
  connect, not only `live_connect`.
- "**Orbit beside a small model**: pressing on the background next to a small, off-centre model no longer swings it
  off the screen. With **Orbit around the pointer** on, the view turns about where you last sculpted, or about the
  model."
- **Paint after Smooth**: the Paint brush colours again when Smooth was the brush before it; strokes no longer blend
  instead of painting.
- **Timelapse and history on a Micro level**: strokes on a Micro level are saved with the project's history and show
  in its timelapse.
- **Clay at Micro level 4**: a long Clay stroke on a dense Micro level keeps up with the pointer much better; the
  lighting under the last stretch of the brush may look slightly stale for a few seconds after the stroke while it
  catches up.
- **Voxel Remesh no longer refuses when memory is tight**: if a remesh needs more than the free memory but the
  computer can hold it, it says so and lets you **Proceed anyway** (it may use swap and be slow). One that can't fit
  at all says which Resolution would.

## Version 0.13.9

```features
date: 2026-11-19
tagline: The Gizmo and the Move brush follow the pen on meshes of millions of triangles, Crisp Flatten cuts clean, Quad Remesh finishes on grainy scans and cancels at once, and big micro levels settle fast after strokes.
highlight: The Gizmo and the Move brush now follow the pen on meshes of millions of triangles
highlight: Crisp Flatten cuts ridges and steep walls clean, with Symmetry on too
highlight: Quad Remesh finishes on grainy, scanned sculpts, and Cancel stops it at once
highlight: Big micro levels settle back to a smooth view right after your strokes
title: Dense meshes follow the pen
line: On a mesh of millions of triangles, a high Voxel Remesh say, the Gizmo's Move, Rotate and Scale and the Move brush now keep up with the pen.
action: guide:gizmo.md
title: Crisp Flatten cuts clean
line: Crisp Flatten cuts ridges and steep walls flat without teeth, shards or folded triangles, with a big brush on a dense mesh and with Symmetry on.
action: guide:sculpting.md
```

- **Shared script folders**: set `SCULPTFORGE_SCRIPT_PATH` (or a studio profile's `scriptPaths`) and the `.py` files
  in those folders are listed under **File > Script**, marked with their folder.
- **Script windows stay with SculptForge**: a script's own window (PySide, Qt) can be parented to SculptForge's main
  window with `sf.ui.main_window_handle()`, so it groups with it in the taskbar and stays on top.
- **Render with your renderer**: **File > Render with... (preview)** renders a still of your sculpt from the current
  view with a renderer you already have (any Hydra render delegate your OpenUSD install finds), shows it, keeps it in
  your Renders folder and opens it in any image editor you choose: a client preview in one click. Set it up once in
  **Edit > Preferences > Render bridge**.
- **Crisp Flatten** cuts ridges and steep walls clean, without teeth, shards or folded triangles along the cut, with a
  big brush on a dense mesh and with Symmetry on.
- **AI tools**: connecting to a live SculptForge window no longer shows as failed in clients such as Codex, so the
  sculpting tools appear right after you approve.
- **Move on a Micro level** next to a mask no longer leaves crumpled speckle or folded, leaf-like lumps around the
  stroke.
- **Bigger colour cells**: the main and second colour and the recent colours in the left column are larger (at least
  20 px), the recent ones wrap instead of shrinking, and you can drag the column's edge to make it wider. Requested by
  a member.
- **Make sculptable** (Render > Gaussian Splats): smooth curves such as a forehead come out smooth, without contour
  rings.
- **Timelapse and video export** say what went wrong: ffmpeg missing (and how to get it), ffmpeg stopped (with its own
  message), a folder that can't be written. No more empty black window on Windows, and ffmpeg is found in Homebrew's
  and winget's folders.
- **Dense meshes move smoothly**: on a mesh of millions of triangles (a high Voxel Remesh, say), the Gizmo's Move,
  Rotate and Scale and the Move brush now follow the pen; before, a 7M-triangle mesh dragged at under one frame a
  second.
- **Big micro levels settle after strokes**: on a base of millions of triangles at micro level 4, the view held still
  no longer stays at a few frames a second after you sculpt; the full detail fills in over a second or two and the
  view is smooth again.

## Version 0.13.8

```features
date: 2026-11-18
tagline: 805 million triangles of detail still orbit at 209 frames a second in our benchmark (an Apple M1 Pro limited to entry-level budgets), finer micro detail up close, Python buttons and panels, and splats with view-dependent colour.
highlight: In our benchmark on an Apple M1 Pro limited to entry-level budgets, 805 million triangles of detail still orbit at 209 frames a second
highlight: Finer micro detail up close: the view draws past the stored micro level as you zoom in
highlight: Python scripts can add their own buttons and panels
highlight: Splats show the sheen that changes as you orbit
highlight: Files with non-English names open on Windows again
highlight: Size and Intensity follow the pen as it hovers above the tablet
title: 805 million triangles, still smooth
line: In our benchmark, 805 million triangles of detail still orbit at 209 frames a second, on an Apple M1 Pro limited to entry-level budgets. It is a benchmark scene, not a sculpt.
image: images/wn-0138-engine.jpg
action: guide:performance.md
title: Finer detail up close
line: Zoom in on a micro level in smooth shading and the view draws up to two levels finer than the stored grid, following the surface's curve, with no extra memory or file size. Brushes and picks are unchanged.
image: images/wn-0138-detail.jpg
action: guide:micro-levels.md
title: Buttons and panels from Python
line: A Python script can add its own panels of buttons, sliders and check boxes under File > Script, and actions to the command palette, shelves and My Panel.
image: images/wn-0138-panel.jpg
action: guide:python.md
title: Splats that shine as you orbit
line: Splat captures that store view-dependent colour now show the sheen and highlights that change as you orbit, and keep them when you turn and save them.
image: images/wn-0138-splats.jpg
action: guide:splats.md
title: Size follows the pen
line: Press S (or U) with a pen in range and move it above the tablet: the size follows live, and a tap keeps it.
image: images/wn-0138-pen.jpg
action: guide:sculpting.md
```

- Scripts and tools that use SculptForge's Python API or command line can be under any licence (new scripting
  exception).
- **Python package**: download the wheel for your platform from the release page and `pip install` it: the sculpting
  engine in your own Python, for procedural assets, batch exports and pipeline tests (PyPI coming).
- **Scripts can add buttons and panels**: a Python script can add actions (command palette, shelves, My Panel, keys)
  and panels of labels, buttons, sliders and check boxes under **File > Script**. Scripts ticked under **Edit >
  Preferences > Scripts > Run at start-up** bring theirs back at every start; a script that changed since you trusted
  it does not run until you trust it again.
- **Splats with view-dependent colour**: captures with spherical harmonics (SH 1-3) now show the sheen and highlights
  that change as you orbit, as splat viewers do, and keep them when you turn and save them.
- **What's New since your last version**: after an update the window shows the features of every version you skipped,
  newest first (the first eight, then "and N more improvements"), each with its Try it button.
- **Size and Intensity follow the pen**: press S (or U) with a pen in range and move it above the tablet; the size
  follows live, a tap keeps it. Pressing straight down on the slider's knob still drags it.
- **The guide stands out**: the User Guide window has its own colour now, with an edge, a strip and a lighter page, so
  it no longer blends into the app.
- **Smooth on a Micro level**: a big Smooth no longer leaves a diamond lattice of fine creases (after a big Flatten,
  for example).
- **Files with non-English names** open on Windows again: a model with a Japanese name, a folder in Cyrillic or
  Korean, an emoji in the name no longer closes SculptForge.

## Version 0.13.7

```features
date: 2026-11-17
tagline: Circle shapes for Mask, Select and Cut, Space slides a selection, exact slider values, a portable copy and Python scripting.
highlight: Circle and ellipse shapes for Mask, Select and Cut
highlight: Hold Space to slide a selection while you draw it
highlight: Type an exact value on any slider
highlight: A portable copy on a USB stick that carries your settings, brushes and library
highlight: Python scripting in the app
title: Circles for Mask, Select, Cut
line: Draw a circle or an ellipse from its centre to mask, select or cut a round area in one drag. Pick Circle Mask in the Mask tool (B), or Select Circle and Cut Circle in Tool > Cut.
image: images/wn-0137-circles.jpg
action: guide:masking.md
title: Slide a selection as you draw
line: Hold Space while you drag a rectangle, lasso or circle to move the whole shape, then let go to keep sizing it. It works for Mask, Select and Cut.
image: images/wn-0137-slide.jpg
action: guide:masking.md
title: Type any value on a slider
line: Double-click (or Ctrl+click) any slider or number, type the value and press Enter; Esc cancels. Now it works in every panel, the top bar and Brush Lab.
image: images/wn-0137-slider.jpg
action: guide:interface.md
title: Your setup on a USB stick
line: The Windows portable .zip keeps your settings, brushes and library in a folder next to the program, so your workbench follows you from PC to PC. Unzip it anywhere and run it.
image: images/wn-0137-usb.jpg
action: guide:installing.md#a-portable-copy-a-usb-stick
title: Script SculptForge in Python
line: Turn it on in Edit > Preferences > Scripts, then open the console and click Python: loops, conditions and every command, each run one undo step. Scripts are programs, so run only ones you trust.
image: images/wn-0137-python.jpg
action: guide:python.md
```

- **Brush thumbnails show the alpha**: a brush with an alpha shows it pressed into the ball in the brush's own stroke
  type (Dots, Drag Stamp, Drag Dot, Spray), in the shelf slot, the picker and the Library; right-click > **Regenerate
  thumbnail** makes it again.
- "**Circle shapes**: Circle Mask, Select Circle and Cut Circle draw a circle or ellipse from its centre. Shift keeps
  it round."
- **Portable copy on a USB stick**: the Windows portable .zip now keeps everything in a `data` folder next to the
  program (settings, brushes, library, layouts, hotkeys, My Panel, recent files, logs), so the folder carries your
  workbench between PCs. Requested by Lex.
- **Python scripting in the app**: turn it on in **Edit > Preferences > Scripts**, then the console's **Python** mode
  runs Python against the open scene (loops, conditions, every command), and `.py` files in your Scripts folder are
  listed under **File > Script**. Each line or script is one undo step. Scripts are programs: only run ones you trust.
- **Type an exact value on any slider**: double-click (or Ctrl+click, or double-tap with a pen) any slider or drag
  number in the panels, the top bar and Brush Lab, type the number and press Enter. Esc cancels, Tab goes to the next
  field.
- **Slide a selection while you draw it**: hold **Space** while dragging a Mask, Select or Cut rectangle or lasso to
  move the whole shape; let go of Space to keep sizing.
- **Menus close when you click away**: a left click or pen tap anywhere outside a right-click menu or drop-down list
  closes it, in any panel, and a click on the model only closes it (no stroke).
- **My Panel** takes an Alt+drag however it is open: from the **Edit** menu, in a tray, or in a window of its own
  (before, only when opened with its key).
- **Two-finger twist** now rolls the view with your fingers, is ignored under Turntable and the other rotation locks,
  and **Preferences > Input > Invert twist** flips it.

## Version 0.13.6

```features
date: 2026-11-17
tagline: Insert works on meshes with subdivision levels, heavy meshes no longer freeze after a stroke, and a benchmark anyone can run.
highlight: Insert works on a mesh with subdivision levels: the piece becomes a new Part and every level keeps its detail
highlight: Heavy meshes: Undo, Save or a new click right after a stroke no longer freezes the window
highlight: A public benchmark you can run in one command
title: Insert keeps every level
line: Add a horn, an ear or any shape to a mesh that has subdivision levels: it becomes its own Part and every level keeps its detail. Parts > Append > Insert on the model.
image: images/wn-0136-insert.jpg
action: guide:parts.md
title: No freeze after a heavy stroke
line: On a very dense mesh, Undo, Save or a click right after a stroke no longer freezes the window.
image: images/wn-0136-nofreeze.jpg
action: guide:sculpting.md
```

- **Benchmark scene pack**: download a pack of our own sculpts and run `sculptforge --benchmark-pack bench-pack --out
  results.json` on any computer; the result lists your hardware and the frame times, so computers can be compared.
- **Insert on a mesh with subdivision levels**: Append > Insert on the model no longer asks you to Freeze Levels
  first. The piece becomes a new Part beside the mesh, and every level keeps its detail. Requested by a member.
- **Windows installer**: a "Check for updates once a day" box (on by default) says what the check sends; the choice
  sets **Edit > Preferences > Updates**, which you can still change any time.
- **Scoop**: on Windows, `scoop install sculptforge` installs the portable build and `scoop update sculptforge` keeps
  it current (bucket: islandmed/scoop-sculptforge, see the install page).

## Version 0.13.5

```features
date: 2026-11-16
tagline: Safer plugins, and AI agents that can run a list of commands as one undo step.
highlight: Safer plugins: a plugin can no longer stop SculptForge or use up your memory without limit
highlight: AI agents can run a list of commands as one undo step that rolls back whole if one fails
highlight: AI agents can read the scene as plain numbers without changing it
title: Safer plugins
line: A plugin can no longer stop SculptForge or use up your memory, so trying one from a pack is safer. Plugins still have no access to your files or the network.
image: images/wn-0135-plugins.jpg
action: guide:packs-and-macros.md#plugins
```

- **Blender 5.3 supported**: the Blender bridge is tested on Blender 4.2 LTS, 5.2 and 5.3.
- **AI tools read the scene as data**: an AI agent connected to SculptForge now gets every result as structured
  numbers (triangles, bounds, Parts, undo depth, time) and can read the scene, its Parts and the undo history without
  a tool call.
- **Batch and checkpoints for AI agents**: an agent can run a list of commands as one undo step that rolls back whole
  if one fails, and name moments in the undo history to come back to.

## Version 0.13.4

```features
date: 2026-11-15
tagline: Saves on Windows retry instead of failing, and a short note from the members.
highlight: On Windows a save that meets a busy or read-only file retries instead of failing, and a save that still can't land names the file in the status bar
highlight: A short note from the members: once per version, a small card says SculptForge runs on its members; Not now closes it, and members never see it
highlight: Membership links in the app carry a small source tag, so we can see which one helps
title: Saves that don't give up
line: On Windows, a save that meets a busy or read-only file tries again instead of failing, and if it still can't save, the status bar names the file.
image: images/wn-0134-save.jpg
action: guide:projects.md
```

- **Saves that fail tell you**: if your settings, layout, brushes or recent projects can't be written, the status bar
  names the file instead of staying quiet.
- **Membership links say where they came from**: the in-app links to the membership page now carry a small source tag
  in the address, so we can see which one helps.
- **A short note from the members**: once per version, from your second start, a small card says SculptForge runs on
  its members; Not now closes it. Members never see it.

## Version 0.13.3

```features
date: 2026-11-15
tagline: Dynamic first strokes no longer freeze, and C picks colour from any Part.
highlight: Dynamic on a dense Part with a big brush no longer freezes the first stroke
highlight: Pick colour (C) picks from any Part under the pointer, and says why when it can't
highlight: A right drag that turned the view no longer opens the Quick Menu when you let go
```

- **Dynamic** on a dense Part with a big brush no longer freezes the first stroke: the surface under the brush is
  remeshed a bounded amount per dab and the view keeps drawing.
- **Pick colour (C)** now picks from any Part under the pointer, not only the selected one, and says why when it
  can't.
- **Right-drag to turn the view**: a right drag (or a pen's side button set to Right click) that turned the view never
  opens the Quick Menu when you let go, whatever the mouse, pen or driver reports.

## Version 0.13.2

```features
date: 2026-11-14
tagline: Turning the view with a pen's side button starts where the pen is, and the pen no longer gets stuck.
highlight: Turning the view with a pen's side button starts where the pen is, with no jump of the model
highlight: A side button let go, or a window change mid-drag, no longer leaves the pen stuck
highlight: After lifting the pen out of range or switching windows, the next stroke sculpts as it should
```

- **Pen side buttons**: turning the view with a pen's side button starts where the pen is, with no jump of the model,
  and a button or window change mid-drag no longer leaves the pen stuck.

## Version 0.13.1

```features
date: 2026-11-14
tagline: Long Tubes edit without crashing, and heavy Ropes and Braids stay in check.
highlight: Moving or resizing the points of a long Tube no longer closes the app
highlight: A Rope or Braid that would grow too heavy is drawn with longer edges instead of running away
highlight: A Tube edit that cannot be drawn keeps the last good shape, and autosave waits while a point is dragged
```

- **Tube point edits no longer crash**: moving or resizing the points of a long Tube (many points) closed the
  app; and a Rope or Braid that would be too heavy is drawn with longer edges instead of running away.

## Version 0.13.0

```features
date: 2026-11-13
tagline: Shadows and ambient occlusion in the PBR view, and say what you want in the F3 search.
highlight: Shadows and ambient occlusion in the PBR view: the key light casts shadows and creases darken, so form reads at a glance
highlight: Say what you want in the F3 search: type clay 40, mirror x or hide all but head and Enter does it
highlight: Start from an image, then make it yours: Recommended 3D models with their prices, and Tripo with your own key
```

- **Start from an image, then make it yours**: a **Recommended models** list in the Generate 3D window shows what each
  model costs per generation, what it is good at and a **Get a key** button. **Tripo v3.1** (about $0.20 a picture) is
  new, with your own key. A free model that is switched off is greyed out with the reason, and a paid service that is
  down falls back to the free models you have allowed instead of hanging.
- **Say what you want** (<kbd>F3</kbd>): type `clay 40`, `intensity 30`, `mirror x`, `remesh 200k` or `hide all but
  head` in the search and the first row shows what <kbd>Enter</kbd> will do. Typos are forgiven, every interface
  language works, <kbd>Up</kbd> brings back your last commands, and the result line shows the key.
- **Shadows and ambient occlusion in the view**: the key light casts shadows on the sculpt (the nose on the cheek, the
  brow over the eyes) and creases and hollows darken softly. **Material > Viewport Shading** (PBR) and **Preferences >
  Display > Shadows & AO**: on, off or Auto, with AO strength, AO softness and shadow softness.

## Version 0.12.16

```features
date: 2026-11-13
tagline: Pop-ups and the guide take colour by role, and sculpts with Micro detail show again in PBR shading.
highlight: Pop-ups and the guide take colour by role: tips, lessons, what's new, warnings and deletes each look their own, and Plain keeps the old look
highlight: Sculpts with Micro detail show again in PBR shading, however big the model
highlight: A thin shell keeps a clean surface while you orbit, without dark specks
```

- **Pop-up colours**: pop-ups now stand out from the panels, each kind in its own colour with an icon: tips blue, the
  welcome and the quick tour teal, What's New orange, warnings amber, deletes red. **Preferences > Interface > Look >
  Pop-up colours > Plain** keeps the old look. The User Guide's tips, notes and warnings get the same colours and
  icons, and each part of the guide has its own accent.
- **Micro levels in the PBR view**: a mesh with a micro level (Geometry > Micro) now draws in **Material > Viewport
  Shading > PBR**; before, it vanished and only the other Parts showed.

## Version 0.12.15

```features
date: 2026-11-13
tagline: Android tablet trays open again, and links on Linux open one browser window.
highlight: On Android tablets the trays open again: a narrow window holds one tray at a time, opened with a tap on its handle
highlight: On Linux, Support and other links open one browser window in your own environment, not a pile of crashing ones from the AppImage
highlight: Start a model from an image from an AI tool, the console or a script, then make it yours: it runs in the background with live status, and the window no longer freezes
```

- **Trays on tablets**: the Right Tray and the Left Tray open with one tap on their edge handle on tablets, held
  either way up.
- **Image to 3D no longer freezes the window** when an AI tool (or the console or a script) runs it: it works in the
  background, shows its progress in the status line, and the model replaces the scene when it arrives.

## Version 0.12.14

```features
date: 2026-11-13
tagline: Shelf slots keep your own brushes after a restart, and the welcome window fits a phone held sideways.
highlight: A bottom-shelf slot for one of your own brushes keeps its brush and key after a restart, whatever the name
highlight: On Android the welcome window on a phone held sideways fits the screen, scrolls with a swipe and closes with Back
highlight: On Android the model draws on phones and tablets whose driver lacks the multi-draw extension, and Help > Copy log is in the menu
```

- **Welcome on a phone**: held sideways, the welcome window fits the screen, keeps **Close** at its bottom and scrolls
  with a swipe. Android's Back button closes it (and the other cards that open by themselves).
- **Help > Copy log to clipboard** is in the Help menu now (it was only in the command search), for reports from a
  phone where the app's folder can't be opened.

## Version 0.12.13

```features
date: 2026-11-12
tagline: SculptForge now speaks Japanese, a human base mesh is ready to sculpt, and AI agents reach fine detail.
highlight: SculptForge now speaks Japanese, a machine translation of the whole interface, and native review is welcome
highlight: A sculpt-ready human base mesh, an athletic man in A-pose with clean quads and UVs, in File > New from Starter Mesh
highlight: AI agents connected over MCP reach fine detail such as pores and wrinkles
highlight: Masks on Micro levels hold, so Move, the Kelvin brushes and Detail Clone leave masked areas alone
highlight: Windows laptops with two graphics chips start on the faster one, and the Clay live preview matches the final stroke
highlight: A sculpt-ready human base mesh
highlight: Japanese interface
highlight: AI agents sculpt down to pores and wrinkles
```

- **Human (male, A-pose)** starter mesh: an athletic adult man, 180 cm, clean quads with edge loops at the eyes, mouth
  and joints, UVs, ready to sculpt (**File > New from Starter Mesh**). Built from the CC0 MakeHuman base mesh and
  shape targets.
- **Japanese**: the whole interface in Japanese, from **Edit > Preferences > Interface > Language**; computers set to
  Japanese start in it. A first translation: **native review wanted**, tell us what reads wrong in #testers or an
  issue.
- **AI agents reach fine detail**: an AI tool connected over MCP now gets a step-by-step route to finished detail (how
  dense the mesh must be at each stage, brush sizes), **detail_pass** for pores, skin, wrinkles, scales and scars over
  a region in one undo step, detail presets for strokes (Detail Crease, Detail Wrinkle, Detail Pores...) and
  **view_closeup** to look at one spot up close.
- **Clay:** the live stroke preview now matches the final result (it was drawn too strong).
- **Masks on Micro levels** now hold: Move no longer pushes masked areas, and the Kelvin brushes and Detail Clone
  leave a masked Micro level alone where the mask is.
- **Paint across subdivision levels**: a paint stroke on a lower level blends into the finer detail above it at the
  stroke's strength. Fine dots and edges the stroke did not touch keep their exact colour (no more black dots or pale
  halos).
- **A brush on your shelf stays on your shelf**: rename the brush, sort its file into a folder, or change its name in
  the file, and the shelf slot still finds it.
- **Customize Shelves**: Guide Strength, Target Quads (Remesh) and Level (Geometry) can be dragged onto a shelf with
  Ctrl+Alt+drag, like Voxel Resolution.

## Version 0.12.12

```features
date: 2026-11-12
tagline: The user guide is redesigned, with new pictures, and big Clay strokes no longer ring.
highlight: The user guide is redesigned, with new pictures, an In short box on every chapter and menu paths as chips
highlight: 25 guide pictures are re-taken on the current version and the home page demo clips are re-recorded
highlight: The Voxel Resolution slider can be dragged onto a shelf in Customize Shelves and stays there (#191)
highlight: Big Clay strokes leave one even band, not a row of rings, and symmetry near the mirror plane matches (#196)
highlight: Proof mode runs the standard strokes on a 104 million triangle head, and the Performance guide shows measured times
```

- **A friendlier User Guide**: every chapter opens with a picture and an "In short" box, menu paths show as chips, and
  the Welcome page is a grid of places to start. **Help > User Guide** (Shift+F1).
- **Clay on big brushes** leaves one even band, not a row of ring edges along the stroke.
- **Customize Shelves**: the Voxel Resolution slider can be dragged from the Remesh palette onto a shelf
  (Ctrl+Alt+drag) and stays there.

## Version 0.12.11

```features
date: 2026-11-12
tagline: Braid is round woven strands, the start-up splash shows on every start, and the brushes tear and fold less.
highlight: Braid is round woven strands with a Spread from loose to tight, and Turn, Twist and Spin work as before
highlight: The start-up splash shows on every start, works on Wayland and floats centred on Hyprland and Omarchy
highlight: Inflate over a Crease no longer tears the surface (#194)
highlight: Palette Knife and Nudge no longer fold the surface (#198, #199)
highlight: The Undo memory budget follows free memory, shown live in Preferences > Performance (#202)
```

- **Nudge and Palette Knife fold the surface less**: a second stroke across a dragged area leaves fewer creases, and
  Nudge's two halves agree under symmetry.
- **Startup splash on every start**: the logo and version now show at every start for at least half a second, centred,
  then fade into the main window, and it now shows on Wayland, where it never appeared. **Preferences > Interface >
  Show startup splash** turns it off for an instant start.
- **Inflate over a Crease groove**: stacked Crease and Inflate strokes no longer tear needles and streaks into a
  divided mesh.

## Version 0.12.10

```features
date: 2026-11-11
tagline: Mouse orbit speed, plus exact symmetry for textured brushes and a cleaner Crisp Flatten.
highlight: Mouse orbit speed: Preferences > Input slows the mouse or trackpad turn (0.1x to 2x) if the view spins too fast (thanks hullalmiah on Discord)
highlight: Symmetry with textured brushes: Dragon Scales, Skin Pores, Wood Grain and other stamp brushes mirror exactly under X symmetry (#197)
highlight: Crisp Flatten only cuts: it never adds clay, and pen pressure no longer changes how deep it cuts (thanks Hameron on Discord)
highlight: Two-key shortcuts also work with both keys pressed together, and brush Size keeps its value at the canvas edge
```

- **Crisp Flatten** only cuts now: it lowers what is above its plane and never raises or adds clay, and the edges of
  its facets are clean; pen pressure no longer changes how deep it cuts.
- **Mouse orbit speed** in **Preferences > Input**: slow the mouse or trackpad turn down (0.1x to 2x) if the view
  spins too fast.
- **Symmetry with textured brushes**: Dragon Scales, Skin Pores, Wood Grain and the other textured and turning-stamp
  brushes now sculpt the same pattern on both sides of X symmetry.

## Version 0.12.9

```features
date: 2026-11-11
tagline: Brush Size and Intensity follow the mouse, and Undo is faster on dense models.
highlight: Brush Size and Intensity follow the mouse: press S or F (or U, Shift+F), move sideways and the value changes live
highlight: A click elsewhere after moving keeps the new Size or Intensity
highlight: Faster Undo and Redo of a stroke on dense models of several million triangles (#181)
```

- **Faster Undo and Redo on dense models**: Ctrl+Z / Ctrl+Shift+Z of a brush stroke on a model of several million
  triangles no longer stalls for half a second; it takes a few milliseconds. Thanks @TheLycanFenrir and @Devon0209
  (#181).

## Version 0.12.8

```features
date: 2026-11-11
tagline: Reference images: your front and side drawings in the view while you sculpt; SculptForge should start again on Linux NVIDIA; two-key shortcuts.
highlight: Reference images: your front and side drawings in the view while you sculpt (idea by Oslen on Discord)
highlight: Start-up fix: SculptForge should start again on Linux NVIDIA drivers where 0.12.5 to 0.12.7 stopped with a shader error (#192)
highlight: Two-key shortcuts: bind an action to two keys in a row, like A then S (requested by Artizmo on Discord)
highlight: Shortcuts with two keys in a row
highlight: Reference images to sculpt against
```

- **Two-key shortcuts**: bind an action to two different keys in a row, like A then S (**Edit > Preferences >
  Hotkeys**, the small button beside a key).
- **Reference images**: **View > Reference images** keeps pictures in the view while you sculpt: behind the model, or
  as planes at its front, side or top that turn with the view. **Front + side...** sets up a character's two drawings
  in one go. They never take strokes and stay out of renders unless you ask.
- **Start-up fix**: SculptForge should start again on graphics drivers where 0.12.5 and 0.12.6 stopped with "Shader
  compile error".
- **A fast mouse or trackpad stroke right after a pen stroke** keeps its whole line.

## Version 0.12.7

```features
date: 2026-11-11
tagline: Booleans between Parts, Gaussian splats with Blender, and a panel of your own.
highlight: Booleans between Parts: Add, Subtract or Intersect from Tool > Parts, with a live preview
highlight: Gaussian splats both ways with Blender 5.3 through the Blender bridge
highlight: Crisp Flatten, Smooth Peaks, an alpha pool with jitter, and Shift and Ctrl brushes (thanks _tfx on Discord)
highlight: My Panel: a panel of your own, built by Alt-dragging buttons and sections (requested by Hameron)
highlight: Faster Undo after a remesh on dense meshes, and a Threads value above 16 now applies (#181, #184)
highlight: Alpha pool and jitter for non-repeating detail
highlight: Crisp Flatten: hard planes with a sharp edge
highlight: Warnings before destructive operations
highlight: Put any brush on Shift or Ctrl
highlight: Orbit around the point under the pointer
highlight: Exact Booleans between Parts, with a live preview
highlight: My Panel, a panel you build from your own buttons and sections
highlight: Smooth Peaks brush
highlight: Repeat a Part along a curve, real braids and springs
```

- "**Alpha pool and jitter**: **Sculpt > Alpha** has **Scale jitter** and **Position jitter**, and right-clicking an
  alpha or a folder of images in the Library gives **Add to alpha pool** / **Use folder as alpha pool**: each dab
  takes a random alpha, for wood grain and scans that never repeat. Three procedural wood grains are included.
  Requested by a member."
- **Splats with Blender**: with the Blender add-on and Blender 5.3, Gaussian splats go to Blender and back with one
  click, view-dependent colour and placement kept. **File > Export > Gaussian Splats (.ply)** in Blender saves them
  (Blender can't), and a dropped `.splat` file imports there.
- **Crisp Flatten** (Hard Surface pack; thanks _tfx on Discord): flattens to the plane the stroke starts on with a
  clean, sharp edge instead of a soft fade, for hard planes and crisp bevels. In Brush Lab, any custom brush can use
  the new **Lock plane** and **Crisp edge** options.
- **More warnings before levels go**: Delete Masked, Remove Hidden, Split, Mirror, Make Symmetric and Merge by
  Distance ask before they drop a Part's subdivision levels.
- **Shift and Ctrl brushes**: **Shift+click** a brush on the bottom shelf (Trim, Flatten...) and holding Shift sculpts
  with it instead of Smooth; **Ctrl+click** one and holding Ctrl sculpts with it instead of masking. Your main brush
  stays.
- **Orbit around the pointer**: Preferences > Input. A rotation that starts over the model turns the view about the
  point under the pointer, and zooms after it work at that depth. On for new installs; turn it on there if you used
  SculptForge before (thanks dm4nd on Discord).
- **Booleans between Parts**: in **Tool > Parts**, click the mark in a Part's row for **Add**, **Subtract** or
  **Intersect**; the view shows the result live, and **Make Boolean Mesh** turns it into a new Part (the sources stay,
  hidden). Exact and watertight, with face groups, vertex paint and UVs kept.
- "**My Panel** (Edit menu): a panel of your own. Hold Alt and drag any button or whole section from any palette into
  it, then keep it in a tray or press F4 to open it at the cursor."
- "**Smooth Peaks brush**: a new brush in the Smooth family that only lowers the high points, the parts that stick out
  above the surrounding surface, and leaves the hollows alone. Shift-smooth is unchanged. Requested by ABHITAR."
- **Tube**: Braid now weaves over and under, Rope and Braid take 1 to 8 **Strands** (one is a spring), and **Repeat
  along curve** lays copies of another Part along a tube or curve (chain links, beads, scales).
- **A leaner Welcome** (Help > Welcome): the 10-minute lesson and the quick tour side by side, shorter AI and
  membership lines, and a row of small icons for Discord, GitHub, X, Bluesky, Instagram and Facebook (also in Help >
  About).
- The layout now saves itself. Customize Shelves edits, trays and palettes are written a couple of seconds after you
  change them and when you quit, so a restart or a crash no longer loses them. **Save Layout** now marks the layout
  that **Revert to Saved Layout** returns to.
- **SpaceMouse** (macOS, Windows): a SpaceMouse that 3Dconnexion's driver was holding when SculptForge started should
  be picked up on its own once the driver lets go, no unplugging needed.
- **More threads, for real**: a **Threads** value above 16 (Preferences > Performance) now reaches the brushes and the
  remesher after a restart.
- **Faster Undo after a remesh**: undoing or redoing a Voxel Remesh (or another whole-model step) on a very dense
  model no longer stops for a second while the model's search tree is rebuilt. Thanks @TheLycanFenrir and @Devon0209
  (#181).

## Version 0.12.6

```features
date: 2026-11-11
tagline: Pan and zoom keys work again, layouts revert safely, and garments drape on a body.
highlight: Pan and zoom keys work again: a tap nudges the view, holding glides (thanks Artizmo on Discord)
highlight: Revert to Saved Layout should no longer crash, and the previous autosave is kept (thanks phoenix and raffaele_3d_design)
highlight: Vertex paint keeps its detail across subdivision levels (thanks masterfull95 on Discord)
highlight: Drape a garment on a body in Tool > Garments, with a steadier cloth rest
highlight: Save Visible Parts As and a Mask colour preference
highlight: Save only the visible Parts
highlight: Featured creator card in the Welcome window
```

- **Drape a garment on a body**: in **Tool > Garments**, click the body once for each panel, press **Drape** and watch
  the pattern sew itself shut and settle, then **Convert to Part** to sculpt it (UVs from the flat pattern).
- "**Save Visible Parts As**: **File > Save Visible Parts As...** writes a copy of the project with only the Parts you
  can see, keeping their materials, layers and the scene's cameras and settings. The open project is untouched."
- **Featured creator**: the Welcome window (Help > Welcome) shows one video by an artist who made something about
  SculptForge, with its picture, title and a **Watch** button that opens it in your browser. The small x hides that
  video. It comes with the daily update check, so it is off with **Preferences > Updates > Check for updates** and
  when you are offline.
- **Alt+click a Part** finds thin and far Parts: a click a few points off the Part counts, and a trackpad click that
  wobbles is still a click.
- **Projects with no models** open: a project saved without any Parts loads as an empty scene, with its settings,
  lights, cameras and views.
- **Pan and zoom keys work again**: Pan left / right / up / down and Zoom in / out (on their own keys or rebound) move
  the view again; a tap nudges it, holding glides.
- **Revert to Saved Layout** should no longer crash (it, Reset Layout and Import Interface now run between frames), a
  colour picker or tile taken off a shelf can be put back (**Preferences > Saving & Layouts**), and there is always a
  way out of a broken layout: **Reset Layout** and `--reset-layout`.
- **Mask colour**: **Edit > Preferences > Interface > Mask colour** picks the colour masked areas show.
- **Vertex paint keeps its detail across subdivision levels**: paint a stroke at a low level and it blends over the
  finer colour above instead of replacing it.

## Version 0.12.5

```features
date: 2026-11-10
tagline: Rgb colours Sub strokes, your brushes are safer, and the pan keys glide.
highlight: Rgb lays colour on Sub strokes too, for every brush and stroke type
highlight: Brushes you made are safer: a missing bottom-shelf brush shows a mark and comes back from its backup (thanks rand_gogh)
highlight: Holding the pan and zoom keys glides smoothly at any frame rate (requested by Artizmo on Discord)
highlight: Thread counts above 16 set in Preferences > Performance apply at the next start (#184)
highlight: A startup splash shows the bust and version while SculptForge starts
```

- **Startup splash**: while SculptForge takes a moment to start, the bust, wordmark and version show on the dark
  background, and the main window appears once it is ready (no empty window first). A quick start shows nothing.
  **Preferences > Interface > Show startup splash** turns it off.
- **Smooth pan and zoom keys**: holding Pan left/right/up/down or Zoom in/out now glides: it eases in over a tenth of
  a second, moves at the same speed at any frame rate and eases out when you let go, instead of a jump and a pause.
  Requested by Artizmo on Discord.
- **Member sign-in says what happened**: after you enter the code on GitHub, **Preferences > Updates > Member builds**
  now tells you the result: signed in with member builds on, signed in but not on the member list yet (or an
  invitation still waiting, with a button to the invitations page), declined, or the code ran out.
- **Rgb** now lays colour on Sub strokes too, for every brush and stroke type.
- **Brushes you made are safer**: a brush file that can't be read is kept and comes back from its backup; a
  bottom-shelf slot whose brush is missing shows a "missing" mark instead of a brush that looks usable.
- **Threads above 16**: a thread count you set in **Preferences > Performance** (up to every thread your computer has)
  now applies at the next start; the default stays at 16.

## Version 0.12.4

```features
date: 2026-11-10
tagline: Shortcuts ask before they take a key, and Front faces only shows when it is on.
highlight: Shortcuts ask before they take a key another action uses (requested by Artizmo on Discord)
highlight: Pan and zoom from the keyboard: Ctrl+Numpad 4, 6, 8, 2 and Zoom in/out keep moving while held
highlight: Front faces only shows a tag by the brush cursor and a Turn off button (thanks rand_gogh)
```

- **Shortcuts ask before they take a key**: press a key that another action already uses and a box names that
  action, with **Replace** (Enter) and **Cancel** (Esc); a changed shortcut has a reset arrow in **Preferences >
  Hotkeys**. Requested by Artizmo on Discord.
- **Pan and zoom keys**: Pan left, right, up and down (Ctrl+Numpad 4, 6, 8, 2) step on a press and keep moving while
  held, like Zoom in and Zoom out; **Preferences > Input > Pan and zoom key speed** sets how fast.
- **Front faces only** now shows when it is on: a small tag by the brush cursor and a line at the top of the Brush
  palette, with a button to turn it off.

## Version 0.12.3

```features
date: 2026-11-10
tagline: Your language from the first start, and Slide Stamp turns as you slide.
highlight: The interface starts in your language (Spanish, Traditional or Simplified Chinese)
highlight: Hold Shift to turn a Slide Stamp as you slide it (thanks @Devon0209)
highlight: The welcome has a Language row with all four languages, each in its own script
```

- **Your language on the first start**: if your computer is in Spanish, Traditional Chinese or Simplified Chinese,
  SculptForge starts in it, with a note to change it. Any other language starts in English and the welcome has a
  **Language** row with all four, each in its own script.
- **Turn a Slide Stamp as you slide it**: hold **Shift** while dragging a Slide Stamp and the alpha turns toward the
  cursor instead of the stamp moving; let go and it slides on with that turn. Thanks @Devon0209 (#175).

## Version 0.12.2

```features
date: 2026-11-10
tagline: Curves and rope tubes, a Wood brush pack, an Unlit view, and origin tools.
highlight: Curves, and rope, braid and sleeve tubes (requested by Hameron)
highlight: A Wood brush pack (requested by Hameron)
highlight: Shift smoothing keeps Smooth's own Intensity in every stroke type (thanks @nekirk11)
highlight: Unlit view on Alt+L (thanks @nagdav853); Center on origin and Drop to floor in the Gizmo panel
```

- **Curves**: **Tool > Tube > Result > Curve** draws a guide line on or over the model; **Resample** sets its point
  count exactly and **Tube from curve** turns it into a tube. New tube profiles **Rope**, **Braid** and **Sleeve**,
  and **Twist**, **Spin** and **Spread** sliders. Requested by Hameron.
- **Wood brush pack**: ten brushes and six alphas for weathered grain, splinters, cracks, knots, end-grain rings and
  plank seams (**Sculpt > Brush**, pack **Wood**). Requested by Hameron.
- **Unlit view** (Render menu, <kbd>Alt</kbd>+<kbd>L</kbd>): shows the base colour alone, with no lighting, so painted
  colour reads exactly as stored. Thanks @nagdav853.
- **Center on origin, Drop to floor**: two buttons in the Gizmo panel put the Part's bounding-box centre on 0,0,0 or
  rest it on the floor, in one undo step. With the Classic sculpting keys, **F** frames the active Part and **F**
  twice quickly frames the whole scene.
- **Shift smoothing keeps Smooth's own Intensity** in every stroke type, Drag Stamp too, from the first dab. Thanks
  @nekirk11.
- **Stencil**: Adjust, Tile and Remove are back in **Sculpt > Alpha > Stencil** in the SculptForge layout. Thanks
  MasterFULL on Discord.
- **Drape**: sleeves no longer jitter once the cloth is at rest.
- **Customize Shelves**: every button and value field can be moved with Ctrl+Alt+drag, including greyed-out options
  and the Size, Intensity and Detail fields.

## Version 0.12.1

```features
date: 2026-11-09
tagline: Panels on your second monitor, Voxel Remesh up to 4096, Forge Spheres in one mode, and a Find Problems that finishes the job.
highlight: Palettes, the User Guide and Controls on your second monitor (requested by Richard Throgmorton (MakIt3D), our first Founding Member)
highlight: Voxel Remesh up to 4096, with a live triangle estimate (thanks foirgairwolf on Discord)
highlight: Forge Spheres: draw, move and resize without switching modes (thanks @tristratos)
highlight: Find Problems: Fix all repairs messy meshes completely and says what it couldn't fix (thanks foirgairwolf on Discord)
highlight: Drape settles in tight folds instead of twitching, and Clay, Flatten and Trim on micro levels avoid stretched triangles
```

- **Panels in their own windows**: every palette has a new **Open in its own window** icon in its header, and the
  **User Guide** and **Controls** have one in their toolbar. Drag that window to your second monitor or pen display;
  it opens there again next time. Close it (or **Back in the main window**) to bring the panel back. Requested by
  Richard Throgmorton (MakIt3D), our first Founding Member.
- **Solo** (Tool > Parts) puts back exactly the Parts that were shown before it: a Part you had hidden stays hidden.
  Thanks MasterFULL on Discord.
- **Voxel Remesh up to 4096**: the **Tool > Remesh** Resolution slider now goes to 4096 (two thirds of it still covers
  32-512), the line under it estimates the triangles it makes, and above 512 it asks once and never starts a remesh
  that won't fit in the free memory. A sculpted head remeshes at 1024 into about 5.6 million triangles in about 3 s.
  Thanks foirgairwolf on Discord.
- **Forge Spheres in one mode**: in **Tool > Forge Spheres > Draw**, click a sphere to grow a new one, drag it to
  move it, drag near its edge to resize it; the cursor and a small tag say which. Each drag is one undo step. Thanks
  @tristratos.
- **Find Problems > Fix all** repairs messy meshes (a rough remesh, solids touching along an edge) completely, and
  anything it can't fix is listed under **Not fixed**, with why. The inner wall of a hollow is no longer counted as
  flipped. Thanks foirgairwolf on Discord.
- **Drape** settles where it used to keep twitching: cloth pressed into an armpit or the inside of an elbow stays put,
  and sewn seams no longer pull the cloth through the body while they close.
- **Micro levels**: Clay, Clay Block, Flatten and Trim keep big moves from stretching triangles; ordinary strokes
  look and feel the same.
- **Focus Detail in projects**: a streamed level saves and reopens with its full detail, and bake, displacement
  export, surface noise and copies use it too. Linux and macOS for now.
- **Big stamps on curved surfaces**: Drag Stamp, Slide Stamp and every alpha brush now cover their whole footprint on
  a curved surface, with no untouched gaps. Thanks @Devon0209 (#174).
- **Remesh asks before dropping levels**: Voxel Remesh, Quad Remesh and Decimate say how many subdivision levels they
  would drop, with **Freeze Levels**, **Proceed** or **Cancel**. Thanks @TheLycanFenrir (#173).
- **Keyboard and mouse** guide: Option is Alt on macOS, and how to make Option Alt and Cmd Ctrl when the Windows
  version runs under CrossOver or Wine on a Mac. Thanks @fenixpoints.
- **Find Problems**: **Fix all** now repairs messy meshes (a rough remesh, touching solids) completely, and anything
  it can't fix is listed under **Not fixed**, with why.

## Version 0.12.0

```features
date: 2026-11-08
tagline: Garments and cloth, sandboxed plugins, a Tool palette in the order you work, and cleaner cuts and creases.
highlight: Garments and cloth: real-size sewing patterns (millimetres, curves, notches, grain line, seam allowance) from 8 templates at your sizes, sewn with matched seam lengths; print at home at real size (PDF/SVG pages) or export DXF for cutters; plus a Cloth brush and Drape for folds on any mesh. For cosplay, costume and textile work
highlight: Plugins: install sandboxed add-ons from packs (deformers and generators; no file or network access) (thanks @bribblej-web, #20)
highlight: The Tool palette in the order you work: Reshape gathers Size and the Stack, Mirror moves to Geometry > Symmetry, and Texture Image and Viewport Look say what they do (thanks foirgairwolf on Discord)
highlight: Cleaner cuts and creases: crease edges (select them by angle too) and they stay sharp when you add levels (thanks @NicTanghe on GitHub, #108, and _tfx on Discord); cut caps are even triangles instead of thin slivers (thanks dm4nd on Discord)
highlight: Tube shapes: round, square, triangle or ribbon profiles with taper that follow the surface, and any brush, tool or Esc leaves Draw Tube (thanks GABO on Discord); pose every Part at once (thanks @ABHITAR)
highlight: Each online AI service asks once before anything is sent
highlight: Cloth brush: folds that behave like fabric
highlight: Creased edges stay sharp as you add levels
highlight: Select edges by angle, loop or click
highlight: Sewing patterns from your measurements, printed at home
highlight: Generate 3D: pick the best of three, then one click to a clean sculpting base
highlight: Pose a whole character at once
highlight: Tube: square, triangle and ribbon shapes, tapers, fewer points (thanks GABO on Discord)
highlight: One-click Turntable, Ortho, Floor and Flat
highlight: Cut caps are clean, even triangles instead of thin slivers (thanks dm4nd on Discord)
highlight: Quad Remesh up to 2.3x faster
title: Garments and cloth
line: Real-size sewing patterns from 8 templates at your sizes, printed at home or exported as DXF; Cloth brush and Drape.
image: images/wn-0120-garments.jpg
action: guide:garments.md
title: Plugins
line: Packs can bring sandboxed plugins: deformers and generators with no file, network or system access.
image: images/wn-0120-plugins.jpg
action: guide:packs-and-macros.md#plugins
title: Pose all Parts
line: Pose every visible Part at once on one light Pose Mesh; Apply gives each Part the pose at full resolution.
image: images/wn-0120-pose.jpg
action: guide:parts.md#pose-all-parts
title: Tube shapes
line: Round, square or ribbon cross-sections, with a taper at either end of the tube.
image: images/wn-0120-tube.jpg
action: guide:tube.md#shape-cross-section-and-taper
title: Edge creases
line: Crease edges (select them by angle too) and they stay sharp when you add levels.
image: images/wn-0120-crease.jpg
action: guide:edges.md#creases
```

- **Nothing leaves without your OK**: the first time AI Brush or Generate 3D would send anything to a service on
  someone else's computer, the panel says what is sent, to which address and who pays, and waits for **Allow** (once
  per service). **Use local instead** switches to a model running on this computer. Revoke any service in **Edit >
  Preferences > AI > Online AI services**.
- **Cloth brush**: drag the surface like fabric and it folds where it bunches up; **Sculpt > Brush > Cloth** sets
  Drag, Push, Settle, Grab, Expand, Pinch or Inflate, the fabric (Silk, Cotton, Denim, Leather), gravity reach, Soft
  body and Self-collision. It rests on other Parts and the mask pins it.
- **Drape**: **Tool > Drape** drops the active Part as cloth onto the other Parts (a sheet over a chair, a shirt over
  a body), live, with Silk, Cotton, Denim or Leather; the mask pins it; at rest it is one undo step.
- **Edge creases** (**Tool > Geometry > Edges**): give the selected edges a crease from 0 to 1 with **Crease**, or
  remove it with **Uncrease**, and Add Level keeps them sharp: hard rims, panel lines and corners on a smooth
  subdivided model (#108).
- **Edges mode** (**Tool > Geometry > Edges**): select edges of the base level on the model (click, Shift adds, Ctrl
  removes, double-click takes the edge loop), every hard edge at once with **Select by Angle**, open borders, Grow and
  Shrink. The first step towards edge creases for subdivision (#108).
- **Templates and Print in the Pattern window** (Tool > Garments): pick a garment at your sizes, edit the size chart,
  add garments side by side for an outfit, and print the pattern on A4 or Letter with a live page count.
- **Garment templates and home printing**: trousers, straight and A-line skirts, a hoodie with hood and kangaroo
  pocket, a dress, a hooded cloak and gloves, drawn at real size from a size chart you type in once (`garment_size`,
  `garment_new template=...`, `add=true` for an outfit). `garment_export path=x.pdf` prints any pattern on A4 or
  Letter pages with trim lines, matching triangles, page names and a 50 mm check square; mirrored pieces print once,
  marked "cut 2". Guide: [Garments](garments.md).
- **Generate for form, remesh for topology**: **Generate 3D** gives you 1-3 candidates to compare by silhouette; pick
  one, then **Use as sculpting base** remeshes it into clean, even topology and keeps the detailed original as a
  hidden reference. Bring your own key to use your own provider and model at no markup.
- **A cleaner gizmo**: in **All** (Shift+W) each axis is a thin line with its scale ball and its move arrow, well
  inside the rings, and rings seen edge-on fade away from the centre. Move and Scale use the same arrows and balls.
  Design by fenix on Discord (@fenixpoints).
- **Esc** (or picking a brush) now leaves Move, Scale, Rotate and All, so the next stroke sculpts again.
- **Pose all Parts**: **Tool > Parts > Pose all Parts** merges every visible Part into one light Pose Mesh; pose it
  with the Gizmo and masks, then **Apply Pose** gives every Part the pose at full resolution, as one undo step.
  Requested by @ABHITAR.
- **Tube shapes**: **Tool > Tube > Shape** draws square, triangular and flat ribbon tubes as well as round ones,
  turned and tapered to a point at either end, and changes them after drawing. **Point spacing** draws with fewer
  points, and **Simplify** takes points out of a tube you already drew.
- **View toggles on the right shelf**: **Turn** (turntable), **Ortho**, **Floor** and **Flat** buttons under Rotate
  and Paint switch the rotation style, the projection, the floor grid and the shading in one click, lit while on.
- **Live brush ring on the Size slider**: dragging **Size** shows the brush ring on the model at the new size, fading
  out when you let go.
- **Plugins**: packs can now bring sandboxed plugins: deformers that reshape the active Part and generators that add a
  new Part. Open one from **Tool > Reshape > Plugins**: its settings, **Apply**, and **Stop** while it runs. A plugin
  sees only a copy of the mesh: no files, network or system access, with time and memory limits.
- **Cut** caps and walls come out as clean, even triangles about the size of the mesh's own, ready to sculpt without a
  remesh.
- **Tidier Reshape panel** (thanks foirgairwolf on Discord): **Tool > Reshape** reads top to bottom as Size, then the
  Stack. Polish, Relax, Smooth and Balloon are now steps in Tool > Reshape > Stack (Add step > Surface); their menu
  items and keys still run them at 50.
- **Sharper text on Retina and 5K screens**: text and icons are drawn at the display's full resolution, and
  **Preferences > Interface > UI scale** has finer steps (**110%**, **115%**, **135%**) and goes to **250%** and
  **300%** for large high-resolution monitors.
- **The Tool palette in the order you work**: Parts, then shaping (Geometry, Remesh, **Reshape**, Cut, Layers),
  masking and groups, painting (Paint Layers, **Texture Image**), then Bake and Export, with **Viewport Look** last.
  **Reshape** lists Smooth, Relax, Polish and Balloon from gentlest to strongest, and **Mirror** now sits beside
  **Make Symmetric** in **Tool > Geometry > Symmetry**. Extract's button is **Make Shell**, the mesh check is **Find
  Problems**, and **Edit > Preferences > Saving & Layouts** holds Save Layout, Reset and Export / Import Interface.
  Shortcuts, shelves, scripts, saved layouts and files are unchanged, and the command search (F3) still finds each one
  by its old name.
- **Masked only** in **Tool > Geometry > Merge by Distance**: weld just the masked points, for example one seam, and
  leave the rest of the Part alone.
- **Hidden faces**: Quad Remesh, Voxel Remesh, Decimate and Merge by Distance ask first when part of the Part is
  hidden, with **Unhide and continue** or **Cancel**.
- **Paint Intensity**: in Paint mode the **Intensity** slider (top bar, Draw palette, Quick Menu, U) sets how strongly
  the paint colours, for every stroke type, with or without an alpha.
- **Quad Remesh on pointed parts**: **Tool > Geometry > Quad Remesh** on a thin part with a sharp tip (a horn, a claw,
  a blade) no longer tangles along its length, and the quads now end on the point. Thanks Oslen on Discord for the
  report.
- **Starter meshes**: the Human Head's neck ends in a clean, even rim (no more two spikes under the jaw), and the
  Stylised Head, Bust, Torso, Hand and Ear have clean open edges too.
- **The tier card puts itself away**: **Got it**, its new close button, Esc or Enter dismiss the "Tuned for your
  machine" card on the first press, and it stays away, also on laptops with two graphics cards.
- **Tube and Insert let go**: picking any brush or tool (**Draw**, **Move**, **Scale**, **Rotate**), or pressing
  **Esc**, now ends **Draw Tube** and **Parts > Append > Insert on the model**; the status bar says how.
- **Pen pressure on Linux**: Wayland pens keep their pressure through the whole stroke, the eraser end works on
  Wayland, and **Edit > Preferences > Tablet > Troubleshooting details** shows what the pen sends, with **Copy
  details** for a bug report (and **Classic pen timing**, should pressure feel worse with your tablet).
- **Faster remeshing**: **Tool > Geometry > Quad Remesh** at the defaults is up to 2.3 times faster (a 1,000-triangle
  sculpt: 1.24 s before, 0.54 s now on our floor-tier laptop), and **Voxel Remesh** on a 10 million triangle sculpt
  takes 1.6 s instead of 4.0 s. The quality is the same. Thanks factoberplay on YouTube for the report.

## Version 0.11.16

```features
date: 2026-11-07
tagline: One gizmo for move, rotate and scale, symmetric cuts, and clearer labels.
highlight: Gizmo All: one gizmo with move, rotate and scale handles at once, on Shift+W (thanks fenix on Discord, @fenixpoints)
highlight: Cut with symmetry cuts both sides alike, and Blender keys get Ctrl+Shift cut shapes and Alt+Q to pick a Part (thanks dm4nd on Discord)
highlight: Split can keep the original: copy hidden, masked or unmasked areas into a new Part and leave the source as it is (thanks _tfx on Discord)
highlight: Tool > Geometry is reorganised by task (Levels, Micro Detail, Resolution, Cleanup, Symmetry) with clearer names, Extract reads Thickness, Edge Smooth, Both Sides, Corners and Border, and popups are fully opaque
highlight: macOS: SculptForge > Preferences... in the app menu opens Preferences (thanks @fenixpoints)
```

- **Gizmo, All**: **Shift+W** (or **All** beside Rotate) puts move, rotate and scale handles on one gizmo: arrows and
  squares inside the rings, boxes past them to stretch, four outer tabs to scale evenly.
- **Keep original** for **Tool > Parts > Split**: tick it and Hidden, Masked or Unmasked copy those triangles into a
  new Part, leaving the source Part as it is.
- **Cut** with symmetry cuts both sides alike, also across the middle, and its caps stay closed for the next cut.
- **Blender keys**: Ctrl+Shift hides and cuts again, and Ctrl+Shift+click on the brush tile (or Ctrl+Shift+B) offers
  the Cut shapes.
- **Extract labels in full**: **Tool > Parts > Extract** reads **Thickness**, **Edge Smooth**, **Both Sides**,
  **Corners** and **Border**, and in a narrow tray (a small window, 150% or 200%) the controls move onto their own
  rows instead of cutting words off.
- **Tool > Geometry, grouped by what you do**: **Levels** (the **Level** slider, **Lower / Higher Level**, **Add
  Level** with **Smooth**, **Rebuild Lower Levels**, then **Remove Below / Remove Above**), **Micro Detail**,
  **Resolution** (Decimate, Quad Remesh, Subdivide), **Cleanup** (**Fill Holes**, Merge by Distance, Find Problems) and
  **Symmetry** (**Make Symmetric**). Quad Remesh controls say what they do too (**Target Quads**, **50% / 100% /
  200%**, **Size Variation**, **Follow Face Groups**, **Keep Hard Edges**, **Guide Strength**), and **Remove Hidden**
  in Tool > Visibility. Shortcuts, shelves, scripts and saved files are unchanged, and the command search (F3) still
  finds each control by the words it had before.
- **macOS**: **SculptForge > Preferences...** in the app menu opens Preferences (it was greyed out).
- **Opaque popups**: menus, popups, tooltips and windows no longer let the interface behind them show through (it was
  easy to see at 200% scale), in every look and colour scheme.

## Version 0.11.15

```features
date: 2026-11-07
tagline: Micro sculpting fixed, a 3D tube pen, and tools for tidy Parts.
highlight: Fixed: big Clay strokes on Micro levels could break the surface into shards (since 0.11.10); Micro sculpting is back to 0.11.9's speed
highlight: Tube: draw clay tubes in the air like a 3D pen, then edit their points (thanks GABO on Discord)
highlight: Parts tools: split hidden, masked or unmasked areas into a new Part, merge points by distance, and Find Problems with a Fix for each problem (thanks foirgairwolf on Discord)
highlight: Hardware tiers and Turbo: SculptForge tunes itself to your computer, with a memory readout in the top bar (thanks Oslen on Discord)
highlight: Side shelves no longer scroll sideways (thanks dm4nd on Discord), and Frame fits the model into the free area of the canvas
```

- **Tube**: draw clay tubes in the air like a 3D pen. **Tool > Tube > Draw Tube**, then drag anywhere: on the model,
  off it, or out of it. Pen pressure thins the tube; drag its points afterwards to reshape it, then **Bake** to sculpt
  it, or draw straight into the active Part with **Merge** (even edges, ready for dynamic topology). Thanks to GABO on
  Discord for the idea.
- **Hardware tiers and Turbo**: SculptForge sorts your computer into a tier (Essential, Standard, High, Extreme) and
  switches on what it can carry: more Focus Detail memory, 16K textures. A card on first launch says what it found;
  the tier sits in the top bar. The new bolt (**View > Turbo**, Ctrl+Alt+T) trades antialiasing and detail while you
  sculpt and orbit for speed, and puts everything back the moment you stop.
- **Split > Hidden / Masked / Unmasked** (**Tool > Parts**): move the hidden, masked or unmasked triangles of a Part
  into a new Part just below it, in one undo step. Asked for by foirgairwolf on Discord.
- **Delete masked** (**Tool > Visibility**) deletes what is masked, as **Remove Hidden** does for what is hidden.
  Undoable.
- **Smooth or flat per Part, right in the list**: click the mark left of a Part's eye to go from the scene's shading
  to Smooth to Flat.
- **Merge by Distance** (**Tool > Geometry**): merge points closer than a distance, with a live count and the points
  shown on the model before you click. For unwelded imports. Asked for by foirgairwolf on Discord.
- **Find Problems** (**Tool > Geometry**): counts non-manifold edges, holes, duplicate, degenerate, zero-area and flipped
  triangles and isolated points, with a **Fix** per row and **Fix all**. Checking never changes the mesh.
- **Recent colours**: the last eight colours you painted with sit under the colour picker on the left shelf; click one
  to paint with it again. Thanks Oslen on Discord.
- **Frame** (F) fits the model into the part of the canvas the open Library and the Sculpt Timeline leave free, and
  the left shelf's brush tiles and colour picker shrink to fit short screens.
- **Pen view speed**: **Preferences > Tablet > View speed** sets how fast the pen turns, pans and zooms the view,
  apart from the mouse. Turn it down if the view spins too fast with a tablet. Thanks to GonzaloHernandez3D on Reddit.

## Version 0.11.14

```features
date: 2026-11-07
tagline: A deformation stack, a slimmer layout, and palettes that open on small screens.
highlight: Deformation stack: bend, twist, taper and more on a whole Part, with a live preview you can reorder and apply (thanks foirgairwolf on Discord)
highlight: Slimmer Library and timeline: about a third less height, with the timeline as one thin row by default (thanks factoberplay on YouTube)
highlight: Small screens: below 1280 px the side palettes open as drop-downs instead of not opening at all
highlight: Membership moments: a quiet heart in the top bar and an occasional thank-you at a milestone; nothing in the app is ever paywalled
```

- **Deformation stack** (requested by foirgairwolf on Discord): **Tool > Reshape > Stack** bends, twists, tapers,
  shears, turns, moves, scales, squashes, rounds, boxes, flattens, sags or puts depth on the whole Part, along any of
  X, Y and Z, with a live preview. Stack steps up, switch them on and off, repeat one, then **Apply** (one undo step),
  **Apply Selected** or **Reset**. Every step is a command too: `deform_stack ops="bend 45 y soft; twist 90 y"`.
- **Exact size** (requested by foirgairwolf on Discord): **Tool > Reshape > Size** shows the Part's width, height
  and depth in scene units; drag one or type an exact value to resize it, with **Uniform** keeping its proportions.
- **Membership moments**: the small membership card can now also come at a milestone (your 10th start, 10 hours of
  sculpting, your 100th save; counted on your computer only, never sent) and says the true number. After a third **Not
  now** it waits a month, after a sixth it only comes with an update. A quiet heart at the right of the top bar opens
  **Help > Support SculptForge...**; members see a small badge there instead.
- **Requested by a member**: changes members asked for through Member Requests are marked in What's New.
- **Slimmer Library and timeline**: the Library strip and the Sculpt Timeline under it take about a third less of the
  viewport's height. The timeline is one thin row (the full strip is one click away, or **Edit > Preferences >
  Interface > Compact timeline**), and you can drag the Library's edge to size its thumbnails. Thanks factoberplay on
  YouTube.

## Version 0.11.13

```features
date: 2026-11-07
tagline: Linked duplicates, an orbit lock, and cleaner Image to 3D.
highlight: Linked duplicates: sculpt one Part and every copy follows, each in its own place (thanks @ebarranco, #94)
highlight: Orbit lock: View > Orbit lock turns the view about X, Y or Z only (thanks foirgairwolf on Discord)
highlight: Image to 3D: remove the flat background plane a generated model stands on, in one click (thanks fenix on Discord)
highlight: Rebuild Lower Levels: lower levels keep their UVs, even where seams cross coarse faces (thanks @RodTDai, #145)
highlight: Timelapse: rendered timelapses no longer flicker between detail levels (thanks @ebarranco)
```

- **Remove flat background**: Image to 3D drops the flat plane a picture's background often turns into (a wall behind
  or a ground under the subject) before the model lands. On by default in **Generate 3D**; Undo brings a removed plane
  back. Thanks fenix on Discord.
- **Linked Duplicates**: **Tool > Parts > Linked Duplicate** makes a copy that shares the Part's mesh but sits in its
  own place. Sculpt, paint or mask any of them and all change; move, turn or scale each with the Gizmo. **Make
  Unique** gives one its own mesh again. Hundreds of copies cost about one mesh.
- **Orbit lock**: **View > Orbit lock** turns the view about one axis only: **Free**, **Y (turntable)**, **X** or
  **Z** (<kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> / <kbd>Y</kbd> / <kbd>X</kbd> / <kbd>Z</kbd>). The axis gizmo
  shows which axis is locked. Thanks foirgairwolf on Discord for the idea.
- **Version at a glance**: the window title and the top bar show the SculptForge version, so a screenshot says which
  one you run. A beta's tag shows in the accent colour.
- **Rebuild Lower Levels** keeps UVs on the lower levels of a high-poly that was unwrapped on its own: no more faces
  stretched across UDIM tiles, even with overlapping islands.
- **Timelapse** videos of dense sculpts no longer flicker (**Edit > Export timelapse...**).
- The membership card now shows the Studio membership's flat price for any number of artists.

## Version 0.11.12

```features
date: 2026-11-07
tagline: Your names in your language, a cleaner Restart to update, and the cube is back.
highlight: Your languages: names you type in Chinese, Japanese or Korean (Parts, layers, folders, brush sets, files) draw with your system's fonts instead of "?"
highlight: Stencil: clean, sharp groove edges when you sculpt through a stencil, and detailed photos stay even on lighter meshes
highlight: Restart to update: on Linux the previous version now quits, and Discord stops showing SculptForge when you close it (thanks @ebarranco)
highlight: SpaceMouse: turning the cap slowly no longer zooms the view away (thanks @fenixpoints)
highlight: App icon: the outline cube is back, and a fix for garbled small icon sizes on macOS (thanks @tristratos, #156)
```

- Names you type in Chinese, Japanese or Korean (Parts, folders, layers, brush sets, files, Library items) draw with
  your system's fonts instead of **?**, in any interface language.
- After **Restart to update** on Linux, the previous version quits instead of staying hidden in the background (it
  kept showing SculptForge on Discord). Discord shows the outline cube icon.

## Version 0.11.11

```features
date: 2026-11-06
tagline: Sculpt through a reference image, a live link to Maya, and creature bones to build from.
highlight: Stencil: place a reference image over the model, then sculpt or paint through it, and move it and repeat (thanks @kenttumanda123-netizen, #155)
highlight: Maya Live: each stroke goes to Maya on its own, and Maya's edits come back the same way. An optional Live link makes it near-instant; it's off by default and warns when you turn it on (thanks @tristratos, #42)
highlight: Creature bones: 13 original starting pieces for building creatures, in Insert sets (thanks @kenttumanda123-netizen, #154)
highlight: Brush sets: swap the whole bottom shelf and its keys in one step (thanks @NicTanghe, #143)
highlight: Floor grid: View > Floor grid draws a faint grid on the floor the model stands on (thanks @fenixpoints, #115)
```

- **Brush sets**: save the bottom shelf and its brushes' keys as a named set (Wood, Metal, Stone...) and swap both in
  one step from **Sculpt > Brush > Brush set**, the shelf's right-click menu or <kbd>F3</kbd>. Asked for by
  @NicTanghe.
- **Creature bones**: **Append > Insert on the model > Creature bones** is a built-in set of original fantasy creature
  bones (skull, jaw, teeth, horns, spine, ribs, limb and wing bones, claws, tail): pick one and drag it onto your
  model, no file needed. Thanks @kenttumanda123-netizen (#154).
- **Floor grid**: **View > Floor grid** draws a faint grid on the floor the model stands on, for grounding,
  perspective and lining up Parts. Off by default.
- **Maya Live**: turn on **File > Maya > Live** (and **Live** on the Maya shelf) and each app sends what you change by
  itself, 300 ms after a stroke or edit, only the Parts that changed. Thanks @tristratos (#42).
- **Maya Live link**: **File > Maya > Live link...** connects SculptForge and Maya on this computer so Maya follows
  your stroke while you draw it. It asks every time, is off at every start, and the ember **Live link on** chip in the
  top bar turns it off.
- **Package managers**: the install guide lists where SculptForge is today: Homebrew available, winget and Omarchy in
  review, the AUR package ready to publish, apt and dnf repositories on the way. Thanks @NicTanghe (#149).
- **Stencil**: lay an image over the view and sculpt or paint through it (**Sculpt > Alpha > Stencil**). Move, scale
  and turn it on the canvas with **Adjust**, stroke over it, turn the model and repeat. Sculpt brushes take its
  brightness, Vertex Paint its colours; Tile repeats it across the view.
- **Dynamic topology** no longer shows a long spike and a patch of broken faces after zooming in and sculpting (only
  the display was wrong: Undo or the next strokes put it right) (thanks @editordenis4-collab, #153).
- **Big brushes on big meshes** follow the pen closer on 4-core machines and settle sooner after pen-up.

## Version 0.11.10

```features
date: 2026-11-06
tagline: Exports keep their real size, Alt+Q switches Parts, and insert sets for kitbashing.
highlight: Exports keep their real size: what you import in mm or cm comes back out the same size, for 3D printing and other apps (thanks @Swar55, @NicTanghe, #148)
highlight: Alt+Q sculpts the Part under the cursor, in every input style (thanks ziel9627 on Discord)
highlight: Insert sets: pick a piece from a multi-object file or folder by its thumbnail, step through them with [ and ]
highlight: Spanish and Chinese everywhere: the Generate 3D panel and the last untranslated labels now read in your language
highlight: Kitbash sets for Insert
```

- **Insert sets**: **Parts > Append > Insert on the model > Insert set from file...** or **from folder...** loads a
  kitbash set (a file with several objects, or a folder of meshes); pick one in its thumbnail window and drag it onto
  the model, `[` and `]` step through the set.
- **Sculpt the Part under the cursor**: point at another Part and press <kbd>Alt</kbd>+<kbd>Q</kbd> (as in Blender, in
  every input style): it becomes the Part you sculpt, and the view stays where it is.
- **Real-world size**: parts for 3D printing keep their size through every export. Pick the unit sizes show in (mm,
  cm, m, in) in **Edit > Preferences > Interface > Units**; **Tool** shows the Part's size and **File** the size
  exports write. OBJ and PLY files can be read in mm, cm, m or in (**OBJ/PLY in**). Asked for by @Swar55.
- **Spanish, Traditional Chinese and Simplified Chinese** now cover the whole interface: **Generate 3D** (tabs, services, hints, Quad Remesh,
  Generate 3D model, Quick shapes), the About box, Proof mode, the phone link, the brush gallery, Brush Lab, splat
  training and about 400 other labels that stayed in English.
- Fewer shards when sculpting rough micro-level surfaces (Clay strokes ending where hair or strands meet skin). Clay
  over rough strands can still leave small steps; a fuller fix is coming.
- **Paint with alphas**: vertex paint now follows the brush alpha with every stroke (Drag Stamp, Dots, Spray), so a
  Cracks stamp paints cracks instead of a soft round spot. Thanks @fxrtst.
- **Full detail after a new paint layer**: on dense meshes, adding a paint layer no longer leaves the top subdivision
  level looking unsubdivided until a restart.
- **SpaceMouse with a pen**: turning the cap while the pen hovers or rests on the model should no longer move the
  cursor or the model; tell us if it does. Thanks @fenixpoints.
- **Smoother view on big models**: the processor prepares the next frame while the graphics card draws this one, so
  turning the view and sculpting on large meshes run at up to twice the frame rate on some computers.

## Version 0.11.9

```features
date: 2026-11-06
tagline: Folders for your Parts, a Line Gradient for paint, and Auto UV that never freezes the app.
highlight: Folders in Tool > Parts: drag Parts in, fold, hide and move them together (thanks @ebarranco, #96)
highlight: Line Gradient: drag a colour ramp across the model (thanks @Devon0209, #99)
highlight: Auto UV runs in the background and can be cancelled
highlight: Paint colour stays visible while you orbit or paint dense models
highlight: Hyper3D Rodin, direct: generate a model from an image or a description with your own Hyper3D key (thanks @ElgoogUdiab, #123)
```

- **Line Gradient**: **Color > Line Gradient**, then drag across the model: the paint colour runs into a second colour
  (or fades out) along the line; drag its ends to adjust it. Thanks @Devon0209 (#99).
- **Part folders**: in **Tool > Parts**, group Parts in folders (drag them in and out), fold, rename, hide or move a
  whole folder at once.
- **Hyper3D Rodin, direct**: **Generate 3D > Hyper3D Rodin (direct)** runs Rodin Gen-2.5 on Hyper3D's own service with
  your own Hyper3D key, from an image or a description, in five tiers from Extreme Low to Extreme High. It stays off
  until you add your key, which is kept in the system keychain; your image or description goes to Hyper3D only, and
  generations are billed to your Hyper3D account. Rodin through fal.ai stays as it was.
- **Paint stays while the view moves**: on dense meshes, vertex paint, paint layers and the mask no longer vanish
  while you orbit or paint and pop back at rest.
- **Input style keys after a restart**: the Blender, Classic and Maya styles keep every key when SculptForge starts
  again (F for the Size slider in the Blender style, 9 for a Snapshot with the Classic keys).
- **Auto UV never freezes the app**: the `uv_auto` command from the console, a script or an AI tool now unwraps in the
  background like the **Tool > Texture Image > Auto UV** button, which gains a **Cancel** button beside its progress.
- **Faster Pack**: **UV Editor > Pack** across a UDIM grid takes well under a second on most models (it could freeze
  the app for half a minute), runs in the background with a progress bar and **Cancel**, and lays islands out tighter.
  Unwrap runs in the background too.

## Version 0.11.8

```features
date: 2026-11-06
tagline: Clearer corner axes, one-click Library, a new cube app icon, and pen stamps that keep their strength.
highlight: Clearer corner axes: lettered, depth-shaded, click twice for the opposite view
highlight: One click in the Library uses a brush, alpha or material (thanks @NicTanghe, #142)
highlight: The app icon is now an orange cube
highlight: Drag and Slide Stamp keep their strength when the pen lifts (#146)
highlight: One click sends to Maya and back; SculptForge picks up Maya's exports by itself (thanks @tristratos, #42)
```

- **Edit > Preferences...** in the Classic layout too: Preferences is its own palette there, and now Edit also opens
  it. The guide says where Preferences is in each layout (also <kbd>Ctrl</kbd>+<kbd>,</kbd> or F3 > Preferences).
- **New app icon**: an orange cube is the app icon in the taskbar, dock and title bar; it stays sharp at small sizes.
  The bust and anvil stays the SculptForge brand.
- **Library**: one click uses a brush, alpha or material. Double-click still works.
- **Maya bridge, fewer clicks**: what Maya sends loads by itself, **Send to Maya** is one click in the top bar, and
  the Maya shelf's new **Auto** loads what SculptForge sends. Thanks @tristratos.
- **Easier to read view axes**: the corner axes now show **X**, **Y** and **Z** in filled circles, with smaller rings
  for the opposite ends; the ends pointing away are smaller and fainter, on a soft disc that reads on dark and light
  backgrounds. Click an end for that view, click it again for the opposite view, drag on the disc to orbit; an exact
  view's name ("Front view", "Top view"...) shows under it.
- **Rebuild Lower Levels** works on open meshes such as UV-tiled panels, and the lower level keeps each face's UVs.
- **Drag Stamp with a pen**: a stamp (a vector displacement or any brush) dragged to size keeps its strength when you
  lift the pen, instead of going weak or vanishing.

## Version 0.11.7

```features
date: 2026-11-06
tagline: Dense scans orbit smoothly on entry-level machines, and Preferences > AI speaks Spanish and Chinese.
highlight: Dense scans orbit smoothly on entry-level machines
highlight: Preferences > AI in Spanish and Chinese
highlight: Live mode's confirmations in your language
```

- **Smoother view on very dense meshes**: a scan or import with more triangles than your computer draws comfortably
  now draws a lighter version of itself while you turn the view, and the real detail as soon as the view rests. Parts
  you sculpt always show in full detail. Orbiting a 28-million-triangle scan on an entry-level machine is about twice
  as smooth: its slowest frames go from 24 to 12 ms.

## Version 0.11.6

```features
date: 2026-11-06
tagline: Studio controls for AI: a managed policy, an audit log, keys in the system keychain and single sign-on, plus shelves that hide when they're empty.
highlight: Studio controls: one policy file decides which AI tools and providers are allowed
highlight: An audit log of every AI step, and API keys kept in the system keychain
highlight: Sign in with your studio's identity provider (device sign-in, no browser plug-in)
highlight: Empty shelves stay out of the way outside Customize Shelves
highlight: Studio-ready AI: policy, audit log, single sign-on
```

- **Empty shelves hide**: a shelf you empty is hidden outside **Customize Shelves** and the canvas takes its room; it
  comes back while customizing so you can drop buttons onto it again.
- **Studio controls**: IT can deploy a policy file that locks AI, network features, AI providers, AI tools and updates
  (**Managed by your studio** shows on locked settings), keep an audit log of every AI action, and sign artists in
  with the studio account (the guide's "SculptForge for studios" page, IT deployment).
- **AI providers**: **Edit > Preferences > AI > Provider** has presets for Anthropic, OpenAI, Ollama, LM Studio, vLLM,
  llama.cpp, a LiteLLM studio gateway and OpenRouter. Keys now live in your system keychain.

## Version 0.11.5

```features
date: 2026-11-06
tagline: Connecting your AI assistant now takes three steps, the interface speaks Simplified Chinese, and the brush size ring follows the pen.
highlight: Help > Connect an AI tool: three steps, copyable commands for your tool, example prompts
highlight: The interface in Simplified Chinese
highlight: The brush size ring previews on the mesh while you resize
highlight: Discord status clears when you quit and shows the new SF icon
highlight: Connect an AI tool in three steps
```

- **Help > Connect an AI tool** is now the one guide to working with an AI tool, on one screen: pick your tool and
  copy its command, turn on **Let AI tools control this window** right there, see what happens next (the 6-digit code,
  the **AI connected** badge, **AI:** steps in Undo, what asks you first), and copy an example prompt. The AI blocks
  out a starting point; you do the art.
- **The brush ring shows the new size while you set it**: with the **S** pop-up open, dragging or typing a size draws
  the ring at that size on the model, where you pressed S; **O** shows the Falloff ring the same way.
- **Simplified Chinese**: **Preferences > Interface > Language** has a Simplified Chinese button, with mainland terms
  and glyph shapes.
- **Paint menu**: no longer jitters on short screens (1280x720 fullscreen); a menu taller than the screen scrolls
  smoothly.

## Version 0.11.4

```features
date: 2026-11-05
tagline: Let your AI assistant sculpt in your open window, and fixes.
highlight: Live mode: an AI tool works in your open window, only after you approve it
highlight: Your AI tool sees the viewport, turns the view and adds strokes, and every step is one undo
highlight: Fixes: rare wrong shading after strokes
```

## Version 0.11.3

```features
date: 2026-11-05
tagline: Connect your AI tool in one window, saved camera views, a readable mask, solid remeshes of open parts and the new SF icon.
highlight: Connect your AI tool in one window
highlight: Saved camera views and a readable mask
highlight: Quick Remesh and Voxel Remesh keep open parts solid
highlight: The UV Editor fits at large UI scales
highlight: The new orange SF app icon
```

- The app icon is now the orange SF mark, as on the website; it reads at task bar size.
- **Help > Connect an AI tool**: use SculptForge from Claude, ChatGPT (Codex CLI), Gemini (Antigravity CLI), Grok
  (Grok Build), Cursor, VS Code and more. Pick your subscription; the window shows the exact command or settings for
  your install, with Copy buttons. Claude Desktop installs it from a bundle on each release.
- **Remeshing an open Part stays solid**: **Quick Remesh** and **Tool > Remesh > Voxel Remesh** cap open borders (the
  Stylised Head's neck, a cut) before remeshing, so the result is one closed surface, not a shell full of holes. A
  Part that can't be made solid stays as it is, and the status bar says why.
- **UV Editor at large UI scales**: the toolbar wraps on a 4K screen at 240 %, so **On model: Colours / Checker** and
  **Frame** are all visible and each takes its own click.
- **Dynamic on a subdivided model**: turning on **Dynamic** on a Part with subdivision levels now offers **Freeze
  Levels and Turn On Dynamic**: the level you see becomes one plain mesh (Ctrl+Z brings the levels back).
- **Saved views**: **View > Views** has Front, Back, Left, Right, Top and Bottom (Numpad 1, 3, 7; Ctrl for the other
  side) and **Save View** for your own named camera angles; Numpad 0 goes back to the last one. They are saved with
  the project.
- **A readable mask**: masked areas show a soft, dark tint instead of near-black, with **Mask darkness** in
  Preferences > Interface and Tool > Masking. Dense wireframes no longer turn into a dark moire.
- **Easier to see**: options that are on stand out in every colour scheme, and Quad Remesh guide curves draw smooth
  with an outline.
- **Safer levels**: in Tool > Geometry, **Add Level** and **Subdivide (removes levels)** no longer sit
  together, Micro has its own group, and Subdivide, Remove Below and Remove Above ask before removing levels (with
  **Don't ask again** for Subdivide).

## Version 0.11.2

```features
date: 2026-11-05
tagline: Faster pen-up on dense scans, clean creases on micro levels, moves that go into sculpt layers, Maya style view keys and a UDIM grid.
highlight: Big brushes on dense scans finish sooner after you lift the pen
highlight: Clean Sharp Crease, Crease and Pinch on micro levels
highlight: Move, Scale and Rotate into a sculpt layer
highlight: Maya style view keys, and UDIMs in Columns x Rows
highlight: Traditional Chinese, and a performance trace for slow moments
title: Clean creases on micro levels
line: Sharp Crease, Crease and Pinch at full strength cut clean grooves on a micro level, with no noise around them.
image: images/wn-0112-micro.jpg
action: guide:micro-levels.md#sculpting
title: Transforms into a layer
line: With a sculpt layer active, the Transform gizmo moves into that layer: its weight dials the move in and out.
image: images/wn-0112-layer.jpg
action: guide:layers.md#add-a-layer-and-sculpt-into-it
title: Turn your VDM stamps
line: Brush > Vector Displacement > Stamp rotation: follow the drag, a fixed angle, or a random turn per stamp.
image: images/wn-0112-vdm.jpg
action: guide:sculpting.md#stamp-rotation
title: UDIMs in Columns x Rows
line: UV Editor > Pack fills a grid of UDIM tiles: 10 x 2 fills 1001-1020, 4 x 3 stays four tiles wide.
image: images/wn-0112-udim.jpg
action: ui.uv_editor
```

- **Faster pen-up on dense scans**: with a micro level, a big brush stroke on a dense scan finishes sooner after you
  lift the pen.
- **Smoother orbit after big strokes**: orbiting a dense scan with a micro level right after big strokes is smoother
  on slower computers; the shading catches up while the view moves and finishes when it stops.
- **Transforms into a sculpt layer**: with a layer active in **Tool > Layers**, Move, Scale and Rotate (the Transform
  gizmo, masked or not) record into that layer like a stroke: the base mesh stays, the layer's weight dials the move
  in and out. With **Base mesh** active they move the base and every layer, as before. Thanks Devon0209 (#133).
- **Rotation for VDM stamps**: with the VDM brush, **Brush > Vector Displacement > Stamp rotation** has **Follow
  stroke direction**, **Angle** and **Angle jitter** (a random turn per stamp), kept per brush. Brush files keep the
  alpha's Angle and Angle jitter too, so shared brushes turn their alpha the same way. Thanks DonnieAlex (#136).
- **Maya style view keys**: hold **Alt**, then add **Ctrl**, and a left drag rolls the view; **Alt+F** frames the
  active Part and **Alt+H** resets the view. **Edit > Preferences > Input > Wheel zooms toward the pointer** keeps the
  point under the pointer in place (on with the Maya style, a checkbox in the others). Thanks RodTDai (#134).
- **UDIMs in Columns x Rows**: **UV Editor > Pack** has **Columns** and **Rows** (1-10 each) instead of a tile count,
  so a 10 x 2 layout fills 1001-1020 and 4 x 3 stays four tiles wide. Thanks RodTDai (#135).
- **Benchmark on slower computers**: **Help > Benchmark** no longer stops at "settling" when the scene takes a few
  seconds to open.
- New icon and logo.
- **Spanish and Traditional Chinese, complete**: every menu, panel, tooltip and Ctrl-help text is now translated in
  both languages (UV Editor, Quick Remesh, Preferences > Input, Packs, Bake and the rest).
- **Record a performance trace** (Help menu, #127): turn it on, do what feels slow, turn it off and attach
  sculptforge-trace.log (Help > Open log folder) to your report.
- **Traditional Chinese**: **Preferences > Interface > Language** has Traditional Chinese: it puts the menus,
  palettes, shelves and messages in Traditional Chinese (thanks yoyomaimai). Brush and tool names stay in English.
- **Clean creases on micro levels**: **Sharp Crease**, **Crease** and **Pinch** at full strength no longer leave
  random noise on a micro level. The title bar counts the micro triangles beside the triangles, and **Wire** shows the
  level below the micro level on the micro surface.
- **AI off means off in the menus too**: with **Edit > Preferences > AI > Enable AI features** off, the Mesh menu's
  section is **From Image** (Relief, Inflate, Stamp) instead of Generate 3D.
- **Voxel Remesh up to 512**: the **Tool > Remesh** Resolution slider now goes from 32 to 512, as the `remesh` command
  does.
- **A pen resting on the tablet no longer blocks the mouse or trackpad**: lay the pen down and the cursor, the shelf
  buttons (the mirror's X too) and the menus answer the mouse at once.

## Version 0.11.1

```features
date: 2026-11-05
tagline: Dense scans with micro levels keep up with the pen, and one-click updates on Windows and Linux.
highlight: Dense scans keep up: orbit after a big stroke on a sculpted 112M scan, under 1 to 33 fps
highlight: One-click update, signed and checked
highlight: Remesh with one key, or after each stroke
highlight: Preferences save themselves
title: Dense scans, fast
line: Lucy 112M with sculpted detail on an RTX 3060: orbit right after a big stroke, from under 1 to 33 frames a second.
action: guide:performance.md#working-with-big-meshes
```

- **Organise your Lit Spheres**: right-click one of your own in the material picker, **Render > Materials** or the
  Library and choose **Rename...** or **Move to folder**; sub-folders of the Lit Spheres folder show as headings. Drop
  an image onto the Library's Material tab to load it. Search for "material capture" finds them too.
- **Founding Members and Member Requests**: the first 100 members are **Founding Members** for good (a badge, their
  name in the credits, their price locked for as long as they stay), and each month every member can ask for a brush,
  an alpha or a material in **#member-requests** on Discord: we make it, credited to them. A small membership card
  shows now and then at a good moment (never mid-stroke, at most once a week); members sign in once with **I'm already
  a member** and it never shows again.
- **Membership, simplified**: two memberships instead of four. **Member** ($5 a month or $48 a year) gets betas and
  early builds, the monthly feature vote, Member Requests, #members and a name in the credits; **Studio** (a
  personal quote) covers up to 10 artists, with priority support and a private channel. Help > Support SculptForge... shows
  both. Every release stays free for everyone.
- **One-click update**: on the Linux AppImage and on Windows (installer or portable zip) the update banner has an
  **Update** button: it downloads the new version in the background, checks its signature and checksum, and installs
  it on **Restart now** or when you quit (**Later**). The old version is kept until the new one has started, and put
  back if it doesn't. Package-manager installs show what to run instead.
- **Member builds in the app**: members sign in with GitHub in **Edit > Preferences > Updates > Member builds** (a
  code to enter on github.com/login/device) and get the early builds through the same Update button.
- **Big meshes are faster: a one-time tip**: the first time you open a scene over about 20 million triangles, a note
  along the bottom of the view says what got faster and names the two settings that help most on big meshes
  (**Preferences > Performance > Background Preview** and **View resolution**), with a button that opens them. It
  shows once and never again.
- **Pen pressure per brush**: **Brush > Pen pressure** sets Size and Strength to **Use global**, **On** or **Off** for
  the brush you hold (also in Brush Lab and **Edit > Preferences > Tablet**). Grab brushes start with Size off.
- **Quick Remesh**: turn it on in **Tool > Remesh**, then press **Shift+R**, or hold **N** and drag on the background,
  to remesh the active Part in the background while you keep sculpting. **Remesh after each stroke** does it by itself
  when a stroke stretched the surface.
- **Rodin 2.5 in Generate 3D**: **Generate 3D > fal.ai > Model** now offers Hyper3D **Rodin 2.5** and **Rodin 2.5
  Fast**, from an image or a description, with your fal.ai key.
- **Studio mode** for studio builds: no outside connections, updates only from the studio's own channel.
- **Touch and trackpad navigation**: two fingers pinch to zoom and twist to roll the view; the SpaceMouse holds still
  while you sculpt.
- **Preferences save themselves**: key style, shortcuts, tablet, interface, performance and radial menus are kept a
  moment after every change, with nothing to press. The layout (shelves, trays) is kept with **Edit > Preferences >
  Saving & Layouts > Save Layout**. Thanks fenixpoints (#117).
- **I is Falloff** with SculptForge keys (U stays Intensity); the Classic sculpting keys are unchanged.

## Version 0.11.0

```features
date: 2026-11-04
tagline: Sixty new brushes in six packs, a Masking panel, a quick tour for experienced sculptors, and experimental options for very dense meshes.
highlight: Sixty new brushes in six built-in packs
highlight: Mask by peaks, colour and facing in a new Masking panel
highlight: A quick tour for experienced sculptors
highlight: Experimental: Live Move and Background Preview for very dense meshes
highlight: Show SculptForge on Discord (opt-in)
```

- **Fast Big Brushes (Experimental)**: a new way to place big brushes on dense meshes, off by default. Try it on a
  heavy model with a big Clay or Standard brush and tell us how it feels: **Preferences > Performance > Fast Big
  Brushes (Experimental)**.
- **Brush packs**: sixty new built-in brushes in six packs (Clay & Form, Hard Surface, Organic & Skin, Cloth & Folds,
  Damage & Wear, Ornament), each with its own alpha and a one-line description; see [Brush packs](brush-packs.md).
- **A-Z everywhere**: brushes, alphas, materials and the Library list A-Z; **Sort** switches to the most recently used
  first or (brushes, alphas) by pack. Alphas get a filter field.
- **Masking panel**: **Tool > Masking** is one panel of buttons with pictures: the Shapes, **Mask by** (cavity, peaks,
  face group, colour, facing, border) and **Adjust** (grow, shrink, sharpen, blur, invert, clear, all).
- **Quick tour**: **Help > Quick tour** (or **Sculpted before? Take the quick tour** in the welcome) shows in ten
  short slides where remeshing, dynamic topology, quad retopology, levels, masking, cut, brushes and baking are, each
  with a **Show me** button that opens the panel. The guide has it too: Quick tour for experienced sculptors.
- **Live Move (experimental)**: **Preferences > Performance > Live Move**. The graphics card draws the Move brush's
  drag from where the surface started, so it keeps up with the pen on any mesh size, and the move is applied once,
  exactly, when you lift the pen ([Performance](performance.md)).
- **Background Preview (experimental)**: **Preferences > Performance > Background Preview**. On dense meshes, the dabs
  a big brush is still working out show as a preview under the pen, so the stroke no longer trails behind it. The
  finished sculpt is the same either way.
- **Fast Upload (experimental)**: **Preferences > Performance > Fast Upload**. Sculpted changes reach the graphics
  card through shared memory and a copy on the card, instead of a copy by the driver during the frame.
- **Pattern brushes on micro levels**: Dragon Scales, Skin Pores, Stone Carve and the other pattern brushes keep
  their pattern on a micro level, and carving ones (Wrinkle) carve.
- **Cmd+, opens Preferences** (Ctrl+, on Windows and Linux).
- **Show SculptForge on Discord**: **Edit > Preferences > Integrations** lets your Discord friends see you're
  sculpting, with the elapsed time and, if you like, the monthly challenge's theme or the file name. Off by default.
