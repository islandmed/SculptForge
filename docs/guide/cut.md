# Cut: line, lasso, rectangle, circle and polyline

![Cutting a sculpted head](images/quick-tour/07-cut.jpg)

> **In short:**
> - **Cut** cuts the active Part with a line, lasso, rectangle, circle or polyline you draw.
> - What you see inside the shape is cut, front and back.
> - Every cut is one undo step, and a closed Part stays watertight.

**Cut** cuts the active Part with a shape you draw on the screen. The shape is pushed straight into the view, so
what you see inside it is what gets cut, front and back. Every cut is one undo step, and a closed Part stays
closed (watertight), so you can keep sculpting, remeshing or 3D printing it.

## Pick a shape

Hold <kbd>Ctrl</kbd>+<kbd>Shift</kbd> and click the brush tile on the shelf (or press <kbd>B</kbd>) to pick a Cut
shape next to **Select Rectangle**, **Select Lasso** and **Select Circle**, or use the shape buttons at the top of **Tool > Cut**:

| Shape | How to draw it |
| --- | --- |
| **Cut Line** | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag a straight line. The shaded side is cut; hold <kbd>Alt</kbd> as you let go to cut the other side. |
| **Cut Lasso** | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag a free-hand outline. Its inside is cut. A lasso that crosses itself keeps its biggest loop. |
| **Cut Rectangle** | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag a rectangle. Its inside is cut. |
| **Cut Circle** | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+drag from the centre: the press is the centre, the cursor sets the width and the height, so it can be an ellipse. Its inside is cut. Let go of <kbd>Shift</kbd> while dragging to keep it a perfect circle (pressing it again gives the ellipse back); hold <kbd>Alt</kbd> as you press to draw from a corner of the box instead. **Draw from corner** and **Keep round** in **Tool > Cut** set the same for every drag. |
| **Cut Polyline** | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+click point after point. Click the first point again to cut the polygon; double-click or press <kbd>Enter</kbd> to cut along the open, bent line (the shaded side; <kbd>Alt</kbd> for the other); <kbd>Backspace</kbd> takes back the last point; <kbd>Esc</kbd> drops it. |

While a Cut shape is picked, <kbd>Ctrl</kbd>+<kbd>Shift</kbd> cuts instead of hiding; pick **Select Rectangle**
**Select Lasso** or **Select Circle** again to hide parts of the model.

The keys are the same in every input style, the [Blender style](shortcuts.md#blender-keys) too: there
<kbd>Ctrl</kbd> alone inverts the brush, but <kbd>Ctrl</kbd>+<kbd>Shift</kbd> still picks, hides and cuts.

## Pick a mode

**Tool > Cut** has five modes:

| Mode | What it does |
| --- | --- |
| **Away** | Removes everything the shape covers, through the whole Part, and closes the cut with a flat cap. A line slices the Part in two and keeps one side; a lasso or rectangle drawn inside the outline cuts a hole right through. |
| **In** | Cuts a flat-bottomed pocket where the shape covers the Part. **Depth** sets how deep, measured from the nearest point under the shape. |
| **Add** | Adds the shape, extruded towards you by **Depth** and joined to the Part (a boolean union): panels, ridges, buttons, sockets. |
| **Clip** | Removes nothing. A line presses its shaded side flat onto itself. A lasso, rectangle, circle or closed polyline presses everything outside it onto its outline. Points keep their depth, so you get flat planes and clean silhouettes through the whole Part. The mask holds points back. |
| **Split** | Removes nothing. The faces the shape's outline crosses are cut along it, and what lies inside the shape (the left of a line, **Alt** for the right) becomes a new Face group, one for each group it crosses. Mark a region with a line or a loop, then hide it, mask it or split it into its own Part. Needs no cap, so the Part stays as closed as it was. |

**Depth** is a share of the Part's size (0.10 = a tenth of its largest side), so it means the same on a small or
large model.

## Trim unmasked

The button at the bottom of **Tool > Cut**, **Trim Unmasked**, keeps what you masked and trims everything else away, in one
click with nothing to set: mask the part to keep ([Masking](masking.md)), then press it. A triangle counts as masked when
its corners' mask averages above 50%; a quad goes in or out whole. Hidden triangles stay, the mask is cleared on what is
left so you can sculpt it at once, and **Ctrl+Z** brings the rest back. Without a mask the button is grayed out and says so.
The edge follows the triangles, so on a coarse mesh it has steps: subdivide before masking for a finer one.
Script: `trim_unmasked`.

## What the cut keeps

- The surface outside the cut is kept exactly, with its mask, vertex colours, UVs, face groups and sculpt layers;
  only the triangles the shape crosses are split.
- The cap (and the walls of a pocket or added shape) are a **face group of their own**, so you can select, mask or
  hide them in one click ([Face Groups](face-groups.md)).
- The caps are flat with long triangles. To sculpt on them, give the Part even topology first:
  **Tool > Remesh** or Dynamic topology ([Subdivide, remesh, decimate and LODs](geometry.md)).
- Only the active Part is cut; the other [Parts](parts.md) are untouched. Cut each Part on its own, or merge them
  first.
- With symmetry on (**X**, **Y**, **Z** or radial on the top shelf), the mirror image of the shape cuts too. A shape across
  the middle and its mirror image cut to the same depth on both sides. If the mirror image can't be cut
  (it would take the rest of the Part, say), nothing is cut and the status bar says why.

An open Part (a plane, a scan with holes) is trimmed without a cap. **Add** needs a closed Part. Forge Spheres
and Parts with a micro level must be made into a plain mesh first.

## Scripting

The `cut` command takes the shape (`line`, `lasso`, `rect`, `polyline`; a circle is a closed `lasso` of its outline points), its `points` in normalised screen
coordinates, the `mode` (`away`, `in`, `add`), `depth`, `flip`, `closed` and an optional `view_proj` matrix; see
[Scripting](scripting.md).
