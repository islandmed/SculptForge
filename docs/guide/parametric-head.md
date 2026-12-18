# Parametric Head

> **In short:**
> - A realistic human head you shape with sliders before you sculpt: face shape, mouth and jaw, eyes.
> - **Random Face** for a new person, **Reset** to go back, double-click a slider to put it back to 0.
> - **Sculpt It** divides it twice, ready for brushes. **Shape Again** goes back to the sliders.

The Parametric Head starts you on a believable head instead of a sphere. It comes from a statistical model of real
human heads learned from 3D scans, so every slider setting stays a plausible face. It is three
[Parts](parts.md): **Head** (the skin, with the neck, the inside of the mouth and open eye sockets) and **Left Eye**
and **Right Eye**, all quads with UVs, about 34 cm from the base of the neck to the top, in centimetres, standing on the ground and looking at the
front view. At zero it is exactly mirror-symmetric, so X symmetry works from the first stroke.

## Start one

- **File > New from Starter Mesh > New Parametric Head**.
- **Library** (<kbd>,</kbd>) **> Tool > Starter meshes > Parametric Head**.
- **Tool > Parametric Head > New Parametric Head**, or <kbd>F3</kbd> and type *parametric*.

It replaces the scene (you are asked to save first), and **Tool > Parametric Head** opens with the sliders.

## Shape it

**Face shape**: each slider is one way real heads differ. The first ones change the most (overall size, the
proportions of the skull, jaw and face); later ones change finer features. Click a slider to set it, drag to
change it, double-click to put it back to 0; 0 is the average head. **Random Face** picks a new face (click
again for another), **Reset Face** goes back to the average. The first 8 sliders are shown; **More face shapes**
has 32 more.

**Expression**: **Mouth** sliders open the jaw, move the lips and cheeks; **Eyes** sliders close, squint and widen
the lids. **Both eyes alike** (on) moves both as mirror images; turn it off for a slider set per eye (a wink).
**Reset Expression** gives a neutral face.

The sliders reshape the head as you drag. They are not undo steps: Reset and double-click are the way back.

## Sculpt it

**Sculpt It** divides every Part twice (about 220,000 polygons on the head; [subdivision levels](subdivision-levels.md)
let you step down to the cage) and the sliders stop: it is a sculpt now. **Shape Again** makes a new Parametric Head
with the settings you last sculpted from, back on the sliders (the sculpting is discarded, so save it first if you
want it).

Sculpting the head, dividing it yourself or adding a [sculpt layer](layers.md) also ends the sliders. For blend
shapes for animation, use [Facial shapes](facial-shapes.md) on the finished sculpt.

## For scripts and AI

`new_parametric_head` (`shape`, `expression`: lists of numbers; `seed`: a random face; `levels`) and
`parametric_head_shape` (reshape the unsculpted head) are commands like any other ([Scripting](scripting.md)).

## Credit

Head model: GNM Head by Google, Apache-2.0, reduced and modified by SculptForge (the licence and the list of changes
are in the installed THIRD_PARTY_NOTICES.md).
