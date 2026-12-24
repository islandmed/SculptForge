---
whats_new: **Render > Materials > Material sets** shows every material set as a ball wearing it, eight of them built in (clay, bronze, worn stone, marble, wood, leather, gold, glazed terracotta); double-click one or drag it onto a Part, set its pattern size, rotation and blend, **Import set...** from a folder of PNGs, **Bake to texture** when the Part has UVs.
tour: none (a new section in the Material palette; no tour slide changes)
added: **Material sets grid** (Render > Materials > Material sets, the Material palette in the Classic layout): a grid of the
  material sets, each drawn on a ball by the app with the PBR view's light, with a search by name; double-click, **Apply to
  Part** or a tile dragged onto any Part in the view puts the set on it (the PBR view comes on); **Pattern size**, **Rotation**
  and **Blend** change the view live and are one undo step when let go; **Import set...** reads a folder and shows which file
  is which channel (and what was left out, and why) before anything is copied, asking how the normal map's green goes when
  its name doesn't say; **Bake to texture**; right-click > **Remove from library** for imported sets. Eight bundled sets from
  CC0 texture sets by Poly Haven and ambientCG (512 px, about 8 MB). Guide chapter "Material sets". Requested by Fenix.
member_request: true
member_credit: Fenix
testers:
  - Any OS: Render > Materials > Material sets; every ball in the grid shows its material (clay, bronze, ..., glazed terracotta). Double-click Marble on a sphere: the view switches to PBR and the sphere is marble; drag Pattern size, the veins scale while you drag; Ctrl+Z once puts the old size back.
  - Any OS: drag the Bronze ball onto a second Part in the view; that Part wears bronze, the first keeps marble.
  - Any OS: download a texture set (PNG) from a CC0 site, unzip it, Import set... and pick its folder; check the window names each file's channel, then Import and apply it.
  - Windows and macOS at 150-200% display scaling: the grid's balls are sharp and the names under them fit.
---
Stacked on feat/pbr-library-2 (core, import, render, bake; on Part B, feat/local-axes-saved-2). The bundled sets are built by tools/materials/build_bundled_sets.py
(sources in assets/materials/sets/SOURCES.md, THIRD_PARTY_NOTICES.md); the ball pictures by core/MaterialSetPreview.cpp on the
thumbnail workers, cached on disk.
core/MaterialSet.cpp: planesSerial() is std::atomic here (this branch's change): the Library's thumbnail workers call
packMaterialSetPlanes off the main thread, which core alone never did.
Left out until better textures (they did not read as the material at tile size): Poly Haven Rusty Metal 03 (orange plaid),
Poly Haven Rough Linen (blank cream ball), ambientCG Granite 002 A (white plaster), Poly Haven Bark Brown 02 (striped melon).
