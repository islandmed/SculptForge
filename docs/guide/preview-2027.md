# 2027 preview (Ember look, Tool Shelf, Stroke Dock)

> **In short:**
> - A first look at the 2027 interface. 2027 is the look SculptForge opens in: a new install starts in it, and an existing one is switched once, with your own layout kept and **Back to my layout** one click away. You can switch any time in **Edit > Preferences > Interface > Interface** (or **Experimental > 2027 preview**).
> - You get the **Ember** look, a **Tool Shelf** with the brushes in seven families, and a **Stroke Dock** with Size, Intensity and a Falloff curve, floating over the 3D view.
> - Every brush and every key works exactly as before. Switching it off brings the Classic look back as it was.

## Pick it on the first start

A new install opens on the lit clay sphere with one small card, **Pick your interface**, showing a picture of **Classic** and of the **2027 preview**. Click or tap one (the suggested one is outlined and tagged **Suggested**: the 2027 preview, on phones too), or press <kbd>Esc</kbd> or the close button to keep the suggested one. Nothing is locked: you can sculpt with the card up (ignore it and, after three minutes, you keep the interface you have been sculpting in), and the line under the pictures says where to change it later, **Edit > Preferences > Interface > Interface**. The 2027 look is already there behind the card.

An install that already ran is switched to 2027 **once**, at its first start of this version. Your layout, My Panel, saved layout and shortcuts are kept as they were (with a copy of the settings beside them), and a small note offers **Back to my layout**. If you go back, or had chosen Classic yourself, it stays Classic.

## Switch it on and off

1. Open **Edit > Preferences > Interface** and choose **2027 preview** in the **Interface** row (or **Edit > Preferences > Experimental** and check **2027 preview**). The shell takes the SculptForge layout (the preview needs it) and the Ember look.
2. Check **Light (Daylight Atelier)** for the plaster-and-bronze variant, or **Solid panels** if you want the panels opaque instead of tinted glass (clearest text over bright clay).
3. To go back, press **Back to my layout** (the small chip beside **History** at the top of the 3D view; on a phone inside **More**; or the button under the checkbox; also in **Edit > Preferences > Saving & Layouts** and Search F3), or uncheck **2027 preview**. The look and layout you had before come back exactly as they were: shelves, trays, My Panel, panel sizes, window places and your saved layout. The preview never changes your saved layout; **Save my layout** and **Restore my saved layout** inside the preview use a slot of their own, which goes with it.

**Tool Shelf** and **Stroke Dock** have a check box each in the same place, to show or hide them.

## The Tool Shelf

The shelf sits at the left of the 3D view. Its tiles are the brush families **Build, Carve, Smooth, Move, Inflate, Trim, Detail**, then **Mask** and **Library**.

- **Click a family** to pick its brush. A small corner tick on a tile means the family has more brushes: its **flyout** opens beside the tile. The family remembers the brush it last had.
- **Press and drag** from a family tile onto a brush in the flyout and let go: that brush is picked. Or click a brush in the flyout.
- Close a flyout with its **Close** button, by clicking anywhere outside it, or with <kbd>Esc</kbd>.
- **Mask** is the mask brush (the same as the Mask brush action); **Library** opens and closes the Library.
- No brush was renamed or removed: the families only group the brushes you already have, and every brush key (1 to 0, and the ones you set) still works.

| Family | Brushes |
|---|---|
| Build | Clay, Clay Block, Standard, Layer |
| Carve | Crease, Sharp Crease, Pinch |
| Smooth | Smooth, Smooth Peaks |
| Move | Move, Nudge, KelvinGrab, KelvinTwist, KelvinScale, Elastic Tendril, Tendril, Cloth, Morph |
| Inflate | Inflate |
| Trim | Trim, Flatten |
| Detail | DetailClone, VDM |

## The Stroke Dock

On a tablet the dock starts as one row: the brush, **Size**, **Intensity** and **More**. **More** opens the whole dock in two rows; its **Hide** takes it back to one row.

The dock sits along the bottom of the 3D view. From left to right: **Raise / Lower**, **Size**, **Intensity**, **Falloff** with its **curve**, **Detail** (only while Dynamic is on) and the **X / Y / Z** symmetry switches. On a narrow window it wraps to a second row.

- Every value is the one **Sculpt > Draw & Tablet** has: drag a slider, or <kbd>Ctrl</kbd>+click to type a number, or right-click to reset it.
- The **Falloff curve** draws how the brush gives up strength from the centre (left) to the edge (right), with the brush's own function. The dot marks where it is at half strength, the same place as the brush cursor's inner ring. **Drag the dot** (or click on the curve) to make the tip harder or softer; double-click resets it.

## Hiding the panels, and the way back

With **Sculpt > Draw & Tablet > Camera > View Figure** on, the figure sits beside the **Tool Shelf** (open or folded to its **Tools** pill), never under it, and goes back to the corner when the shelf is hidden or Clean view is on. A **double-click** on the Falloff curve resets it: two presses within half a second and a few pixels of each other, with a mouse, a pen or a finger.

Each panel has a **Hide** button in its header (or drag the header toward the edge). It folds to a labeled pill, **Tools** or **Stroke Dock**, in the same place: click or drag it to bring the panel back. **Clean view** hides both, and its usual way back works as before. Nothing is hidden unless you hide it.

## On a phone

On a phone (a touch screen whose short side is under 600 points), upright or sideways, the preview puts the model first: there are no shelves, rails or edge lines.

- The **pill** along the bottom has the brush (tap it for the brush picker), **Add / Sub**, **X**, **Size**, **Intensity**, **Falloff** with its curve, and **More**. Held sideways it is one row, and Falloff is in **More**.
- **Tools**, above the pill (in the pill on a small phone held sideways with the Tool panel open), opens a sheet with the brush families, **Mask**, the brushes of the family and the **Library**. A family tile picks its brush and shows the others; a brush tile picks it and closes the sheet.
- **Undo**, **Redo**, **Frame** and **View** sit above the pill on the other side. **View** has **Move / Zoom / Rotate** for a pen, and the view switches (Wire, Groups, Floor grid and so on).
- **More** has **Draw, Move, Scale, Rotate, All**, the stroke, alpha and material, all symmetry axes, **Dynamic**, the **Tool** panel and **History**. While a transform tool is on, the pill shows **Done** to get back to sculpting.
- While the first-start question is up on a small phone, one row (**Tools, Undo, Redo, Frame, View**) stands above it; the pill is back once it is closed. A very narrow phone leaves out the corner view gizmo.
- Every sheet closes with **Close**, a tap outside it, or the Back gesture. One finger on the model still sculpts, and camera gestures are unchanged. **Back to my layout** is at the bottom of **More**.

## Notes

- This is slice 1 of the new interface: the glass here is a soft blur of the 3D view under a tint (Solid panels turns it off), and the Parts, Layers and History panels and the top strip are still the ones you know.
- The preview is saved with your preferences. Tell us what works and what doesn't in the Discord #testers channel.
