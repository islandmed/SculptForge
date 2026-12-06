# Lesson 1: View, brush and symmetry

![A sphere with a first ridge of clay, shown in the SculptForge window](images/learn-1/03-build.jpg)

> **In short:**
> - Turn the view with a drag on the background; <kbd>F</kbd> brings the model back.
> - <kbd>S</kbd> sets the brush Size, <kbd>U</kbd> its Intensity; <kbd>Alt</kbd> digs, <kbd>Shift</kbd> smooths.
> - **X** symmetry mirrors every stroke; <kbd>Ctrl</kbd>+<kbd>Z</kbd> undoes.

Ten minutes, no model needed: the default sphere is all you use. By the end you can choose how big and how strong a
brush is, build up and dig in, smooth a lump away, look at your work from the side and take back a stroke. These are
the things that decide whether a sculpt feels easy, and they are the same for every brush.

## 1. Start with a sphere

**Goal:** a fresh sphere with enough triangles for clean strokes.

1. Press <kbd>Ctrl</kbd>+<kbd>N</kbd> (**File > New Sphere**), then <kbd>F</kbd> to frame it.
2. Look at the top shelf: **X** is lit, so symmetry is on.
3. Press <kbd>Ctrl</kbd>+<kbd>D</kbd> once. It adds a subdivision level: four times the triangles, so strokes come out
   smooth instead of ridged.

![The default sphere in the SculptForge layout](images/learn-1/01-start.jpg)

## 2. Choose the brush and its size

**Goal:** Clay with Size 80 and Intensity 60.

1. Press <kbd>2</kbd> for **Clay**.
2. Hold the cursor over the canvas and press <kbd>S</kbd>. A slider opens at the cursor.
3. Type **80** and press <kbd>Enter</kbd>. <kbd>[</kbd> and <kbd>]</kbd> make the brush a tenth smaller or bigger.
4. Press <kbd>U</kbd>, type **60**, press <kbd>Enter</kbd>: how strongly each stroke works.

![The Size slider open at the cursor](images/learn-1/02-size.jpg)

> **Tip:** Size is in screen pixels, so zooming in makes the brush smaller on the model. Each brush remembers its own
> Size and Intensity. See [Size, Intensity and Falloff](sculpting.md#size-intensity-colour-intensity-and-falloff).

## 3. Build up

**Goal:** a brow ridge and a nose.

1. Drag slowly across the upper half of the sphere, left to right. Do it three times along the same line.
2. Drag from the middle of the ridge straight down, three times.

Each pass adds a little: that is what Intensity is for. A slow drag gives a smooth line.

![A brow ridge and a nose built with Clay](images/learn-1/03-build.jpg)

## 4. Dig in

**Goal:** an eye socket on each side of the nose.

Hold <kbd>Alt</kbd> and click six times a little left of the nose, under the ridge. With <kbd>Alt</kbd> the brush works
the other way: Clay digs instead of building up. The socket on the right appears by itself: **X** symmetry mirrors
every stroke.

![Two eye sockets dug with Alt held, one stroke on the left](images/learn-1/04-dig.jpg)

## 5. Smooth

**Goal:** soften the brow.

Hold <kbd>Shift</kbd> and drag once along the ridge. <kbd>Shift</kbd> smooths with any brush, so you never have to
switch brushes to tidy up.

![The brow smoothed with Shift held](images/learn-1/05-smooth.jpg)

## 6. Turn the view

**Goal:** see the nose in profile, then come back.

1. Put the cursor on the empty background, left of the sphere, and drag to the right. The model turns with the cursor.
2. Hold <kbd>Alt</kbd> and drag on the background to slide the view; scroll to zoom.
3. Press <kbd>F</kbd> to bring the whole model back. Hold <kbd>Shift</kbd> while you turn to snap to the front, side
   or top.

![The head turned to show the nose in profile](images/learn-1/06-turned.jpg)

> **Tip:** a drag that starts *on the model* sculpts. If the view doesn't turn, start the drag a little further outside.
> Right-drag turns the view over the model too. More in [Navigating the view](navigation.md).

## 7. Check the mirror

**Goal:** see that both sides match.

Back in the front view, both sockets are there, though you dug only one. Press <kbd>X</kbd> to turn symmetry off for a
lopsided stroke, and again to turn it back on. **Y** and **Z** mirror other directions; see
[Symmetry](sculpting.md#symmetry).

![The front view with a socket on each side](images/learn-1/07-mirror.jpg)

> **Tip:** if a stroke lands in the wrong place on the other side, the model is not centred on the middle line: turn
> on **Local** symmetry.

## 8. Undo

**Goal:** take the last strokes back.

Press <kbd>Ctrl</kbd>+<kbd>Z</kbd> three times: the sockets go. <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> (or
<kbd>Ctrl</kbd>+<kbd>Y</kbd>) puts them back. Every Part keeps a long history, so experiment freely.

![The head after three undos](images/learn-1/08-undo.jpg)

## Try it

Make a bumpy rock: use **Clay** and <kbd>Alt</kbd>+**Clay** in short strokes over the whole sphere, smooth with
<kbd>Shift</kbd> when it gets noisy, and turn the view often to check the silhouette. Save it with
<kbd>Ctrl</kbd>+<kbd>S</kbd>.

## Next

[Lesson 2: Block out, then remesh](learn-2-block-out-remesh.md) pulls big forms out of the sphere and keeps the surface
even.

## See also

- [Your first sculpt in 10 minutes](first-sculpt.md)
- [Navigating the view](navigation.md)
- [Sculpting and brushes](sculpting.md)
- [Keyboard and mouse](shortcuts.md)
