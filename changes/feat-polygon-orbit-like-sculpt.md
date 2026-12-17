---
whats_new: **Polygon mode**: dragging on empty space now turns the view exactly as in sculpt mode (same speed and pivot, Lock camera respected), and a click there still deselects. Box-select from empty space with Shift or Ctrl held, with Lock camera on, or with the new **Box select from empty space** checkbox in Tool > Polygon.
highlight: Polygon mode orbits like sculpt mode
tour: none (a setting and a gesture, no slide)
changed: **Polygon mode view**: a drag that starts on empty space orbits the view, as it does in sculpt mode (mouse, pen and fingers; Alt still pans, the right or middle button and Space navigate as before). A click on empty space still deselects, and a drag that starts on the model still selects. To box-select from empty space hold Shift (add) or Ctrl (remove), turn on Lock camera (Shift+L), or tick **Tool > Polygon > Box select from empty space** (remembered). Requested by abhitar on Discord.
testers:
  - Any OS: Tool > Polygon > Polygon mode; drag from the empty space beside the model, the view turns like in sculpt mode; a click there deselects; Shift+drag from empty space draws a selection box.
  - Tick Box select from empty space (or Shift+L for Lock camera): a plain drag from empty space draws the box instead.
  - Pen: the tip dragging on empty space turns the view at the Tablet view speed; touch with Fingers navigate on: a finger turns the view anywhere, the pen selects.
---
Press on empty space in Polygon mode starts the box as before, then polyBackgroundOrbit (PanelPolygon.cpp) turns it into an
orbit past the click slop (same orbitBy as sculpt), so a click still deselects. polyPressOrbits (PolyPress.h) is the rule.
