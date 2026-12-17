---
whats_new: **Eevee renders**: the Studio, Rim and Outdoor looks are no longer washed out; a mid-grey Part renders mid-grey and shadows show.
tour: none (a render default, no slide)
fixed: **Eevee Studio render washed out**: the Studio look lit a Part with far too much light and a bright world, so a mid-grey surface came out near white, shadows were filled in and different sculpts all looked alike. Studio, Rim and Outdoor now use a calibrated exposure (a mid-grey Part renders mid-grey, with readable shadows and no orange cast beyond the Part's own paint). Reported by a member.
testers:
  - File > Render with... > Eevee (needs Blender). Hero Still with Studio on a grey Part and on a vertex-painted Part: the grey reads mid-grey, the lit side is brighter than the shadow side, nothing is blown out. Same check for Rim and Outdoor.
no test: covered by tests/data/render_bridge/test_sf_render.py (exposure budget), checked in Blender 5.2 on the PC
---
Measured in Blender 5.2: Studio put a sRGB 128 sphere at 207 (27% clipped) and a 230 sphere at 248; now 123 and 203.
