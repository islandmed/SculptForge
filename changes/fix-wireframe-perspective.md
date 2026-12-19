---
fixed: **Wireframe in perspective**: with the orbit pivot close to the camera and the model far behind it (after a pan or a pivot set on a near surface), the wireframe looked like it leaked (lines of the back of the model showing through, front lines dropping out); the lines now keep their place in front of the surface at any distance. Orthographic views are unchanged. Thanks tysoares on Discord.
testers:
  - Any OS, perspective: turn Wire on (Shift+F), set the pivot on a near surface (Alt+click) and zoom in so the rest of the model is far behind it; one even grid shows on the front, none through the face or leg.
  - Same scene in orthographic (Numpad 5): looks as before.
---
Depth-buffer steps grow with the square of the distance in perspective; the wire bias was a pixel fraction only (linear). Added a few depth steps to the bias in kWireVS (perspective only).
