---
whats_new: **Gizmo**: in the Front, Side and Top views every axis has a handle (All, Move and Scale). The axis pointing at you gets its arrow and scale ball on a diagonal, and a ring seen edge-on has a dot at each end of its line to drag.
fixed: **Gizmo All mode** in the orthographic Front / Side / Top views: the axis pointing at the viewer lost its move arrow and scale ball, and the two edge-on rings could not be picked at all (also in scenes with Boolean preview Parts). The axis at the viewer now has its arrow and ball on a screen diagonal (drag along it to move or scale along the view); an edge-on ring has a grab dot at each end of its line, and dragging a dot along its line turns about it. The Rotate tool's edge-on rings turn the same way in an exact axis view, and Move and Scale keep the arrow (and ball) of the axis at the viewer the same way.
testers:
  - Any OS: Gizmo > All, a scene with 2-3 Parts, orthographic (Ortho button), Numpad 1 / 3 / 7 (and Ctrl+ for the opposite side): every axis has an arrow and a ball you can hover and drag; the two edge-on rings show a dot at each end that lights up and turns the Part about that axis.
  - Move and Scale (W, E) in the same views: the axis at the viewer has an arrow (ball) on a diagonal that drags along the view.
  - Same with Parts > Boolean > Preview on and two Boolean Parts.
---
A member reported (0.15.7/0.15.8): some gizmo axes are not visible and cannot be selected in orthographic views, Gizmo All; Top view, two Parts with Boolean preview.
Switching Parts "feels slow" was measured, not reproduced: 3 x 1M triangles, hover / press / drag frames 4-38 ms after a Part switch (87 ms dragging All Parts), 600k Boolean scene 9-20 ms with the preview on or off.
