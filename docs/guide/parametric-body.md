# Parametric Body

> **In short:**
> - A human figure you shape before you sculpt: **Height**, **Build**, **Shoulders**, **Hips**, **Limb Length**,
>   **Head Size**, **Hands**, and more behind **More sliders**.
> - Three poses: **A-Pose**, **T-Pose**, **Relaxed**. **Random Body** for a new one, **Reset Body** to go back.
> - **Sculpt It** divides it once, ready for brushes, and it stays posable. **Shape Body Again** goes back to the
>   sliders.

The Parametric Body starts you on a whole figure, with hands, eyes, teeth and tongue, instead of a sphere. It comes
from a statistical model of human bodies learned from 3D scans (a preview release of the model). It is five
[Parts](parts.md): **Body**, **Left Eye**, **Right Eye**, **Teeth** and **Tongue**, all quads, closed, with UVs in
[UDIM tiles](uv-editor.md) 1001 to 1007 and a skeleton of 64 joints. It is life size (about 171 cm, in
centimetres), stands on the ground, faces the front view and is mirror-symmetric, so X symmetry works from the first
stroke.

## Start one

- **File > New from Starter Mesh > New Parametric Body**.
- **Library** (<kbd>,</kbd>) **> Tool > Starter meshes > Parametric Body**.
- **Tool > Parametric Body > New Parametric Body**, or <kbd>F3</kbd> and type *parametric*.

It replaces the scene (you are asked to save first), and **Tool > Parametric Body** opens with the sliders.

## Shape it

Each slider changes what its name says. **Height** is in centimetres and takes the whole figure with it; the others
run from -100 to 100, 0 being the average, and keep the height. Click a slider to set it, drag to change it,
double-click to put it back.

Save the project before **Sculpt It** and it reopens with the sliders where you left them, still live.

**More sliders** has **Waist**, **Arm Length**, **Leg Length**, **Neck Length**, **Feet**, twelve **Shape** and
twelve **Face** variations. **Expression** sets the face to one of the [Parametric Head](parametric-head.md)'s named
expressions.

The sliders reshape the figure as you drag. They are not undo steps: Reset and double-click are the way back.

## Pose

**A-Pose** is the shape the model was made in, **T-Pose** puts the arms straight out, **Relaxed** lets them hang.
The model is a preview without pose correction, so strong bends (elbows, shoulders) look rough.

## Sculpt it

**Sculpt It** divides every Part once (about 150,000 polygons; [subdivision levels](subdivision-levels.md) let you
step down, or divide again for finer detail) and the sliders stop: it is a sculpt now. The skeleton stays, so you
can still turn single joints with [Pose on the gizmo](gizmo.md). **Shape Body Again** makes a new figure with the
settings you last sculpted from (the sculpting is discarded, so save it first if you want it).

Sculpting the figure or turning a joint also puts the sliders away, so they never overwrite your work; undo brings
them back.

## For scripts and AI

`new_parametric_body` (`shape`: a list of numbers; `pose`; `expression`; `seed`: a random body; `levels`) and
`parametric_body_shape` (reshape the unsculpted figure) are commands like any other ([Scripting](scripting.md)).

## Credit

Body model: GNM Body by Google, Apache-2.0, reduced and modified by SculptForge (the licence and the list of changes
are in the installed THIRD_PARTY_NOTICES.md).
