# Keyboard and mouse

![Turning the view around a sculpted head](images/hero-view-keys.jpg)

> **In short:**
> - Every default shortcut and mouse gesture; <kbd>F1</kbd> shows the same list in the app.
> - Four key styles: SculptForge (default), Classic, Blender and Maya.
> - Hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> and click a button to reassign its key.

This chapter is the reference for every default keyboard shortcut and mouse gesture in SculptForge. Inside the
app, <kbd>F1</kbd> opens the same list as the Controls window, showing your own keys if you've changed any.

SculptForge has four key styles, chosen in **Edit > Preferences > Input > Style** (and by the **Coming from** question the
first time SculptForge starts): **SculptForge** (the default for new installs), **Classic**, **Blender** and
**Maya**. The main table shows the SculptForge style; the sections after it list what the
[classic](#classic-sculpting-keys) and [Blender](#blender-keys) styles change. If you used an earlier version,
your saved style is kept.

## Changing shortcuts

Every key below can be reassigned: hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> and click a button, then press the new
key, or use **Edit > Preferences > Hotkeys**. Your changes save themselves. See [Customizing the interface](interface.md#customizing-the-interface).

### Two keys in a row

An action can also take two keys one after the other, like <kbd>A</kbd> then <kbd>S</kbd>, or one key twice, like
<kbd>A</kbd> then <kbd>A</kbd>, which gives you many more keys to bind. In **Edit > Preferences > Hotkeys** click the small **>>** button at the right of the action's
key, then press the first key and the second.

The sequence is added to the action's other keys, and a sequence another action already uses asks first (Replace /
Cancel), like any key. <kbd>Backspace</kbd> in that box removes the action's two-key shortcuts and leaves its single
keys.

- Press the two keys together (either one first) or one after the other. The second must come within the **Two-key
  window** (**Edit > Preferences > Input**, 0.35 to 1 second, 0.4 by default) of the first; when both are down together
  only the two-key shortcut runs, not the keys' own actions.
- The same key twice (<kbd>A</kbd> then <kbd>A</kbd>) is a double tap: let the key go between the two presses. A key you
  hold down is one press, and so is its repeat. <kbd>A</kbd> then <kbd>Shift</kbd>+<kbd>A</kbd> is not a sequence.
- A key that is part of a two-key shortcut and is also bound on its own still works: it waits that window and runs by
  itself when its partner does not come. A key with no shortcut of its own does nothing alone. Keys that are in no
  two-key shortcut run at once. The wait is the Two-key window: if keys you press alone all day answer a little late,
  turn **Two-key shortcuts** off (below) or pick other keys for them.
- **Two-key shortcuts** (**Edit > Preferences > Input**, also in Search (F3) and bindable in Hotkeys) turns the wait off.
  Off, every key with an action of its own runs the moment you press it; two-key shortcuts then work only on keys that
  do nothing alone (the key's help in Hotkeys says when a key still waits). On is the default.
- Either key can carry <kbd>Ctrl</kbd>, <kbd>Shift</kbd> or <kbd>Alt</kbd>.

On macOS, <kbd>Cmd</kbd> works wherever a shortcut says <kbd>Ctrl</kbd>, and <kbd>Option</kbd> wherever it says
<kbd>Alt</kbd>. Single-letter shortcuts don't fire while you type in a text field.

Running the Windows version on a Mac through CrossOver or Wine? Their Mac driver sends <kbd>Cmd</kbd> as
<kbd>Alt</kbd> and leaves <kbd>Option</kbd> unused. The macOS version needs none of this.

To keep the Windows one, open the bottle's Registry Editor and, under `HKEY_CURRENT_USER\Software\Wine\Mac Driver`,
add the strings `LeftOptionIsAlt` and `RightOptionIsAlt` set to `y` (Option becomes Alt), and `LeftCommandIsCtrl` and
`RightCommandIsCtrl` set to `y` (Cmd becomes Ctrl). Restart SculptForge. The setting belongs to the bottle, so a new
bottle needs it again.

### Controller buttons

Any button of a game controller, or of a SpaceMouse, can run any action, the way a key does. Plug the controller in
and open **Edit > Preferences > Hotkeys**: a small controller button appears at the right of each action's key. Click
it, then press the button you want. <kbd>Esc</kbd> cancels and <kbd>Backspace</kbd> frees the action's buttons. A
button that ran something else moves to the new action (the status bar says what it ran before). The controller
button is lit when the action has one, and its tip names it. **Edit > Preferences > Input > Controller** lists every
bound button, with the controller's name, the last button you pressed and a cross to free one.

- The action runs when the button goes down. A pie menu (see [Radial menus](sculpting.md#radial-menus)), the **Quick
  Menu** and the **Stroke popup** follow the button as they follow their key: hold it, point with the pen or mouse and
  let go to pick, or tap it and click; tap it again to close. That works in
  [Clean view](interface.md#fullscreen-hiding-panels-and-the-camera-notch) too, so you can summon a brush picker from the controller with nothing else on screen.
- The face buttons, bumpers, the d-pad, Start, Back, the stick clicks and the paddles can be bound, and each trigger
  counts as a button once you pull it past half way. Buttons only: the sticks do nothing here, and nothing rumbles.
- Controllers plug in and out while SculptForge runs. Unplug one while a pie menu is held on its button and the menu lets go.
- A button does nothing while you type in a text field. **Use controller buttons** in **Edit > Preferences > Input > Controller**
  turns them all off.
- A SpaceMouse button bound here wins over the same button's setting in **Edit > Preferences > Input > SpaceMouse**, which
  keeps its short list for the buttons you leave alone.
- Nothing changes if you have no controller: the controller button in Hotkeys shows only while one is plugged in (or the
  action already has a button).

## Keyboard shortcuts

The table lists the default shortcut of every action in the SculptForge style, grouped by palette. It is
generated from SculptForge's action registry, the same source as the Controls window.

<!-- BEGIN GENERATED: shortcuts -->

### Brush

| Action | Keys | What it does |
|---|---|---|
| Brush picker | <kbd>B</kbd> | Pop up every brush under the cursor. Type the first letter of a brush, then the orange letter on its tile (B S T = Standard). |
| Capture from view | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>C</kbd> | Alpha and VDM from the viewport: drag a square over any sculpted detail (Shift for a circle) and capture it as a grayscale height alpha and as a vector displacement brush, ready to stamp with the VDM brush or along strokes with Detail Clone, and to save in your library. |
| Clay | <kbd>2</kbd> | Builds up clay that fills the hollows first. |
| Clay Block | <kbd>0</kbd> | Square, flat-topped clay strokes for blocking in forms. |
| Crease | <kbd>6</kbd> | Cuts a sharp crease; Alt raises a ridge. |
| Flatten | <kbd>7</kbd> | Presses the surface toward a plane. |
| Inflate | <kbd>5</kbd> | Swells the surface outward along its normals. |
| Move | <kbd>4</kbd> | Grabs the surface under the cursor and pulls it along. |
| Paste brush | <kbd>Ctrl</kbd>+<kbd>V</kbd> | Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file. |
| Pinch | <kbd>8</kbd> | Pulls the surface toward the stroke to tighten edges. |
| Sharp Crease | <kbd>9</kbd> | A sharp V-shaped crease with the sides pinched in. |
| Smooth | <kbd>3</kbd> | Relaxes the surface. Hold Shift to smooth with any brush. |
| Standard | <kbd>1</kbd> | Raises the surface along the stroke; Alt digs in. |

### Color

| Action | Keys | What it does |
|---|---|---|
| Pick colour | <kbd>C</kbd> | Take the paint colour from the model under the cursor. |
| Switch Color | <kbd>V</kbd> | Swap the main and the secondary colour. |

### Draw

| Action | Keys | What it does |
|---|---|---|
| Falloff at cursor | <kbd>O</kbd> or <kbd>I</kbd> | A Falloff slider under the cursor: below 0 a broad, hard brush tip, above 0 a soft point (-100..100). The inner ring of the brush cursor shows it. |
| Intensity at cursor | <kbd>U</kbd> | An Intensity slider under the cursor: drag it, or type a number (1-100) and press Enter. Hold Shift (or pick Smooth) to set Smooth's own Intensity. |
| Larger brush | <kbd>]</kbd> | Make the brush 10% larger (hold to repeat; Shift+] steps one pixel). |
| Larger brush by 1 px | <kbd>Shift</kbd>+<kbd>]</kbd> | Make the brush one pixel larger (half a pixel below 2 px). |
| Paint | <kbd>P</kbd> | Paint colour without sculpting. Alt paints back to white, Shift still smooths. |
| Size at cursor | <kbd>S</kbd> | A Size slider under the cursor: drag it, or type a number and press Enter. |
| Smaller brush | <kbd>[</kbd> | Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel). |
| Smaller brush by 1 px | <kbd>Shift</kbd>+<kbd>[</kbd> | Make the brush one pixel smaller (half a pixel below 2 px), down to 0.5 px. |

### Edit

| Action | Keys | What it does |
|---|---|---|
| My Panel | <kbd>F4</kbd> | Your own panel, floating at the cursor: the buttons, controls and sections you dragged into it (hold Alt and drag from any palette). Press the key again, or Esc, to close it. It is also a palette (Edit > My Panel) for a tray, and can be moved to a window of its own. |
| Redo | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> or <kbd>Ctrl</kbd>+<kbd>Y</kbd> | Redo the last undone action. |
| Undo | <kbd>Ctrl</kbd>+<kbd>Z</kbd> | Undo the last action. |

### File

| Action | Keys | What it does |
|---|---|---|
| Export GLB... | <kbd>Ctrl</kbd>+<kbd>E</kbd> | Export the model as glTF binary, with sculpt layers as blend shapes (morph targets). |
| New Sphere | <kbd>Ctrl</kbd>+<kbd>N</kbd> | Replace the scene with a new sphere ready for sculpting (a triangle icosphere; quad=true: a quad sphere). |
| Open... | <kbd>Ctrl</kbd>+<kbd>O</kbd> | Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats. |
| Quit | <kbd>Ctrl</kbd>+<kbd>Q</kbd> | Close SculptForge (asks to save changes first). |
| Save | <kbd>Ctrl</kbd>+<kbd>S</kbd> | Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time. |
| Save As... | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd> | Save the project under a new name. |
| Save Version Up | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd> | Save the project as the next numbered file beside it: Dragon.sfproj becomes Dragon_v002.sfproj, then _v003 and so on. A new file each time, never over an earlier one. An untitled scene asks for a name first. |
| Send to Unreal | <kbd>Ctrl</kbd>+<kbd>U</kbd> | Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution). |

### Help

| Action | Keys | What it does |
|---|---|---|
| Command palette | <kbd>F3</kbd> or <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>P</kbd> | Search every command, brush and setting by name and run it. Commands that need parameters open in the console. |
| Controls | <kbd>F1</kbd> | Every shortcut and mouse gesture, generated from the commands themselves. |
| Quick Menu | <kbd>Space</kbd> | The Quick Menu under the cursor: brush, stroke, alpha, material, colour, Size, Falloff and the intensities. Hold Space and let go to close it, or tap Space to keep it open. |
| Search help | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>/</kbd> | Type what you want in your own words ("make it smoother", "lost my model") and get the control, its key or the guide section. Also at the top of the right-click menu. |
| User Guide | <kbd>Shift</kbd>+<kbd>F1</kbd> | The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open the chapter about it. |

### Library

| Action | Keys | What it does |
|---|---|---|
| Library | <kbd>,</kbd> | Show or hide the Library: thumbnails of your projects, models, brushes, alphas, materials, images, splats and Snapshots along the top of the canvas. Double-click to load. |

### Material

| Action | Keys | What it does |
|---|---|---|
| Material picker | <kbd>M</kbd> | Pop up the materials under the cursor. Hover one to preview it on the model; click to keep it. |

### Palettes

| Action | Keys | What it does |
|---|---|---|
| Preferences | <kbd>Ctrl</kbd>+<kbd>,</kbd> | Open the Preferences palette (click its tray icon to keep it in a tray). |

### Preferences

| Action | Keys | What it does |
|---|---|---|
| Export layout file... | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>I</kbd> | Save the layout, shortcuts and interface preferences to a file you can share. |
| Import layout file... | <kbd>Ctrl</kbd>+<kbd>L</kbd> | Load a layout and shortcuts file someone shared (or you saved with Export layout file). |
| Radial menu 1: Brushes | <kbd>T</kbd> | Hold the key, flick toward an item and let go to run it; or tap the key and click one. Edit it in Preferences > Input > Radial Menus. |
| Radial menu 2: Masking | <kbd>Y</kbd> | Hold the key, flick toward an item and let go to run it; or tap the key and click one. Edit it in Preferences > Input > Radial Menus. |
| Radial menu 3: Strokes | <kbd>J</kbd> | Hold the key, flick toward an item and let go to run it; or tap the key and click one. Edit it in Preferences > Input > Radial Menus. |
| Shelves | <kbd>Tab</kbd> | Hide or show the shelves and trays around the canvas. |

### Render

| Action | Keys | What it does |
|---|---|---|
| Clean view | <kbd>Shift</kbd>+<kbd>F11</kbd> | Fullscreen with only the 3D view: no menu bar, shelves, trays or status bar (again, or Esc: back). |
| Fullscreen | <kbd>F11</kbd> | Fill the screen with SculptForge (again: back to a window). |
| Hide all panels | <kbd>Shift</kbd>+<kbd>Tab</kbd> | Hide every shelf, tray and edge grabber for a clean workspace; the menu bar stays. The same key (or View > Show all panels) brings them back as they were. |
| Mask | <kbd>Ctrl</kbd>+<kbd>H</kbd> | Show or hide the mask (masked areas drawn darker). Hiding it keeps the mask: masked areas stay protected from brushes until you clear it. |
| Unlit | <kbd>Alt</kbd>+<kbd>L</kbd> | Unlit view (on): the base colour alone, with no lighting, Lit Sphere or PBR shading, so painted colour reads exactly as stored. Works with vertex paint, texture paint and PBR; the mask and wireframe still draw. Saved with the project. |
| Wireframe | <kbd>Shift</kbd>+<kbd>F</kbd> | Show the mesh's polygons (quads and triangles) over the surface. |

### Script

| Action | Keys | What it does |
|---|---|---|
| Console | <kbd>`</kbd> | The script console: every command you run appears as a script line, and you can type commands yourself. |

### Stroke

| Action | Keys | What it does |
|---|---|---|
| Steady Stroke | <kbd>L</kbd> | Steady Stroke on or off, with every stroke type (Dots, Drag Stamp, Slide Stamp, Spray): the brush trails the cursor on a string and only moves once the string is taut, for steady lines without hand shake. |
| Stroke popup | <kbd>G</kbd> | A grid at the cursor with the stroke types, the modifiers (Add / Sub, Smooth, Mask, Select) and the mask and Cut shapes. Hold the key, point at one and let go; or tap the key and click. Smooth, Mask, Select and the shapes stay on without holding Shift or Ctrl, until you pick them again or another brush. |

### Tool

| Action | Keys | What it does |
|---|---|---|
| Add Level | <kbd>Ctrl</kbd>+<kbd>D</kbd> | Non-destructive: add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing. |
| Clear Mask | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>A</kbd> | Unmask everything (also: Ctrl+drag on the background, away from the model). |
| Duplicate Part | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> | Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's right-click menu). |
| Group from Mask | <kbd>Ctrl</kbd>+<kbd>W</kbd> | Turn the masked part into a new face group and clear the mask. With nothing masked, everything visible becomes one group (its own group when part of the mesh is hidden). |
| Grow visible | <kbd>Ctrl</kbd>+<kbd>]</kbd> or <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>X</kbd> | Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step. |
| Hide edge loop | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>E</kbd> | Point at an edge and press the key (Ctrl+Shift+E): the loop of faces running through that edge is hidden. Or click this, then click or tap edges; click it again or press Esc to stop. With symmetry on, the mirrored loop too. One undo step each. |
| Higher Level | <kbd>D</kbd> | Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along. |
| Invert Mask | <kbd>Ctrl</kbd>+<kbd>I</kbd> | Mask what is unmasked and unmask what is masked (also: Ctrl+click the background). |
| Lower Level | <kbd>Shift</kbd>+<kbd>D</kbd> | Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept. |
| Mask All | <kbd>Ctrl</kbd>+<kbd>A</kbd> | Mask the whole visible Part. |
| Preview | <kbd>A</kbd> | Show the skin Make Mesh would build instead of the spheres. Turn it off to edit the spheres again. |
| Quick Remesh | <kbd>Shift</kbd>+<kbd>R</kbd> | Remesh the active Part at the Voxel Remesh resolution, in the background (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it). |
| Quick Remesh (hold and drag) | <kbd>N</kbd> | Hold this key and click or drag on the background to remesh the active Part; hold it and drag on the model to refresh only the stretched triangles under the brush at the Part's detail (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it). |
| Remove Hidden | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>H</kbd> | Permanently delete the hidden part of the mesh (one undo step). What stays keeps its mask, paint, face groups, UVs and sculpt layers. |
| Sculpt the Part under the cursor | <kbd>Alt</kbd>+<kbd>Q</kbd> | Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). The same key as Blender's; Preferences > Hotkeys changes it. |
| Sharp corner | <kbd>Shift</kbd>+<kbd>K</kbd> | Make the selected points corners: the curve is smooth up to a Sharp point, then turns sharply, and the tube is mitred there with no pinch. Click again for Smooth. Square dots are sharp, round dots smooth. Also in the right-click menu on a point. |
| Show edge loop | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>E</kbd> | Point at an edge on the hidden part's border and press the key (Ctrl+Alt+Shift+E): the hidden loop just beyond it comes back. Or click this, then click or tap border edges; click it again or press Esc to stop. One undo step each. |
| Shrink visible | <kbd>Ctrl</kbd>+<kbd>[</kbd> | Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step. |

### Transform

| Action | Keys | What it does |
|---|---|---|
| All | <kbd>Shift</kbd>+<kbd>W</kbd> | Gizmo, All: move, rotate and scale handles at once. Arrows and squares move, the centre moves in the view, rings turn, the ball on each axis stretches along it and the four outer tabs scale evenly. Shift snaps. Shift+W again: back to Draw. |
| Back view | <kbd>Ctrl</kbd>+<kbd>Numpad 1</kbd> | Look at the model from behind (orthographic). |
| Bottom view | <kbd>Ctrl</kbd>+<kbd>Numpad 7</kbd> | Look up at the model from below (orthographic). |
| Draw | <kbd>Q</kbd> | Draw mode: brushes sculpt and paint (leaves the Gizmo). |
| Fly | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> | Fly through the scene: W A S D move, Q and E go down and up, the mouse looks around, the wheel sets the speed and Shift is faster. Press it again, Esc or click to land: orbiting then turns about the middle of the view. Hold the key instead of tapping it to fly only while it is down. Needs the perspective view (Orthographic off); the keys are free outside a flight. |
| Frame | <kbd>F</kbd> | Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene. |
| Frame Part | <kbd>Numpad .</kbd> | Fit the active Part in the view (Blender: View Selected; Maya keys: Alt+F). |
| Front view | <kbd>Numpad 1</kbd> | Look at the model from the front (orthographic). |
| Left view | <kbd>Ctrl</kbd>+<kbd>Numpad 3</kbd> | Look at the model's left side (orthographic). |
| Move | <kbd>W</kbd> | Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in the view. Masked parts stay; Shift snaps to the grid; Alt+drag an arrow turns only the gizmo toward the pointer (Ctrl: 15 degree steps), Alt+drag a square or the centre moves only the gizmo. W again: back to Draw. |
| Opposite side | <kbd>Numpad 9</kbd> | Look at the model from the other side. |
| Orbit down | <kbd>Numpad 2</kbd> | Turn the view 15 degrees down under the model. |
| Orbit left | <kbd>Numpad 4</kbd> | Turn the view 15 degrees to the left around the model. |
| Orbit right | <kbd>Numpad 6</kbd> | Turn the view 15 degrees to the right around the model. |
| Orbit up | <kbd>Numpad 8</kbd> | Turn the view 15 degrees up over the model. |
| Orthographic | <kbd>Numpad 5</kbd> | Switch between a perspective and an orthographic view (no foreshortening: sizes don't shrink with depth). |
| Pan down | <kbd>Ctrl</kbd>+<kbd>Numpad 2</kbd> | Slide the view down. Hold the key to keep moving; Speed is in Preferences > Input. |
| Pan left | <kbd>Ctrl</kbd>+<kbd>Numpad 4</kbd> | Slide the view left. Hold the key to keep moving; Speed is in Preferences > Input. |
| Pan right | <kbd>Ctrl</kbd>+<kbd>Numpad 6</kbd> | Slide the view right. Hold the key to keep moving; Speed is in Preferences > Input. |
| Pan up | <kbd>Ctrl</kbd>+<kbd>Numpad 8</kbd> | Slide the view up. Hold the key to keep moving; Speed is in Preferences > Input. |
| Restore View | <kbd>Numpad 0</kbd> | Go back to the view saved or restored last (View > Views). |
| Right view | <kbd>Numpad 3</kbd> | Look at the model's right side (orthographic). |
| Rotate | <kbd>R</kbd> | Gizmo, Rotate: drag a ring to turn about that axis, the outer ring to turn in the view. Mask the body and put the pivot at a joint to pose a limb. Shift snaps to 15 degrees. R again: back to Draw. |
| Save View | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Numpad 0</kbd> | Remember this camera as a named view (View > Views; the name field names it). Saved with the project. |
| Scale | <kbd>E</kbd> | Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). Shift snaps to 10% steps; Alt+drag a ball keeps the opposite side, Ctrl+drag clips flat, Ctrl+Shift+drag inflates. E again: back to Draw. |
| Top view | <kbd>Numpad 7</kbd> | Look down on the model (orthographic). |
| X | <kbd>X</kbd> | Mirror strokes across X (left and right). |
| Zoom in | <kbd>Numpad Plus</kbd> | Move the view closer. |
| Zoom out | <kbd>Numpad Minus</kbd> | Move the view back. |

### UV Editor

| Action | Keys | What it does |
|---|---|---|
| UV Editor | <kbd>Alt</kbd>+<kbd>U</kbd> | Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands (here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay islands into trim sheet strips. Stretch and texel density show live on the model while you edit. |

### View

| Action | Keys | What it does |
|---|---|---|
| Bench: Paint | <kbd>Ctrl</kbd>+<kbd>2</kbd> | Colour the model: Paint mode, the colour, paint layers and textures. |
| Bench: Pose | <kbd>Ctrl</kbd>+<kbd>3</kbd> | Pose and reshape: the gizmo, masks, Reshape and Morph. |
| Bench: Render | <kbd>Ctrl</kbd>+<kbd>5</kbd> | Show it off: materials, lighting, the background, turntable and export. |
| Bench: Sculpt | <kbd>Ctrl</kbd>+<kbd>1</kbd> | Shape the model: brushes, Parts, layers, remesh and masking. |
| Bench: Topology | <kbd>Ctrl</kbd>+<kbd>4</kbd> | Rebuild the surface: remesh, Quad Remesh, polygons and face groups. |
| Free | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> | Rotation drags turn the view about the screen's axes and can roll it over the top (the default). Saved with the preferences. |
| Lock camera | <kbd>Shift</kbd>+<kbd>L</kbd> | Lock the camera for left-drags: a drag that starts on the background sculpts once it reaches the model instead of turning the view (Preferences > Input > Start strokes off the model, #62). The status bar shows CAMERA LOCKED while it is on. Right-drag or Alt+drag still move the view. Shift+L turns it on and off. |
| Split view | <kbd>Shift</kbd>+<kbd>V</kbd> | A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view. |
| Turbo | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>T</kbd> | Everything this computer can safely give to sculpting speed, in one click: antialiasing off and a lighter view while you sculpt and orbit (full quality the moment you stop), and the top budgets of the tier this machine carries. It never goes past what the memory holds. Off puts everything back as you set it. Remembered on this computer. |
| X | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>X</kbd> | Rotation drags turn the view about the world X axis only (red): from the front, an up or down drag tips the model towards you or away. Shift still snaps to a side view; the axis gizmo shows the lock. Saved with the preferences. |
| Y (turntable) | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>Y</kbd> | Rotation drags turn the view like a turntable: the model stays upright and turns about its vertical (Y) axis. Saved with the preferences. |
| Z | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> | Rotation drags turn the view about the world Z axis only (blue): from the front, a drag around the middle turns the model like a wheel. Shift still snaps to a side view; the axis gizmo shows the lock. Saved with the preferences. |

<!-- END GENERATED: shortcuts -->

## Mouse and pen gestures

Hold keys and drag gestures of your own for orbit, pan and zoom are set in **Edit > Preferences > Navigation**
(see [Navigation bindings](navigation.md#navigation-bindings)); the table below shows the defaults.

| Action | Gesture |
|---|---|
| Sculpt | Left-drag on the model |
| Sculpt from beside the model | Turn on **Edit > Preferences > Input > Start strokes off the model** (or press <kbd>Shift</kbd>+<kbd>L</kbd>), then left-drag from the background onto the model; the view then turns with a right-drag (see [Navigation](navigation.md#mouse-and-pen)) |
| Invert the brush (subtract) | Hold <kbd>Alt</kbd> while sculpting |
| Smooth | Hold <kbd>Shift</kbd> while sculpting (works with any brush, and with Paint) |
| Straight line | Press <kbd>Shift</kbd> after a stroke has started (45 degree steps) |
| Roll the view | <kbd>Shift</kbd>+click the background, let go of <kbd>Shift</kbd>, drag |
| Rotate | Left-drag on the background, or right-drag; hold <kbd>Shift</kbd> to snap to an axis view |
| Pan | <kbd>Alt</kbd>+left-drag on the background, <kbd>Alt</kbd>+right-drag, or middle-drag |
| Zoom | Mouse wheel; <kbd>Alt</kbd>+drag on the background then release <kbd>Alt</kbd>; <kbd>Ctrl</kbd>+right-drag; <kbd>Ctrl</kbd>+middle-drag; <kbd>Ctrl</kbd>+left-drag on the background when nothing is masked (not in the classic) |
| Paint the mask | Hold <kbd>Ctrl</kbd> while stroking on the model |
| Erase the mask | Hold <kbd>Ctrl</kbd>+<kbd>Alt</kbd> while stroking on the model |
| Blur / sharpen the mask | <kbd>Ctrl</kbd>+click / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+click the model |
| Invert the mask | <kbd>Ctrl</kbd>+click the background |
| Clear the mask | <kbd>Ctrl</kbd>+drag on the background with something masked (with **Mask Pen**), or <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>A</kbd> |
| Mask inside a lasso, rectangle or circle | <kbd>Ctrl</kbd>+drag with **Lasso Mask**, **Rectangle Mask** or **Circle Mask** picked in **Tool > Masking** (add <kbd>Alt</kbd>: unmask) |
| Isolate a face group | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+click it (again: invert the visibility; with something hidden already: hide it) |
| Hide a face group | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Alt</kbd>+click it |
| Show everything | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+click the background |
| Hide outside a rectangle, lasso or circle | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag (add <kbd>Alt</kbd>: hide inside); **Select Rectangle**, **Select Lasso** or **Select Circle** in **Tool > Visibility** |
| Grow or shrink what is shown by one ring of faces | <kbd>Ctrl</kbd>+<kbd>]</kbd> (or <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>X</kbd>) grows, <kbd>Ctrl</kbd>+<kbd>[</kbd> shrinks (with something hidden); **Grow visible** and **Shrink visible** in **Tool > Visibility** |
| Select a Part | <kbd>Alt</kbd>+click it in the view (<kbd>Shift</kbd>+<kbd>Alt</kbd>+click, or a triple-click on another Part: select and frame it) |
| Sculpt the Part under the cursor | <kbd>Alt</kbd>+<kbd>Q</kbd> (every input style; the view stays put) |
| Move, scale or rotate with the Gizmo | <kbd>W</kbd>, <kbd>E</kbd> or <kbd>R</kbd>, then drag a handle; hold <kbd>Shift</kbd> to snap (15 degrees, the grid, 10%) |
| Move the gizmo only | <kbd>Alt</kbd>+drag a gizmo handle |
| Put the gizmo's pivot on the model | <kbd>Alt</kbd>+click the model in Move, Scale or Rotate mode |
| Pan, zoom or orbit with a button | Drag on **Move**, **Zoom** or **Rotate** on the right shelf |
| Help on any control | Hold <kbd>Ctrl</kbd> and point at it (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>: scripting parameters) |
| Assign a shortcut | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+click any button, then press the key |
| Move or remove shelf items | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+drag (with **Customize Shelves** on) |
| Tablet pressure | Used automatically when a pen is detected (**Pressure > Strength** / **Pressure > Size**) |
| Open files | Drop a model (`.obj`, `.glb` ...), project, brush (`.sfbrush`), splat capture or image onto the window |

## Keys inside pop-ups and panels

Some keys only mean something while a pop-up or panel has the keyboard.

### Brush picker (B)

| Key | Action |
|---|---|
| A letter | Keep the brushes whose names start with the letters typed so far |
| The highlighted letter on a tile | Pick that brush (<kbd>B</kbd> <kbd>S</kbd> <kbd>T</kbd> = Standard) |
| <kbd>Backspace</kbd> | Take back one letter |
| <kbd>Enter</kbd> | Pick the first match |
| <kbd>Esc</kbd> | Close |

### Sliders at the cursor (S, U, I, O)

| Key | Action |
|---|---|
| Digits and <kbd>.</kbd> | Type a value |
| <kbd>Enter</kbd> | Apply the typed value and close |
| <kbd>Esc</kbd> | Close without applying a typed value |

### Command palette (F3)

| Key | Action |
|---|---|
| <kbd>Up</kbd> / <kbd>Down</kbd>, <kbd>Page Up</kbd> / <kbd>Page Down</kbd> | Choose a row |
| <kbd>Enter</kbd> | Run it |
| <kbd>Shift</kbd>+<kbd>Enter</kbd> | Open a command with parameters in the console to edit them |
| <kbd>Esc</kbd> | Close |

### Console (`)

| Key | Action |
|---|---|
| <kbd>Enter</kbd> | Run the line (statements separated by `;`) |
| <kbd>Tab</kbd> | Complete a command or parameter name; press again to list the candidates |
| <kbd>Up</kbd> / <kbd>Down</kbd> | Walk through earlier lines (the last 200 are remembered between sessions) |

### Shortcut capture (Ctrl+Alt+click)

| Key | Action |
|---|---|
| Any key or chord | Becomes the new shortcut (taken from another action if it had it) |
| <kbd>Backspace</kbd> or <kbd>Delete</kbd> | Remove the shortcut |
| <kbd>Esc</kbd> | Cancel |

## Classic sculpting keys

With **Edit > Preferences > Input > Style** on **Classic**, the keys and gestures work. The choice
saves itself. Compared with the table above, these change:

| To | SculptForge style | classic |
|---|---|---|
| Pick one of the first ten brushes | <kbd>1</kbd> to <kbd>9</kbd>, <kbd>0</kbd> (Standard, Clay, Smooth, Move ...) | No key: the number keys are free |
| Save Snapshot | No key | <kbd>9</kbd> |
| Slider at the cursor on <kbd>I</kbd> | Falloff (as <kbd>O</kbd>) | Colour intensity |
| <kbd>Ctrl</kbd>+drag on the background with nothing masked | Zooms | Draws a mask rectangle (one that misses the model clears the mask) |
| Zoom drags (<kbd>Ctrl</kbd>+right-drag, <kbd>Alt</kbd>+drag then release) | Up zooms in | Up zooms out |

Everything else, from the <kbd>B</kbd> brush letters and <kbd>S</kbd> / <kbd>U</kbd> / <kbd>O</kbd> to the
<kbd>Ctrl</kbd> and <kbd>Ctrl</kbd>+<kbd>Shift</kbd> gestures, is the same in both styles. The **Maya** style keeps
these the Classic sculpting keys and changes only the view controls (<kbd>Alt</kbd>+left, middle and right drags).

## Maya keys

With **Edit > Preferences > Input > Style** on **Maya** (#32), the view works as in Maya, on the model or beside it, as
long as <kbd>Alt</kbd> is the only key held:

| To | Maya style |
|---|---|
| Rotate | <kbd>Alt</kbd>+left-drag |
| Pan | <kbd>Alt</kbd>+middle-drag |
| Zoom | <kbd>Alt</kbd>+right-drag **sideways**: right zooms in, left zooms out, as Maya's own dolly; the mouse wheel zooms toward the pointer |
| Roll (turn about the view axis) | Hold <kbd>Alt</kbd>, then add <kbd>Ctrl</kbd>, and left-drag left or right |
| Frame the active Part | <kbd>Alt</kbd>+<kbd>F</kbd> (also <kbd>Numpad .</kbd>) |
| Reset the view | <kbd>Alt</kbd>+<kbd>H</kbd>: from the front, upright, in perspective, the whole model in view |
| Invert the brush (subtract) | Hold <kbd>Ctrl</kbd> while sculpting |
| Paint a mask / erase it | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+drag / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Shift</kbd>+drag |
| Smooth | Hold <kbd>Shift</kbd> while sculpting |
| Visibility gestures | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>, as in the other styles |

The roll needs <kbd>Alt</kbd> first: press <kbd>Ctrl</kbd> first (or both together) and <kbd>Ctrl</kbd>+<kbd>Alt</kbd>
masks as before, on the model, and clears the mask beside it.

**Edit > Preferences > Input > Orbit around the pointer** (on for new installs, every style) turns the view about the point
of the model under the pointer when a rotation starts over it; over the background, about the middle of the view.

**Edit > Preferences > Input > Wheel zooms toward the pointer** (#134) keeps the point of the model under the pointer
where it is while the wheel zooms; beside the model it zooms toward the pointer at the model's depth. Choosing the Maya
style turns it on and the other styles turn it off (they zoom toward the middle of the view); the box changes it in
any style.

Maya's default dolly follows a sideways drag, so that is the default here too. **Edit > Preferences > Input > Zoom
drag** switches it to **Up and down** (drag up to zoom in) if you set Maya up that way. **Invert zoom**, in every
style, turns zoom drags around (the mouse wheel stays as it is).

## Blender keys

With **Edit > Preferences > Input > Style** on **Blender** (also at the top of the Controls window, <kbd>F1</kbd>), the
view and the sculpt keys work as in Blender 4.2 and later, Sculpt Mode (with 5.1's Alt mask). Compared with the table above, these
change in the Blender style:

| To | Blender style |
|---|---|
| Rotate | Middle-drag, or <kbd>Alt</kbd>+left-drag beside the model (everywhere with **Edit > Preferences > Input > Emulate 3 Button Mouse**, for pens and trackpads), or left-drag beside the model |
| Pan | <kbd>Shift</kbd>+middle-drag, or <kbd>Alt</kbd>+<kbd>Shift</kbd>+left-drag |
| Zoom | Mouse wheel, <kbd>Ctrl</kbd>+middle-drag (up: closer), <kbd>Alt</kbd>+<kbd>Ctrl</kbd>+left-drag, <kbd>Numpad Plus</kbd> / <kbd>Numpad Minus</kbd> |
| Invert the brush (subtract) | Hold <kbd>Ctrl</kbd> while sculpting |
| Mask / unmask | <kbd>Alt</kbd>+drag / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+drag on the model (Blender 5.1 and later), or the Mask brush (<kbd>M</kbd>) |
| Smooth | Hold <kbd>Shift</kbd> while sculpting |
| Front, right, top view | <kbd>Numpad 1</kbd>, <kbd>Numpad 3</kbd>, <kbd>Numpad 7</kbd>; with <kbd>Ctrl</kbd>: back, left, bottom |
| Orthographic on or off | <kbd>Numpad 5</kbd> (the axis views turn it on until you rotate again) |
| Orbit in 15 degree steps, the other side | <kbd>Numpad 4</kbd> <kbd>Numpad 6</kbd> <kbd>Numpad 8</kbd> <kbd>Numpad 2</kbd>, <kbd>Numpad 9</kbd> |
| Frame the active Part / everything | <kbd>Numpad .</kbd> / <kbd>Home</kbd> |
| Pick the Part to sculpt | <kbd>Alt</kbd>+<kbd>Q</kbd> over it (Blender's Switch Object; <kbd>Alt</kbd>+click masks in this style), or a triple-click on it |
| Brush radius / strength | <kbd>F</kbd> / <kbd>Shift</kbd>+<kbd>F</kbd> (drag, or type a number) |
| Draw, Smooth, Pinch, Inflate, Grab (Move) | <kbd>V</kbd>, <kbd>S</kbd>, <kbd>P</kbd>, <kbd>I</kbd>, <kbd>G</kbd> |
| Clay Strips (Clay Block), Crease, Tendril, Scrape (Flatten) | <kbd>C</kbd>, <kbd>Shift</kbd>+<kbd>C</kbd>, <kbd>K</kbd>, <kbd>Shift</kbd>+<kbd>T</kbd> |
| Mask brush | <kbd>M</kbd>, then drag to mask and <kbd>Ctrl</kbd>+drag to unmask; <kbd>M</kbd> again goes back to your brush |
| Clear / invert the mask | <kbd>Alt</kbd>+<kbd>M</kbd> / <kbd>Ctrl</kbd>+<kbd>I</kbd> |
| Hide or cut with a rectangle or lasso | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag, as in the other styles (add <kbd>Alt</kbd>: inside); <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+click the brush tile or <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>B</kbd> picks the shape, a [Cut](cut.md) shape too |
| Hide the face group under the cursor | <kbd>H</kbd>; <kbd>Shift</kbd>+<kbd>H</kbd> shows only it (again: everything); <kbd>Alt</kbd>+<kbd>H</kbd> shows everything |
| Lower / higher subdivision level | <kbd>Alt</kbd>+<kbd>1</kbd> / <kbd>Alt</kbd>+<kbd>2</kbd> (<kbd>Shift</kbd>+<kbd>D</kbd> / <kbd>D</kbd> still work) |
| Swap colours / sample colour | <kbd>X</kbd> / <kbd>Shift</kbd>+<kbd>X</kbd> |
| Smooth stroke (Lazy Stroke) | <kbd>Shift</kbd>+<kbd>S</kbd> (or <kbd>L</kbd>) |
| Wireframe | <kbd>Shift</kbd>+<kbd>Z</kbd> |

Choosing the Blender style also sets **Rotation** to **Turntable**, as Blender orbits; change it back under
**Edit > Preferences > Input** if you like. Blender's face sets are SculptForge's face groups, and its brushes map to
the nearest SculptForge brush.

**Symmetry X**, **Paint** and the material picker have no key in the Blender style (they are on the shelves); give
them one with <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+click. Laptops without a numpad: turn on
**Edit > Preferences > Input > Emulate Numpad** and the number row works as the numpad.

The numpad views (<kbd>Numpad 1</kbd>, <kbd>3</kbd>, <kbd>7</kbd>, <kbd>5</kbd> ...) work in every style.

### Your own Blender keymap

If you changed Blender's keys, export them in Blender (**Edit > Preferences > Keymap**, the **Export...** button next
to the keymap name) and in SculptForge choose **Import Blender keymap...** under **Edit > Preferences > Input** or at
the top of the Controls window. SculptForge switches to the Blender style and takes, from the file's 3D View and
Sculpt keymaps, the keys of every action it has an equivalent for: the views, the brushes above, the radius and
strength, the mask, hiding, subdivision levels, undo and redo. Mouse buttons and keys for things SculptForge doesn't
have are left alone; the status bar says how many keys it took.

The file is read as text and never run. The keys save themselves; **Reset layout and shortcuts** goes back to the
defaults.

## Classic sculpting keys that work differently

Most classic sculpting keys and gestures work in SculptForge with the [Classic sculpting keys](#classic-sculpting-keys). The few that
differ even then, because the feature works differently or doesn't exist yet:

| Classic key | SculptForge |
|---|---|
| <kbd>P</kbd> (perspective) | <kbd>P</kbd> is the Paint brush; <kbd>Numpad 5</kbd> switches to an orthographic view |
| <kbd>T</kbd> (Edit mode) | Always in Edit mode: there is no 2.5D canvas |
| <kbd>W</kbd> / <kbd>E</kbd> / <kbd>R</kbd> (move, scale and rotate line) | The Gizmo (see [Gizmo](gizmo.md)) |
| <kbd>1</kbd>, <kbd>2</kbd>, <kbd>3</kbd> (replay and record strokes) | Not yet |
| <kbd>N</kbd> (list the Parts) | **Tool > Parts** in the right tray |
| <kbd>F1</kbd> to <kbd>F6</kbd> (pop-ups) | <kbd>F1</kbd> is the Controls window, <kbd>F3</kbd> the command palette; <kbd>B</kbd>, <kbd>M</kbd> and the left-shelf tiles pop up brushes, strokes, alphas and materials |
| <kbd>Ctrl</kbd>+<kbd>E</kbd> (edge loop), <kbd>Ctrl</kbd>+<kbd>U</kbd> (reload script) | Export GLB and Send to Unreal |
| <kbd>H</kbd> (hide the script window) | <kbd>`</kbd> toggles the console |

See [Quick tour for experienced sculptors](quick-tour.md) for the whole list.

## See also

- [The interface](interface.md)
- [Navigating the view](navigation.md)
- [Masking](masking.md)
- [Face Groups and visibility](face-groups.md)
