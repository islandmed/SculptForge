# View Figure meshes

`bake.cpp` writes `src/core/ViewFigureData.cpp` (the baked head, planar head, skull and anvil). Never edit that file by hand.

| Figure | Source |
|---|---|
| Head | our Human Head starter mesh (CC0, MakeHuman base mesh, [docs/starter-meshes.md](../../docs/starter-meshes.md)), rounded by a voxel remesh, its big forms pushed out |
| Planar head | `planar_head.obj`, modelled by hand for SculptForge (`planar_head.py` writes it); no outside mesh or reference |
| Skull | a formula skull (in `bake.cpp`) cut to a few hundred flat planes |
| Anvil | boxes and a tapered horn, voxel-rounded (in `bake.cpp`) |

Build and run from the repository root: see the header of `bake.cpp`. A better head is a data swap: change the item, run it again.
