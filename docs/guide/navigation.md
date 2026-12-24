# Navigating the view

![Turning the view around a sculpted head](images/hero-view-keys.jpg)

This chapter explains how to rotate, pan and zoom the camera with a mouse, a pen, the right-shelf buttons or a
3Dconnexion SpaceMouse, how to frame the model, and which display toggles help while you sculpt.

## How the camera works

The camera orbits around a target point. By default rotation is **free**: dragging turns the model about the screen's
own axes, so it follows the cursor and can roll right over the top.

Hold <kbd>Shift</kbd> while rotating to snap to the nearest front, back, side, top or bottom view; let go of
<kbd>Shift</kbd> and the drag carries on from where the cursor is. If you prefer the model to stay upright, as in
Blender or Maya, set **Edit > Preferences > Interface > Rotation** to **Turntable**: sideways drags then turn the
model around its vertical axis and up-down drags tilt it, stopping just short of looking straight down or up.

### Orbit lock

**View > Orbit lock** picks how a rotation drag turns the view, one key each:

| Lock | Key | A rotation drag |
|---|---|---|
| **Free** | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> | turns about the screen's axes (the default, as above) |
| **Y (turntable)** | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>Y</kbd> | keeps the model upright: the **Turntable** rotation above |
| **X** | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>X</kbd> | turns about the world X axis only: from the front, an up or down drag tips the model towards you or away, and sideways drags do nothing |
| **Z** | <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> | turns about the world Z axis only: from the front, a drag around the middle of the view turns the model like a wheel; from the side, an up or down drag tips it |

With X or Z locked, only the part of the drag that moves across the axis on screen counts, so the axis itself never
moves: nothing drifts, however long you drag. <kbd>Shift</kbd> still snaps to the nearest side view.

The axis gizmo shows the lock: the locked axis runs through its disc in its colour, and a small lock with the axis
letter sits at the disc's lower right. The lock is the same setting as **Edit > Preferences > Interface > Rotation**,
saved with your preferences; scripts and the console use `orbit_lock axis=free|y|x|z`.

![View > Orbit lock: the X lock picked in the View menu, the axis gizmo with X through its disc and the lock badge](images/orbit-lock.jpg)

Panning moves the target; zooming moves the camera closer to it or further away. The view is a perspective
view with a 35 degree field of view, or orthographic (<kbd>Numpad 5</kbd>): no foreshortening, so sizes don't
shrink with depth. The front, side and top views (<kbd>Numpad 1</kbd>, <kbd>3</kbd>, <kbd>7</kbd>) switch to
orthographic until you rotate again, as in Blender.

The X / Y / Z gizmo in the top left of the canvas (**Sculpt > Draw & Tablet > Camera > Axes**) shows the world axes as
the camera sees them, on a soft disc that keeps them readable on dark and light backgrounds. The positive ends are
filled circles with their letter, the negative ends smaller rings; the ends pointing away from you are smaller and
fainter, and the nearest is drawn on top. Click an end to look from that side, as in Blender: **X** the right view,
**Y** the top, **Z** the front, and the ring at the other end of each axis the left, bottom or back view.

Click the same end again for the opposite view (Front, then Back). These are orthographic like the numpad views. The
end under the pointer gets a ring (a negative end shows its letter), and on an exact side view its name shows under
the axes.

Drag on the disc between the ends to orbit.

