---
whats_new: **Lighting presets**: **Material > Viewport Shading > Lighting presets** applies a whole lit look in one pick, starting with **Studio clay**. Save your own, share them as a small file.
highlight: Lighting presets, with Studio clay
tour: none (a list in the Material palette, no slide of its own)
added: **Lighting presets** (Material > Viewport Shading): the viewport's whole lit look as one value (shading, environment and its rotation, exposure, tone map, roughness / metallic / cavity, shadows, ambient occlusion, the Lit Sphere and every added light). A list of looks with **Save as...**, **Rename**, **Delete** and **Reset to the look before**; moving over the list (or arrowing through it) shows each look before it is picked. **Studio clay** is built in: a soft, plasticine clay look under a warm key, a strong blue rim and a faint cool fill. Your own presets are kept in the preferences and exported / imported as a small JSON file (**Export yours...**, **Import presets...**). The new `lighting_preset` command does all of it for scripts and the assistant, with the same keys the project now writes as `render.lighting`. Studio clay lighting look, from fxrtst's shared setup on Discord.
testers:
  - Any OS: Material > Viewport Shading > Lighting presets > Studio clay on a plain grey Part: soft shadows, dark creases, a blue rim on the far edge. Reset to the look before puts the old look back, lights included.
  - Open the list and move the pointer (or the arrow keys) over it: the view shows each look; Escape gives back the look you had.
  - Save as... a name, change a slider, pick the saved look: it comes back. Export yours..., Import presets... on another machine.
---
Built on the setup fxrtst posted in #show-your-sculpts (12-11); see REPORT.md for how close the bundled environment gets.
