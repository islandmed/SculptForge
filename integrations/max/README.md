# SculptForge bridge for 3ds Max

Send the selected meshes from 3ds Max to SculptForge and get them back into the same objects, the way the
[Maya bridge](../maya/README.md) works. One Python file (`sculptforge_max.py`): `pymxs` and Python's standard library,
nothing else and nothing of Autodesk's shipped with it. Tested against a mocked `pymxs`
(`tests/max/test_sculptforge_max.py`), written against the MAXScript / pymxs reference for 3ds Max 2022 or newer
(Python 3); it has **not been run inside a real 3ds Max yet**: please report what you find on the
[issue tracker](https://github.com/islandmed/SculptForge/issues).

The two apps share **one exchange folder that you pick in both**: neither app runs anything it finds in the folder,
there are no ports or connections, and meshes travel as OBJ files (quads and UVs, world space, Y-up). 3ds Max is
Z-up, so the script turns the mesh a quarter turn each way; units are not converted.

## Install

1. Keep `sculptforge_max.py` in a folder of your own (for example `Documents\SculptForge`).
2. In 3ds Max choose **Scripting > Run Script...** and pick it. A **SculptForge** menu appears in the menu bar and the
   macros **Send to SculptForge**, **Get from SculptForge**, **Watch SculptForge** and **Exchange folder...**
   (category **SculptForge**) are available under **Customize > Customize User Interface > Toolbars**. Run it again
   after **Revert to Default UI** or to update.

## Use

1. In SculptForge choose **File > 3ds Max > Exchange folder...**; in 3ds Max choose **SculptForge > Exchange
   folder...** and pick the same folder.
2. Select meshes in 3ds Max, **SculptForge > Send to SculptForge**. SculptForge loads them by itself (**Get
   automatically**), each as a Part with its 3ds Max name.
3. Sculpt, then **File > 3ds Max > Send to 3ds Max** in SculptForge.
4. 3ds Max loads them by itself (**Watch**; with it off use **Get from SculptForge**). Each object that came from Max
   gets its new mesh and keeps its transform, parent, material and modifiers; a Part added in SculptForge becomes a
   new Editable Poly. The whole Get is one undo step.

Editable Poly and Editable Mesh nodes are replaced in place; a Box, Sphere... without modifiers becomes an Editable
Poly; a parametric object **with** modifiers is skipped (collapse it first). Replaced faces get material ID 1 and
smoothing group 1. Full details: [docs/guide/max.md](../../docs/guide/max.md).
