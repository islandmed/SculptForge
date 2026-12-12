---
whats_new: **Curves and tubes, smoother to draw and edit.** Placing points no longer locks the view: drag to turn it, click to place a point. Select all, Grow, Shrink and a Ctrl+Shift loop pick a curve's points; Thickness scales the selected points' radii (or all of them) at once; Keep on surface holds a curve's points on the model while you move them; a Curve shows the tube it will make while you move its points; and Repeat along curve has buttons to jump between the curve, the source Part and the result.
highlight: Curves and tubes: turn the view while placing points, select and thicken several points
added: **Draw Tube > Points** turns the view when you drag and places a point when you click (Lock view brings back drag-to-place). Requested by _wacom on Discord.
added: **Curve points**: Select all, Grow and Shrink (Tool > Tube), a Ctrl+Shift+drag loop that selects the points inside it, and **Keep on surface** (off at first) that holds a curve's points on the other Parts while the gizmo or a dragged dot moves them. Requested by _wacom on Discord.
added: **Repeat along curve**: Edit the source Part, Edit the curve and Select the result in Tool > Tube, and a line that says which Part is which. Requested by _wacom on Discord.
added: **Tube**: Thickness scales the radius of the selected points (or every point) by one factor, keeping the differences between them (command tube_set_point with indices and radius_scale); a Curve Part shows the tube it will make while you move its points or hold Thickness. Requested by _wacom on Discord.
fixed: **Draw Tube > Freehand**: the stroke just drawn is now the selected Part, so the Shape sliders update it live and Repeat along curve is there at once, as Points style always did (it used to stay unselected until you picked it in Parts). Requested by _wacom on Discord.
added: **Repeat along curve**: the Size and Size at the end sliders drag down to 0.01 (logarithmic) instead of stopping at 0.1; typing still goes up to 100. Requested by _wacom on Discord.
tour: none (small Tube panel additions, no new tour stop)
testers:
  - Tool > Tube > Draw Tube, Draw: Points, Curve: click four points, then drag on empty space: the view turns and no point is added. Click again: a point is added. Turn on Lock view: a drag now places the point where you let go.
  - Select a curve: Select all, then Shrink and Grow: the orange selection gets shorter and longer by a point at each end. Ctrl+Shift+drag a loop round some dots: they are selected.
  - With several points selected, drag Thickness: the tube shape follows while you hold it; let go and Ctrl+Z puts it back in one step.
  - Turn on Keep on surface over a model, then move the curve's points with the gizmo: they stay on the surface.
  - Repeat a Part along a curve, then select the result: the Tube panel names the curve, source and result and each button selects that Part.
---
Reviewers: PanelTube.cpp (Points drag to orbit, lasso, selection helpers, Thickness drag field, curve ghost in drawTubeOverlay, Repeat jump buttons), core/Tube.cpp (tube_set_point indices + radius_scale), tests/test_tube.cpp, tests/ui/tube_curve_polish.sfui.
