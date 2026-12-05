---
whats_new: **Fixes from a member's report**: starting SculptForge again brings the open window to the front instead of opening a second copy with a Restore Autosave question; **Tool > Texture Image > Ignore vertex colour** stops the vertex paint from darkening a texture baked from it; Auto UV works on small meshes and dense scans that used to give "no charts".
highlight: One window, no second Restore Autosave
fixed: |
  **Second start**: opening SculptForge while it is already running started a second copy, which asked to Restore the first one's Autosave. It now brings the running window to the front and opens the file it was given, if any (a lock file in the settings folder; no network port). If the running copy is stuck, the second start says so.
  **Texture baked from vertex paint** looked twice as dark: the vertex colours multiply the texture on screen and in glTF. New **Ignore vertex colour** (Tool > Texture Image, `texture_ignore_vertex_color`) leaves them out wherever the Part has a texture; off is as before, saved in the project.
  **Auto UV** gave "Auto UV produced no charts" on clean closed meshes in small scene units (a sphere of radius 0.01 at 89,000 triangles; dense scans were hit at 843,000 and 4.5 million): the unwrapper's tolerances are absolute, so the model is now handed over at a fixed size. (Reported by Ohmio.)
testers:
  - Any OS: open SculptForge, sculpt a little, start it again from the icon; the open window comes to the front, no second window and no Restore Autosave question. Double-click a project file: it opens in the running window after the unsaved-changes question.
  - Windows: the same with the running window minimised; it comes back to the front.
  - Any OS: Vertex Paint > Texture on a painted sphere, then tick Ignore vertex colour: the texture shows at its own brightness (it was twice as dark).
  - Any OS: scale a sphere to 1 per cent (Transform), subdivide to a few hundred thousand triangles, Auto UV: islands, not "no charts".
---
Tests: tests/test_single_instance.cpp, tests/test_texture_ignore_vertex_color.cpp, tests/test_auto_uv_scale.cpp,
tests/ui/texture_ignore_vertex_color.sfui. Auto UV repro: a clean UV sphere (xatlas alone) gave 0 charts at scale 0.01,
1407 slivers at 0.03 (about 30 at 1) before the size normalisation.
