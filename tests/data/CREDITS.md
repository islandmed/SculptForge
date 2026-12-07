# Test data credits

| File | Source | Licence |
|---|---|---|
| `marble-bust.glb` | "Marble Bust 01" by Rico Cilliers, [Poly Haven](https://polyhaven.com/a/marble_bust_01) (the 1k glTF's mesh only, no textures, converted to GLB by SculptForge). A real sculpted human head for the facial shapes tests (tests/ui/face_shapes.sfui, tools/face/shape_grid.py). | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) |
| `rigged_figure.usda` | "RiggedFigure" by [Cesium](https://cesium.com/), from the Khronos [glTF Sample Models](https://github.com/KhronosGroup/glTF-Sample-Models/tree/main/2.0/RiggedFigure) (the GLB converted to a UsdSkel layer by `tools/usdskel/gltf_to_usdskel.py`). A small open rig (19 joints) for the UsdSkel import and posing tests (tests/test_skeleton.cpp, tests/ui/skeleton_pose.sfui). | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| `fonts/cjk-fallback-test.otf` | Noto Sans CJK JP (Google / Adobe) cut down to 鬱龘𠀋 for tests/ui/user_text_glyphs.sfui (the fallback font every machine has). | [SIL OFL 1.1](fonts/OFL.txt) |

The other files here were made for SculptForge's tests (GPL-3.0-or-later, like the rest of the repository). The
lit-sphere images in tests/ui/data (`Gold.png`, `Rose.png`) are drawn by `tests/ui/data/make_test_litspheres.py`.