**Orientation widget** (**Sculpt > Draw & Tablet > Camera > Corner gizmo > Orientation**, the SculptForge layout's default):
the same axes through a ball of dark glass, a dot at each end and no letters. Click a dot to look from that side
(orthographic, like the numpad views; the dot facing you again shows the opposite side): the camera glides there in a
short eased move (none with **Edit > Preferences > Interface > Reduce motion**). The dot under the pointer lights up in
the accent and its side is named under the disc. Drag the ball or the disc to orbit; double-click a dot to frame the
model. **Corner gizmo** picks the widget, the X / Y / Z axes (the Classic layout's default) or **Hidden**, and
**Position** puts the corner gizmo (and the View Figure) at the top left or the top right; both choices are kept in
the preferences.

**Sculpt > Draw & Tablet > Camera > Gizmo size** makes the axes **Small**, **Medium** (the default) or **Large**; they grow with the
UI scale too, and clicking an end works at every size. **View Figure** (beside **Axes**; shown for a new profile, except in a phone-sized window (a shorter side under 520 points; an iPad shows it); **Sculpt > Draw & Tablet > Camera > View Figure** turns it off and on) adds a small
head in the corner that turns with the camera, so you can tell front from back at a glance: a calm head with a strong brow,
a nose wedge, a jaw and chin, and ears, lit from the upper left with a thin rim and outline, so it reads even at the Small
size and scales with the gizmo size. Click it to look from the nearest side: the front, back, left, right, top or bottom view, orthographic like the
axes. Under it, **Head**, **Planar head**, **Skull**, **Anvil** and **Model** choose what the figure is: the soft head (the default), a head of
flat planes, a skull built into SculptForge, an anvil built into SculptForge (its horn is the front), or a model of your own. A right click on the figure opens the same choices in a small menu, with **Hide View Figure** at its end (a **Show View Figure** button then waits where the figure was for a few seconds; **Show View Figure** is also in Search, F3, and the checkbox is under **View Figure** in the Camera section; a right-drag on the figure still turns the view). **Use active Part** makes a small copy of the active Part the figure, and **Choose
OBJ...** does the same with an .obj file; the model is reduced to a few thousand triangles and fitted to the corner, your Part
is not changed, and the choice is kept in the preferences.

**Sculpt > Draw & Tablet > Camera > Screencast keys** (off until you turn it on) is for talks and tutorials: the keys you
press (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> shows as one entry), the mouse buttons (with the modifiers held), the
scroll wheel and the pen's tip and buttons appear in a small stack at the bottom right of the canvas, stay while held
and fade a moment after you let go. Nothing you type into a text field is ever shown: while a field has the keyboard the
keys are not displayed at all (the buttons still are).

Navigation starts only on the canvas. A drag that begins on a shelf, a tray or a palette never moves the
camera.

> **Blender:** with **Edit > Preferences > Input > Style** on **Blender**, middle-drag rotates, <kbd>Shift</kbd>+middle-drag
> pans and <kbd>Ctrl</kbd>+middle-drag zooms. With a pen or a trackpad, <kbd>Alt</kbd>+left-drag beside the model
> does the same (add <kbd>Shift</kbd> to pan, anywhere; <kbd>Ctrl</kbd> to zoom); on the model it masks, as in
> Blender 5.1 and later. Turn on **Edit > Preferences > Input > Emulate 3 Button Mouse** to make <kbd>Alt</kbd>+left-drag
> turn the view everywhere, as that Blender preference does. The numpad views, <kbd>Numpad .</kbd> and <kbd>Home</kbd> frame as in Blender. See
> [Blender keys](shortcuts.md#blender-keys).

On a new install a line along the bottom of the view says how to sculpt, turn, zoom, move and undo in the words of your input (mouse, the Blender
or Maya style, or fingers). It goes away once you have turned and zoomed the view by hand; **Edit > Preferences > Hints > How to turn, zoom and undo**
brings it back.

## Mouse and pen

| To | Do this |
|---|---|
| Rotate | Left-drag on the background, or right-drag anywhere on the canvas; add <kbd>Shift</kbd> to snap to an axis view. Started over the model, the view turns about the point under the pointer; beside a small model that is off-centre, about your last stroke or the model (**Edit > Preferences > Input > Orbit around the pointer**; on for new installs) |
| Roll (turn about the view axis) | <kbd>Shift</kbd>+click the background, let go of <kbd>Shift</kbd>, then drag (Maya style: hold <kbd>Alt</kbd>, add <kbd>Ctrl</kbd>, left-drag sideways) |
| Pan | <kbd>Alt</kbd>+left-drag on the background, <kbd>Alt</kbd>+right-drag, or middle-drag |
| Zoom | Mouse wheel (toward the middle of the view, or toward the pointer with **Edit > Preferences > Input > Wheel zooms toward the pointer**, on in the Maya style); <kbd>Alt</kbd>+left-drag on the background, then let go of <kbd>Alt</kbd> and keep dragging; <kbd>Ctrl</kbd>+right-drag; <kbd>Ctrl</kbd>+middle-drag; <kbd>Ctrl</kbd>+left-drag on the background when nothing is masked (not with the Classic sculpting keys) |
| Frame the model | <kbd>F</kbd> (Blender style: <kbd>Home</kbd>), or **Frame** on the right shelf. Classic sculpting keys, several Parts: <kbd>F</kbd> frames the active Part, <kbd>F</kbd> twice quickly frames the whole scene (**Frame scene** can take a key of its own). Press <kbd>F</kbd> again within a second and a half, without moving the view, and the model's outline as you see it from this angle fills the free part of the view edge to edge (about 1% to spare, perspective or orthographic); a third press goes back to the normal margin |
| Front, right, top view | <kbd>Numpad 1</kbd>, <kbd>Numpad 3</kbd>, <kbd>Numpad 7</kbd>; <kbd>Ctrl</kbd> for the back, left and bottom |
| Front, side, top or bottom view with the mouse | Click an end of the axis gizmo in the canvas corner, or a dot of the orientation widget (it glides there) |
| Orthographic on or off | <kbd>Numpad 5</kbd> |
| Turn in 15 degree steps | <kbd>Numpad 4</kbd> / <kbd>Numpad 6</kbd> (around), <kbd>Numpad 8</kbd> / <kbd>Numpad 2</kbd> (over); <kbd>Numpad 9</kbd>: the other side |
| Frame the active Part | <kbd>Numpad .</kbd> (Maya style: also <kbd>Alt</kbd>+<kbd>F</kbd>) |
| Centre the view on the pointer | <kbd>Alt</kbd>+middle click (press and let go without dragging; every key style): the point under the pointer slides to the middle of the view, the zoom and the angle stay, and the view then turns about that point. Off the model it centres on that spot of the background. **Centre view on the pointer** in the Controls window (<kbd>F1</kbd>) can take a key, which does the same wherever the pointer is |
| Reset the view | Maya style: <kbd>Alt</kbd>+<kbd>H</kbd> (front, upright, everything in view); any style: **Reset view** in the Controls window (<kbd>F1</kbd>), where you can give it a key |
| Frame one Part | <kbd>Shift</kbd>+<kbd>Alt</kbd>+click it, or triple-click another Part (it becomes the active Part) |
| Sculpt from the background | Turn on **Edit > Preferences > Input > Start strokes off the model**, **View > Lock camera**, or press <kbd>Shift</kbd>+<kbd>L</kbd>: a left-drag that starts beside the model sculpts once it reaches the surface |
| Move the camera with Space held | Turn on **Edit > Preferences > Input > Hold Space and drag to move the camera**, then hold <kbd>Space</kbd>: left-drag rotates, right- or middle-drag pans, <kbd>Ctrl</kbd>+drag zooms, anywhere on the canvas (on the model too) |
| Fly through the scene | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> (**Fly**; the key is yours to change in **Edit > Preferences > Navigation**): <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> move, <kbd>Q</kbd> / <kbd>E</kbd> go down and up, the mouse looks around, the wheel sets the speed, <kbd>Shift</kbd> is faster, <kbd>Esc</kbd> or a click lands. See *Fly through the scene* below |
| Hold a key of your own to rotate, pan or zoom | **Edit > Preferences > Navigation**: give **Hold to orbit**, **Hold to pan** and **Hold to zoom** a key each (no key by default). Hold it and drag anywhere on the canvas, with any mouse button or the pen: the view moves and nothing is sculpted. The same panel binds a mouse button plus <kbd>Ctrl</kbd>, <kbd>Shift</kbd> or <kbd>Alt</kbd> to a move, and sets the pen's side buttons |

Zoom drags: drag up to come closer, down to back away. With the Classic sculpting keys (**Edit > Preferences > Input**)
they go: drag up to zoom out, down to zoom in.

**Hold Space and drag to move the camera** is off by default, because with the Classic sculpting keys <kbd>Space</kbd> opens the
Quick Menu. With it on, <kbd>Space</kbd> no longer opens the Quick Menu (a right click still does), and a space typed in
a text field is never taken.

### Navigation bindings

**Edit > Preferences > Navigation** keeps the camera's bindings in one place, for left-handed and tablet users who want
to navigate from whichever hand rests on the keyboard. Nothing in it is set until you choose it, so every key style keeps
its own gestures:

- **Hold keys.** Click the key button beside **Orbit**, **Pan** or **Zoom** and press any key (or two keys with the **>>**
  button, as in Hotkeys). While that key is held, a drag anywhere on the canvas, with any mouse button or the pen's tip,
  is that camera move: it never sculpts, and the drag goes on until you let the button go, even if you release the key
  first. While the key is down, a label in the status bar (**HOLD TO ORBIT**, **HOLD TO PAN** or **HOLD TO ZOOM**, beside
  **CAMERA LOCKED**'s place) names the move, and it goes when you let go. In the SculptForge layout it never moves or hides an item in the bar: it has a
  place of its own where the bar is wide enough (kept free while a hold key is bound), and in a narrower bar it stands in for the status text until you let go. A key typed into a text field is never taken.
  Pressed on its own, the key shows what to do in the status bar.
- **Drag gestures.** Pick a mouse button (**Left**, **Middle** or **Right**) and turn on <kbd>Ctrl</kbd>, <kbd>Shift</kbd>
  or <kbd>Alt</kbd> beside it. That exact combination drags the move, before anything the key style does with the button.
  The left button needs a modifier, because a plain left drag sculpts.
- **Warnings.** A hold key another action also has shows in the warning colour, and a line under the list says what a
  gesture takes over (for example, <kbd>Shift</kbd>+middle-drag already pans) or that two moves share one gesture (the
  first in the list wins). You can keep it: the panel only tells you.
- **View keys** lists Frame, Reset view and the orbit, pan and zoom step keys with the same key buttons as Hotkeys.
- **Pen buttons** sets the pen's side buttons as **Edit > Preferences > Tablet** does; **Zoom view** joins Rotate view and Pan view.
- **Navigation defaults** unbinds the hold keys, clears the gestures, puts the view keys back to the key style's defaults
  and the pen's buttons back to the Tablet defaults. Other shortcuts stay as they are. Everything saves itself.

**Start strokes off the model** (also **View > Lock camera**) is off by default. With it on (a label at the top of the
canvas says so, and in the SculptForge layout the status bar shows **CAMERA LOCKED**), a left-drag on the background
no longer rotates: it waits, and the brush starts where the cursor first reaches the model, so strokes that begin at
the silhouette never turn the view by accident. <kbd>Ctrl</kbd> (mask) and <kbd>Shift</kbd> (smooth) strokes start the
same way, and a <kbd>Ctrl</kbd>+click on the background still inverts the mask. An <kbd>Alt</kbd> (subtract) drag
waits for the surface too, and <kbd>Alt</kbd> pressed or let go while a stroke runs switches between adding and
subtracting from the next dab on. A left-drag that begins over another visible Part (or a few points off the active
one) never turns or pans the view, whatever this setting says: it waits the same way. The exception is **X-Ray** (Parts panel): the other Parts are
see-through then, and a drag that starts on one turns the view as from the background (a reference model laid over the
Part you sculpt). That includes a stroke that begins a few points outside the sculpted Part but on the see-through one:
it turns the view instead of waiting, so start inside the Part when you work the silhouette. **Orbit around the pointer**
never puts its pivot on a see-through Part. With Lock camera on, **Orbit around the pointer** also ignores the Parts that are not active: a rotation that starts over
another Part (a reference model that has to stay in view) turns the view as it would from the background, so that Part
never moves the pivot.

To move the view, right-drag (a pen's lower button is a right click by default), <kbd>Alt</kbd>+drag to pan (with
Lock camera off),
middle-drag, or hold <kbd>Space</kbd> if **Hold Space and drag to move the camera** is on; with the Blender or Maya
style, <kbd>Alt</kbd>+left-drag rotates as before. With a pen that has no buttons and the Classic or SculptForge
style, press <kbd>Shift</kbd>+<kbd>L</kbd> to turn it off while you rotate, or turn on Hold Space. Lasso Mask,
Rectangle Mask and the <kbd>Ctrl</kbd>+<kbd>Shift</kbd> hide and show shapes work as before.

**Floor grid** (**View > Floor grid**, also **Tool > Viewport Look**; off by default, remembered) draws a faint grid
on the floor the model stands on: its lowest point, with the up axis (Y) standing on it. It helps judge perspective
and tilt and line up Parts; the red line is the X axis, the blue one Z.

The floor moves when a stroke or a move ends (not during it). **Floor grid at Y=0** (next to it; off by default,
remembered) keeps the grid at the world's height zero instead, a fixed reference while you move Parts up and down or
work on a base: a Part below it then shows through the grid from above. In the Classic layout its row shows with
**Edit > Preferences > Interface > Show newer menu rows** (the command palette and a hotkey reach it either way, and once
it is on the row stays). The squares step up by ten as you zoom out, and
the grid fades into the distance; it never draws over the model, even seen from below.

"Background" means any part of the canvas where the cursor isn't over the model. A left-drag that starts on
the model sculpts instead, so with a pen or a one-button mouse, start rotations beside the model. When the
model fills the view, zoom out a little or use the right-shelf buttons.

> **Note:** <kbd>Ctrl</kbd>+left-drag on the background clears the mask when something is masked (and
> <kbd>Ctrl</kbd>+click there inverts it); while nothing is masked it zooms (with the Classic sculpting keys it draws a mask rectangle instead). Use the wheel or
> <kbd>Ctrl</kbd>+middle-drag to zoom on a masked model. See [Masking](masking.md).

On macOS, <kbd>Cmd</kbd> works wherever this guide says <kbd>Ctrl</kbd> for these gestures, except
<kbd>Ctrl</kbd>+middle-drag, which needs <kbd>Ctrl</kbd> itself.

## Touch screens and trackpads

Two fingers on the model navigate; they never sculpt.

| Gesture | Touch screen | Trackpad |
|---|---|---|
| Spread or pinch two fingers | Zoom in or out | Zoom in or out, about the point under the pointer |
| Twist two fingers | Roll the view with them | Roll the view with them |
| Slide two fingers | Pan | Zoom (as the scroll wheel) |
| One finger | Sculpt, as with the mouse | Moves the pointer |

On a trackpad the model follows your fingers' spread, and a two-finger slide zooms gently, by how far you slide;
the glide after you lift fades out quickly. A slide never zooms twice, even when the fingers drift apart a little.
A twist starts rolling once the fingers have turned about 10 degrees, so a pinch doesn't tilt the view by accident.
With a rotation lock on (Turntable, X axis or Z axis), a twist does nothing: the view stays upright, and a pinch still zooms. If the roll goes against your fingers, turn on **Edit > Preferences > Input > Invert twist**.
On a touch screen a single finger waits a moment for a second one before it sculpts; if the second finger lands
after a stroke has started, the stroke ends there and the fingers take over the view (one undo removes the stroke).

### Fingers navigate, pen sculpts

On a touch screen with a pen, **Edit > Preferences > Input > Fingers navigate, pen sculpts** hands the model to the
pen and the view to your fingers:

| Input (on the 3D view) | Does |
|---|---|
| Pen | Sculpts, as always |
| One finger, dragging | Turns the view (orbit) |
| Two fingers | Pan, pinch to zoom, twist to roll |
| Tap with two fingers | Undo |

A finger that lands while the pen is near, or just after it leaves, is a resting hand and is ignored. The setting
starts on once a pen has been used on the computer, and off before that; turn it on or off yourself and your choice
stays. On Android it starts off (a finger sculpts); the same switch changes it. A one-finger drag on the orientation
widget in the corner still works as before.

### Touch gestures: taps and the three-finger drag

Quick taps and a three-finger drag on the model do the everyday jobs without a button. They are on by default on
Android and off on a desktop touch screen; each has its own switch under **Edit > Preferences > Input > Touch gestures**.

| Gesture (on the 3D view) | Does |
|---|---|
| Tap with two fingers | Undo |
| Tap with three fingers | Redo |
| Tap with four fingers | Fullscreen on or off (on Android, which is always fullscreen: hide or show the panels, a clean canvas) |
| Drag three fingers up or down | Brush Size: up bigger, down smaller |
| Drag three fingers left or right | Intensity: right stronger, left weaker |

A tap is short and still: all the fingers land together (within about a quarter of a second), stay put and lift within about a third of a second. Fingers
that slide, pinch or twist, or rest longer, navigate as before and never undo anything. A hand of five fingers is
ignored. The three-finger drag locks to up and down or to left and right as soon as it starts, so it changes only
one of Size and Intensity; the new value shows on screen as you drag. Trackpads keep their own system gestures.

## The right-shelf navigation buttons

The right shelf has three buttons you **drag on** rather than click. They are handy with a pen,
on a laptop trackpad, or when the model fills the canvas and there is no background to drag on.

![The right shelf: Frame, Move, Zoom and Rotate, then the display toggles](images/right-shelf.jpg)

| Button | Drag on it to |
|---|---|
| **Frame** | (click) Fit the whole scene in the view (<kbd>F</kbd>) |
| **Move** | Pan the view |
| **Zoom** | Zoom: drag up to come closer, down to move away |
| **Rotate** | Orbit the view |

The button stays orange while you drag. **Frame** is also in the **View** menu and **Sculpt > Symmetry & Gizmo**.

## SpaceMouse (experimental)

A 3Dconnexion SpaceMouse lets one hand move the view while the other holds the pen. SculptForge reads it
directly as a USB device, without 3Dconnexion's driver or SDK, so this is **experimental**: it has been tested
with simulated input only, not yet with a real SpaceMouse. Tell us how it works with yours
([GitHub issue #6](https://github.com/islandmed/SculptForge/issues/6)).

Plug it in and it works: **Edit > Preferences > Input** shows its name under **SpaceMouse (experimental)**, with live
bars for its six axes. The model moves the way you move the cap, and turns about the same point the mouse
orbits around (the camera's target: **Frame** sets it to the scene's centre, and panning moves it).

| Move the cap | The view |
|---|---|
| Push left / right | Pans left / right |
| Pull up / push down | Pans up / down |
| Pull towards you / push away | Zooms in / out |
| Twist | Turns the model around |
| Tilt towards you / away | Tips the model's top towards you / away |
| Roll left / right | Rolls the model on screen (not with **Lock rotation to turntable**) |
| Left side button | **Frame** |
| Right side button | **Front view** |

The speed is the same whatever the frame rate: holding the cap for a second turns the model just as far on a slow
machine as on a fast one. It works in every input style (SculptForge, classic, Blender, Maya) and while a stroke is
held: the stroke keeps going, sculpting wherever the pen points on the turned model. Many people stop moving the
pen while they turn the view, and that works best, but you don't have to.

**Edit > Preferences > Input > SpaceMouse:**

- **Use SpaceMouse**: off ignores it completely, buttons too.
- **Speed**: how fast the view moves for the same push.
- **Dead zone**: how far the cap must move before anything happens (8% by default), so a hand resting on it
  doesn't drift the view. The live bars turn orange once an axis is past it.
- **Lock rotation to turntable**: the model stays upright; twisting turns it about the world's up axis and
  rolling the cap does nothing.
- **Hold during strokes** (on by default): while you sculpt, paint or mask, the SpaceMouse leaves the view alone and
  its buttons do nothing, so a hand resting on the cap never moves the model under the pen. Turn it off to turn
  the view mid-stroke.
- **Stop when the cap stops reporting** (on by default): some older models never tell the computer that the cap
  was let go, which would leave the view drifting at the last speed. A cap whose six axes have not changed at all
  for a third of a second counts as let go; a cap pushed all the way to its stop never does. Turn it off only if a
  very steady push stops the view.
- **Dominant axis**: only the direction you push the most moves the view, so a twist doesn't also pan a little.
- **Invert**: reverse any of the six moves (Pan X, Zoom, Pan Y, Tilt, Roll, Spin). If a direction feels wrong on
  your model of SpaceMouse, flip it here.
- **Left button**, **Right button** (and **Button 3** onwards on models with more): Frame, Frame Part, the
  axis views, Orthographic, Undo, Redo or Nothing. For any other action (a pie menu, the Quick Menu, a brush), bind the
  button in **Edit > Preferences > Hotkeys** like a controller button: see
  [Controller buttons](shortcuts.md#controller-buttons).
- **SpaceMouse defaults** puts everything back.

These settings save themselves.

**If SculptForge doesn't see it** (Preferences says "No SpaceMouse found"):

- **Windows:** 3Dconnexion's driver, 3DxWare, can keep the device to itself, and may also move the view on its
  own as it does in other programs. Quit 3DxWare (its tray icon, or stop the **3DxService** service in Task
  Manager > Services), unplug the SpaceMouse and plug it back in. Without 3DxWare, Windows treats the SpaceMouse as
  a game controller, which is how SculptForge reads it. If SculptForge sees the SpaceMouse with 3DxWare running,
  give the buttons a job in only one of the two places, or one press does two things.
- **macOS:** the same applies to 3DxWare for Mac (its DriverKit extension): quit it (or uninstall it). If the
  driver had the device to itself when SculptForge started, SculptForge tries to open it again every few seconds, so
  it picks the SpaceMouse up once the driver lets go; if it doesn't, plug the SpaceMouse in again.
  Suspending the driver isn't enough: suspended, it can still move the pointer and scroll while you push the cap.
- **Linux:** if **spacenavd** is running, it normally opens the device exclusively. SculptForge may still list
  the SpaceMouse but get no motion from it. Stop it while you sculpt (`sudo systemctl stop spacenavd`). SculptForge
  reads the device through `/dev/input` as a joystick: that works when the kernel reports the cap's axes as
  absolute axes, which is how joysticks work. If the kernel reports them as relative motion, as it does for some
  older models, the SpaceMouse doesn't show up at all. Reading it through spacenavd isn't supported yet.

**If it shows up but the view doesn't move** (the live bars stay still when you push the cap), another program
holds the device: quit 3DxWare (or spacenavd on Linux) as above, then unplug and plug the SpaceMouse back in.
The device report says "opened by SculptForge" for it: that only means SculptForge could open the device, not that
any motion arrives. While 3Dconnexion's driver runs, a program that driver doesn't know gets no motion from the
cap (macOS: its helper keeps the cap's input to itself). SculptForge doesn't use the driver's own interface, so
the one thing that helps is to quit the driver while you sculpt here (its menu bar or tray icon) and start it again
afterwards; until then the pen, mouse or trackpad turn the view.

**If the cursor jumps or the model flies off while you turn the cap** (the pen hovering or resting on the model,
whatever the speed and dead zone): 3DxWare is probably also driving SculptForge as it would a program it doesn't
know, moving the pointer and scrolling the wheel. SculptForge ignores the pointer and the wheel while it reads the
cap moving itself; if Preferences doesn't show the SpaceMouse moving, quit 3DxWare as above.

**macOS: the SpaceMouse is listed, but nothing moves.** Ask SculptForge what the device sends. Quit SculptForge, open
Terminal and run the program inside the app (this is a read-only check: it only listens for ten seconds, never takes
the device from your driver and sends it nothing):

```
/Applications/SculptForge.app/Contents/MacOS/SculptForge --hid-probe
```

Turn the cap and press its buttons while it runs. It prints a short text (under 1,500 characters) with the devices
macOS shows, whether SculptForge could listen to them, the raw reports that arrived (how many of each kind, the first
few in full) and what the system's joystick interface says about the same device. Paste it into your report. If no
reports arrive, macOS or the 3Dconnexion driver is keeping them from other programs; if they arrive, the text shows
whether SculptForge reads them the right way.

**To report a problem**, open **Edit > Preferences > Input > SpaceMouse** and click **Copy device report** (shown until the cap has moved the view): it puts
every joystick SculptForge sees on the clipboard, with its USB ids and why it was or wasn't used. Paste it into
your issue.

If the view drifts after you let go, or stops while you push, switch on **Log device reports** in Edit > Preferences > Input > SpaceMouse (it
is off unless you switch it on, and it stays on your computer), repeat it for ten seconds and switch it off.
SculptForge writes what the device sends to `spacemouse-log.txt` in the log folder (**Help > Open log folder**):
the device name, its USB ids, the axis values and the raw HID reports of the SpaceMouse's own axes interface with
their report ids, with times. Nothing else: no paths, user names or file names, and nothing typed is ever read (a
keyboard or other interface the device may also have is not opened). Copy the lines from the file (the first 50 are enough; **Copy log** copies a
short excerpt) and paste them into your issue as text. The log is off again after a restart (or set
`SF_SPACEMOUSE_LOG=1` to log from the start).

SculptForge recognises 3Dconnexion devices by their USB ids: everything under 3Dconnexion's own vendor id
(SpaceMouse Compact, Wireless, Pro, Enterprise, Module, the Universal Receiver) except the CadMouse and the
keyboards, and the older models sold under Logitech's id (SpaceNavigator, SpacePilot, SpaceExplorer, SpaceMouse
Pro, SpaceBall 5000). A device that names itself 3Dconnexion counts whatever its ids, as does one whose system
reports no vendor id (seen over Bluetooth) when its name says SpaceMouse or SpaceNavigator.

## Framing

**Frame** (<kbd>F</kbd>) points the camera at the centre of what is shown and moves it back until all of it fits,
with a small border: every visible Part, plus the Gaussian splats when they are shown. Only what you can see counts:
a hidden Part, a **Solo**ed Part's neighbours, and areas hidden with **Isolate** or the hide gestures are left out,
so an isolated region fills the view by itself. SculptForge frames the scene for you when you open a file or start
from a new primitive. Use it after panning far away, or when a model comes in at an unusual scale.

## Saved views

**View > Views** has a button for each axis view (Front, Back, Left, Right, Top, Bottom), a **3/4** view (a quarter
turn off the front, a little above, in perspective) and your own saved cameras. Type a name (or leave it empty for
"View 1", "View 2" ...) and click **Save View** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>Numpad 0</kbd>); saving under
a name that exists replaces it. Click a name to go back to that view, or press <kbd>Numpad 0</kbd> for the one used
last; **x** forgets it. The **...** button beside it (or a right-click on its name) lets you **Rename** it, **Set to
the current view** (move it to where the camera is now) or **Delete** it. Saved views keep the camera's direction, distance, lens and orthographic setting, and
are kept in the project.

The keys <kbd>1</kbd> to <kbd>9</kbd> go to the first to ninth saved view (the number shows before its name) where
the keyboard style leaves those keys free: the Classic sculpting keys (1-8; 9 is Quick save) and the Blender keys
(1-9, unless Emulate Numpad turns the number row into the numpad). On the SculptForge keys the digits pick brushes, so
the views have no key until you bind one in **Edit > Preferences > Input**.

## Silhouette view

**View > Silhouette view** opens a small window with the model as a flat dark outline on a light ground: the quickest
way to check that a form reads at a glance. It follows the view as you orbit; pick a saved view in its drop-down to
keep checking against one fixed angle while you work from another. **Flip** mirrors it left to right (fresh eyes on the
form and symmetry), **Invert** shows a light outline on dark. It is a window you can move and resize anywhere over the
canvas (drag its title or the picture), close it with the **x** in its corner, and bind it to a key or put it on a
shelf like any command (`silhouette` in the console). It costs nothing while closed. Open, it redraws only when the
view's direction or lens, the model or its size change, not on a pan or zoom, and not while you stroke or drag the
model (it catches up when you let go).

## Lens

The perspective view's lens is shown in millimetres, as on a full-frame camera (a 24 mm tall frame), with the field of
view in degrees beside it: **View > Views > Lens**, or **Sculpt > Draw & Tablet > Camera**. 15 to 300 mm; short lenses (15-35 mm)
exaggerate perspective, long ones (85-300 mm) flatten it, which helps judge proportions. The presets are 24, 35, 50, 85
and 135 mm; Ctrl+click the slider to type a value, or `lens mm=50` in the console. The lens is saved with the project
and with each saved view. Orthographic views don't use it.

## Split view

**View > Split view** (or <kbd>Shift</kbd>+<kbd>V</kbd>) shows two live views of the same scene, **Beside** each
other or one **Below** the other. Each view has its own camera, so you can sculpt in a perspective view while a front
view beside it follows every stroke, or work in the front view and watch the perspective one.

The view under the pointer is the one you work in: strokes, orbit, pan, zoom, <kbd>F</kbd> and the axis keys all go
to it, and the brush cursor and the axis gizmo move with it. The other view redraws as you sculpt. Drag the divider
between the views to give one more room.

Each view has a direction, shown on the small chip at its top right (click it to change, swap the views or go back
to one view; **View > Split view** has the same choices):

| Direction | What it does |
|---|---|
| **Free** | Turns like any view: perspective, or orthographic with <kbd>Numpad 5</kbd> |
| **Front**, **Right**, **Top** | Holds that side, orthographic; pan and zoom still work, orbiting leaves it where it is |

New installs start with a Free view beside a Front one. The split, its directions and the divider are saved with your
preferences; the cameras themselves are not. While a stroke runs or a view moves, the other view draws at a lower
resolution (half of it on the Essential tier) and comes back sharp as soon as you stop.

## Display toggles that help navigation

These live on the right shelf and in the **View** menu:

- **Wire** (<kbd>Shift</kbd>+<kbd>F</kbd>): shows the polygons of the active Part over
  the surface as a wireframe. Quads show as quads (see [Quads and triangles](geometry.md#quads-and-triangles)).
  Useful for judging mesh density before you subdivide or remesh.
- **Groups**: colours each face group.
- **Mask**: tints masked areas dark (how dark: **Mask darkness**, and its colour: **Mask colour**, in Edit > Preferences > Interface).
- **Paint**: shows vertex paint colours (off shows the plain material).
- **Solo**: shows only the active Part, to get at parts hidden behind others.
- **Show Mesh** (**View** menu): hides the sculpt, for example to look at a splat capture on its own.

**Fullscreen** (<kbd>F11</kbd>) and hiding the shelves (<kbd>Tab</kbd>) give the canvas the most room. See
[The interface](interface.md).

## Orbit around the pointer

**Edit > Preferences > Input > Orbit around the pointer** (every key style): a rotation that starts over the model
turns the view about the surface point under the pointer, so the detail you're working on stays put instead of
swinging around the middle of the scene. It is on for new installs; if you used SculptForge before it came, your orbit
stays as it was until you turn it on. The view doesn't jump when the drag starts, and the camera's target moves to
that point's depth, so zooming toward the middle afterwards zooms at the depth you were working at.

A rotation that starts over the background turns about the target (the middle of the view) as long as that is on the
model. When it is on empty space, say a small model panned off to one side and you press just beside it, the view turns
about the place you last sculpted if that is on screen, otherwise about the middle of the model as it shows, so the model
stays where it is instead of swinging away. A drag on the axis gizmo's disc always turns about the target.
Turntable, the orbit locks and <kbd>Shift</kbd> snapping work as usual. Turn it off to always orbit the target (which
**Frame** sets to the scene centre).

**Frame last stroke** (no key by default: bind one in **Edit > Preferences > Hotkeys**) moves in on the place you last
sculpted and keeps the view's angle, for getting back to your work after **Frame** has shown the whole model.

## Fly through the scene

**Fly** turns the camera into a flight: tap its key (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> by default; change it in
**Edit > Preferences > Navigation**, under View keys) and the keys below move the view, <kbd>Esc</kbd>, a click or the key
again lands it. Hold the key longer than a tap instead and the flight lasts only while it is down.

| | |
|---|---|
| <kbd>W</kbd> / <kbd>S</kbd> | forward and back, the way the view looks |
| <kbd>A</kbd> / <kbd>D</kbd> | left and right |
| <kbd>E</kbd> / <kbd>Q</kbd> | up and down (the world's vertical) |
| Mouse | look around: the view turns about the eye, which stays where it is (**Mouse orbit speed** in **Edit > Preferences > Input** scales it) |
| Wheel | the flying speed (the status bar shows it); it does not zoom while you fly |
| <kbd>Shift</kbd> | four times faster while held |

The keys are by position on the keyboard, so they work on any layout, and they are the flight's alone only while you fly:
before and after, <kbd>W</kbd>, <kbd>A</kbd>, <kbd>S</kbd>, <kbd>D</kbd>, <kbd>Q</kbd> and <kbd>E</kbd> do whatever your key style gives
them, and a shortcut with <kbd>Ctrl</kbd> or <kbd>Alt</kbd> (Save, Undo...) lands the flight and then runs, as picking a brush or a tool
does. A flight does not sculpt: a click lands it instead. The speed scales with the view (a close view flies slowly, a far one quickly) and is kept until you quit.

When you land, the point in the middle of the view becomes the new centre: orbiting turns about the surface you are looking at,
or, looking at nothing, about the point the same distance ahead. Fly needs the perspective view: with **Orthographic** on
(<kbd>Numpad 5</kbd>) it does not start and says so in the status bar.

## Not yet

> **Not yet:** SculptForge has no floor grid.

## See also

- [The interface](interface.md)
- [Keyboard and mouse](shortcuts.md)
- [Sculpting and brushes](sculpting.md)
