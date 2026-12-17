---
whats_new: **Use viewport lighting** and a **Studio clay** look for Eevee renders: File > Render with... > Eevee > Lighting options > **Use viewport lighting** copies the viewport's lights (direction, colour, strength, shadow on or off), exposure, environment rotation and tone map into the render's options (ACES becomes Filmic). **Studio clay** is a new Look: soft softbox light with a blue rim for a plasticine clay look.
tour: none (a button and a Look in the Render window, no slide)
added: **Use viewport lighting** (File > Render with... > Eevee > Lighting options): copies the viewport's added lights (or its Lit Sphere / studio light), exposure, environment rotation and tone map into the Eevee options in one click. Eevee has no ACES view transform, so ACES becomes Filmic; the viewport's HDRI, shadow strength and softness, ambient occlusion and roughness are not read. Each Eevee light has a **Shadows** switch now (`shadow` in the `lights` list of `render_bridge`).
  **Studio clay**, a fourth Eevee Look (`look=studio_clay`), suggested by fxrtst on Discord: soft softbox light, a warm key, a blue rim and a pale fill, with a Filmic view transform.
member_request: true
member_credit: fxrtst
testers:
  - Windows, macOS or Linux with Blender: set up the viewport (Material > Light > Lights, add a Rim light, change its colour; Viewport Shading exposure), then File > Render with... > Eevee > Lighting options > Use viewport lighting. The lights, Exposure, Environment rotation and View transform show the viewport's values; Hero Still follows them.
  - Pick the Look Studio clay and render a Hero Still of a sculpt: soft clay light, a blue edge on the shadow side, nothing blown out. Reset to look goes back to it; Studio goes back to the grey room.
  - Switch a light's Shadows off: its shadow is gone in the still.
---
Stacked on feat/eevee-render-options (the lighting options themselves). The Studio clay numbers are the member's viewport setup (key 0.45 warm white, rim 2.16 blue, fill 0.06 pale blue, -0.3 EV, rotation 180, ACES, as feat/lighting-presets builds it for the viewport) on our own softbox environment; a view light's watts are 160 x its intensity. The viewport's own Studio clay preset is built on feat/lighting-presets. Blender 5.2 and 4.3.2 render the clay look the same.
