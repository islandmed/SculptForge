---
whats_new: **Material sets**: PBR texture sets (colour, roughness, metallic, normal, height, AO, emissive, opacity) laid on any Part without UVs by triplanar projection in the PBR view; import a folder of PNGs with `material_set action=import`, **Bake to texture** turns the set into a Fill layer when the Part has UVs.
highlight: PBR texture sets on sculpts, UVs or not
added: **Material sets** (core): a library of PBR texture sets (`materials/<id>/` in your data folder, `set.sfmaterial` version 2 beside
  the Material Recipes) worn by a Part without UVs through triplanar projection in the Part's own space (PBR view; normal maps
  reoriented per side, height folded into the normal), imported from a folder or files with the channel read from each file's name
  (PNG 8 and 16 bit, images above 2048 px stored at 2048, malformed files rejected with the reason), baked into the Part's paint
  channels as one projected Fill layer (`material_set action=bake`, one undo step) when it has UVs, saved with the project; the
  `material_set` command (list, info, import, apply, set, remove, bake, delete) for scripts and MCP.
member_request: true
testers:
  - Any OS: `material_set action=import path=<a folder with basecolor / roughness / normal_gl PNGs>`, then `material_set action=apply name=<set>` on a sphere with Render > Materials > Viewport Shading > PBR; move the Part with the Gizmo, the material moves with it.
  - Any OS: Tool > UV > Auto UV, Tool > Texture Image > New Texture, then `material_set action=bake`; Undo brings the set back and takes the Fill layer away.
---
Render: a MATSET variant of the mesh program (kMatSet, programs_[512]); the GLES check lists its combinations. The CPU reference
(core/TextureProjection.cpp sampleTriplanar) is what the bake uses and what tests/ui/material_set.sfui compares the shader with
(matset_check). The Library grid, bundled sets and guide chapter land on feat/pbr-library-ui, stacked on this branch.
Bench: bench.sh quick rows (no set = no change gate) and a SF_BENCH_MATSET A/B of the same SHA (2048 px set, PBR view) are in
~/Work/.sf/bench-core200m/results/ under the final SHA (quick) and <sha8>-matset.
