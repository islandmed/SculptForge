---
whats_new: **Cutter presets**: **Add cutter...** in the **Boolean** row (**Tool > Parts**) holds a rounded slot, a countersunk hole, a chamfered pocket, a cylinder bore and a panel groove. Click or drag on the model and the cutter stands on the surface, set to Subtract, sized with a readout in your unit. **Save active Part as cutter...** keeps your own shapes in the Library.
highlight: Ready-made cutters for Booleans
added: **Cutter presets** (**Tool > Parts**, the **Add cutter...** button under the Boolean row): a rounded slot, a
  countersunk hole, a chamfered pocket, a cylinder bore and a panel groove, our own shapes, each one closed solid. Pick one
  and click or drag on the model: it is added as a Part set to **Subtract**, its middle on the surface point and its up
  along the surface normal, so the cut shows in the Boolean preview at once; the Part you clicked on becomes the base
  (Add) when nothing had a Boolean yet. **Size** and **Depth** are written in the Preferences' unit (mm by default; the
  status line reads the result back); a drag spans the cutter, its long side running from where you press to where you let go. **Save active Part as
  cutter...** keeps a Part as your own cutter (a .obj in the Library's Cutters folder) listed under **Your cutters** and
  placed at any size. Scripts, Python and MCP: `cutter_list`, `cutter_preset`, `cutter_save`.
testers:
  - Any OS: Tool > Parts, a sphere or a cube as the model; Boolean row > Add cutter... > Cylinder bore; click on the model: a hole appears, the Parts list has a Subtract cutter below it.
  - Any OS: Add cutter... > Rounded slot, drag a short way along the surface: the slot is as long as the drag and points along it; Make Boolean Mesh, then Tool > Geometry: no open edges.
  - Any OS: Preferences > Interface > Units: cm; the Size field reads in cm. Set Size to 12 and Depth to 5, place a Countersunk hole: the status line reads 12 cm wide and 5 cm deep.
  - Any OS: make a small box cutter half sunk into a plate, Add cutter... > Save active Part as cutter..., name it; it is listed under Your cutters, click on another model to place it.
---
Core: src/core/CutterPresets.{h,cpp} (shapes, placement, cutter_list / cutter_preset / cutter_save), the Parts panel row
(PanelParts.cpp: drawCutterSection), the Insert-on-the-model drag (App.cpp onMouseUp, insertType_ "cutter").
Tests: tests/test_cutter_presets.cpp, tests/ui/cutter_presets.sfui (+ 1440/2880). Coordinates with boolean-best-6c (engine)
and boolean-tube-cutter (no shared files). Not in this slice: a Library tab tile with a thumbnail per cutter, a live
preview of the cutter under the cursor before the click.
