---
fixed: **Wireframe in perspective**: with the orbit pivot close to the camera and the model far behind it (after a pan or a pivot set on a near surface), the wireframe looked like it leaked (lines of the back of the model showing through, front lines dropping out); the lines now keep their place in front of the surface at any distance. Orthographic views are unchanged. Thanks tysoares on Discord.
testers:
  - Any OS, perspective: turn Wire on (Shift+F), set the pivot on a near surface (Alt+click) and zoom in so the rest of the model is far behind it; one even grid shows on the front, none through the face or leg.
  - Same scene in orthographic (Numpad 5): looks as before.
---
kWireVS added the wire bias to clip z without moving w; in perspective that is a view-depth shift of bias * w / |uProj[3][2]|, i.e. ~w^2 with the pixel-sized bias: past half the distance to the eye at ~30x the orbit distance. Now a true view-depth shift of 50 * bias (equal to the old one at the orbit distance, linear in w). Orthographic unchanged.
