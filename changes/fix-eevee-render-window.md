---
whats_new: **Render with Eevee**: the Render window no longer lags, fits on screen, and now asks Blender for your vertex paint colors (Standard view transform).
tour: none (a fix, no slide)
fixed: **Render with Eevee** (File > Render with...): the cursor no longer lags while the Render window is open (the window checked
  that your Blender was unchanged by reading the whole program every frame; it now does that once and again only when the file
  changes). The window's contents no longer spill past its edge and can't be scrolled out of reach, and the window stays on
  the screen (a position that left it is pulled back, and none is saved). The render now asks Blender to read your vertex paint
  colors, uses them as the material's color, and is shown with the Standard view transform instead of Blender's washed-out
  default. (reported by a member)
testers:
  - Windows, Blender 4.3: File > Render with... > Eevee (Blender), Choose Blender...; move the mouse over the viewport with the window open, it follows without lag.
  - Same window: nothing is cut off on the left or right; drag it half off the screen, it is pulled back; close and reopen it, it is back in its place.
  - Paint a head with Vertex Paint, Hero Still in the Studio look: the still shows the paint, not plain grey clay, with natural contrast.
---
Reviewers: the lag was Settings::blenderTrusted() (a SHA-256 of blender.exe) called from the draw code every frame; the window now
asks a stat-cached TrustCache, and starting a render still runs the full check. Eevee colour needs a real Blender run to see; the
script's wiring is covered by test_sf_render.py with a fake node tree only; not yet seen in a real Blender (fxrtst retests after release).
