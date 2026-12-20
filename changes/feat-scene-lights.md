---
whats_new: **Point and Spot lights**: **Render > Materials > Light > Lights** adds lights you place in the scene: a Point
  that shines every way (inside a hollow or see-through Part it lights the inside, like a lantern) and a Spot with a cone
  and a soft edge. Move them with the Transform gizmo; each has a colour, intensity, range and falloff.
highlight: Point and Spot lights you place in the scene
member_request: true
added: **Point and Spot lights** (Render > Materials > Light > Lights): lights placed in the scene, beside the Key, Fill
  and Rim that turn with the view. A Point shines every way and fades with distance (Range: no light past it; Falloff:
  even up to the edge, or bright near it like a real bulb); a Spot adds a Cone angle, a Softness for its edge and Aim at
  the model. A light's Move button (or, with the gizmo on, a click on its dot) puts the Transform gizmo on it: the arrows
  move it, a Spot's rings aim it, the balls scale its range. A Point inside a hollow or see-through Part lights its inside
  walls. Either can cast the view's shadows (Shadows & AO), traced towards the light's position. Up to four lights in
  all, saved in the project; Remove is one Ctrl+Z step that puts the light back with its settings; scripts: `lights add=point`, `lights add=spot`, `lights light=2 position=0,1,1 range=3
  aim=model cone=40 softness=0.3`.
testers:
  - Any OS: Render > Materials > Light > Lights > Point light. A dot shows where it is; Move (the cross arrows button)
    puts the gizmo on it: drag an arrow, the light follows and the lit side of the model changes. Q goes back.
  - Spot light: Aim at the model, then Cone 20 vs 120: a small circle of light vs the whole model; Softness 0 vs 1.
  - Make a hollow see-through Part (X-Ray on, or a glass material) with a Point inside: its inside walls are lit.
  - Save, reopen: the lights are where you left them.
tour: none (lights live under Render > Materials, no slide)
tour: none (lights live under Render > Materials, no slide)
---
Lights placed in the world (ViewLight::Kind), shaded from the pixel's view-space position rebuilt from its depth (no new
varyings), the screen-space shadow pass marching towards a placed light per pixel. Render matrix: placed-light cells on
every path, the lantern (camera inside a sphere, a Point at its centre), shadows from a placed light.
