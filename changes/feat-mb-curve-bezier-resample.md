---
whats_new: **Curve handles and Push along curve**: drag Bezier handles on a curve's points, resample to a new count and keep the shape, and move the surface along a whole curve with one drag (**Tool > Tube**).
highlight: Curve handles, shape-keeping Resample and Push along curve
tour: none (inside Tool > Tube)
added: **Curve handles** (**Tool > Tube**, a Smooth curve or tube): select a point to see its two handles and drag
  one to bend the curve; **Auto handles** puts the curve's own back. **Resample** now also takes a typed number and
  keeps the shape of a smooth curve. **Push along curve** (under Brush along curve) moves the surface along the whole
  curve as one piece as you drag, with Surface normal or Screen plane and Taper ends (`tube_handle`, `curve_push`).
  Thanks Hameron and GABO on Discord.
testers:
  - Tool > Tube > Result > Curve, draw a wavy curve, click a dot: two diamonds; drag one, the curve bends; Ctrl+Z puts it back.
  - Type 8, then 40, in the box beside Resample: the curve keeps its shape.
  - Curve on a sphere, select the sphere, Push along curve, drag up and down; Esc during a drag drops it.
member_request: true
queue: 1568690495725633608
---
