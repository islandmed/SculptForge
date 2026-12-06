---
whats_new: **Panel strips**: **Make panel** under **Tool > Parts > Extract** turns a face group, the masked area or the strip along the mask's edge into a thick inset panel: cut along its border with a **Gap**, pushed out or in by **Depth**, the visible edge bevelled (**Bevel**, **Segments**), its outline evened out (**Edge Smooth**). The Part shows the panel live while you drag a slider, even on a million-triangle sculpt; **As new Part** makes it a closed solid of its own. One undo step.
highlight: Hard-surface panels from a face group or a mask
added: **Panel strips** (Tool > Parts > Extract, under Solidify; `panel_strips` for scripts, Python and MCP): a region of the
  surface, a face group, the masked area or the strip of faces the mask's edge runs through, is cut along its border with a
  gap (a groove of quads), the panel inside it is pushed out of the surface or sunk into it by a depth with walls round it,
  and its visible edge is bevelled (the top of the wall out, the foot of it when sunk in) with a chosen number of segments; **Edge Smooth** turns the staircase edge a mask leaves on a triangle mesh into a smooth outline.
  The edge flow follows the border, the result is watertight when the Part is, and face groups, UVs, vertex paint and the
  mask stay on their faces. In place (one undo step) or as a closed solid, a new Part (**As new Part**; the Part is left as it
  is). The view shows the panel live while a slider is held: only the region's own faces are rebuilt (on a worker), so the drag costs what the panel costs, not what the Part does. A gap or a bevel too big for the region or the wall is held back
  and the status line says so. Sizes are fractions of the Part's largest side.
testers:
  - Any OS: Tool > Parts, Append a Sphere, Subdivide it a few times. Tool > Face groups, paint a patch with the Face group brush; Tool > Parts > Extract, Panel strips, Face group: drag Gap, Depth and Bevel; the panel follows live, Make panel keeps it; Ctrl+Z puts the sphere back in one step.
  - Any OS: Mask an area (Ctrl+drag), pick Mask, Make panel; then Undo, pick Mask border and make it again: a strip all round the area. Tool > Geometry > Mesh Check finds no open edges.
  - Any OS: Depth negative with Bevel up: a rounded recess. As new Part with a positive Depth: the new Part is a closed plate; Undo removes it and the sphere is as it was.
---
Reviewers: tests/test_panel_strips.cpp (watertight, gap measured on the surface, depth, bevel, face groups kept, solid closed,
preview patch equals the step); UI test tests/ui/panel_strips.sfui; bench tests/tools/panel_strips_bench.cpp and
bench/panel_strips/drag_depth.py (a UI-test script: slowest frame at the start of a drag on a 1.3M-triangle sculpt). Built from the Polygon mode's
Inset, Extrude and Bevel (core/PolyInset.h, PolyExtrude.h, PolyBevel.h); core/PanelStrips.* adds the region sources, the solid
and the local patch the preview draws. Touches the Solidify block of PanelExtract.cpp (Tool > Parts > Extract).
