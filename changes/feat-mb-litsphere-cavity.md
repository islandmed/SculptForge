---
whats_new: **Lit Sphere Cavity**: turn the crease and ridge shading down or off in **Render > Materials**.
tour: none (a slider in an existing palette, no slide)
member_request: true
added: **Cavity for Lit Sphere and Studio** (Render > Materials > Viewport Shading): sets how much the material darkens
  creases and lifts ridges, from 100% (the material's own look, the default) to 0% (off), with Reset. Saved with the
  project. Thanks ebarranco on Discord.
changed: Lit Sphere and Studio shading ease off the crease darkening on meshes under 80,000 triangles, where it showed
  as dark polygon-sized patches.
testers:
  - Render > Materials, Lit Sphere view: drag Cavity to 0% on a rough, light mesh; the dark patches go, and Reset brings them back.
  - Save, reopen: the Cavity value is the one you saved.
---
Render path: one uniform, same shader cost.
