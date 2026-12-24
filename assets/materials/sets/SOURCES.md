# Bundled material sets: sources

The eight material sets in this folder (Render > Materials > Material sets) are CC0 1.0 Universal (public domain dedication)
texture sets from [Poly Haven](https://polyhaven.com/license) and [ambientCG](https://ambientcg.com/list?license=CC0),
downloaded 2026-11-28 as 1K PNGs and reduced to 512 x 512 by tools/materials/build_bundled_sets.py (base colour,
OpenGL normal, roughness, and metalness where the source has one). CC0 needs no attribution; it is given here as thanks.
The app never downloads them: only the files committed here are embedded at build time. The script is a dev-only
tool (never run by CMake, CI or the app); it fetches the pinned URLs below and checks each file against its SHA-256.

| Set | Source asset | By | Source | Licence | Maps |
|---|---|---|---|---|---|
| clay | Clay Plaster (clay_plaster) | Amal Kumar | https://polyhaven.com/a/clay_plaster | CC0 1.0 | basecolor, normal_gl, roughness |
| bronze | Metal 013 (Metal013_1K-PNG.zip) | ambientCG | https://ambientcg.com/view?id=Metal013 | CC0 1.0 | basecolor, normal_gl, roughness, metallic |
| worn_stone | Rock Boulder Dry (rock_boulder_dry) | Dimitrios Savva (photography), Rico Cilliers (processing) | https://polyhaven.com/a/rock_boulder_dry | CC0 1.0 | basecolor, normal_gl, roughness |
| marble | Marble 012 (Marble012_1K-PNG.zip) | ambientCG | https://ambientcg.com/view?id=Marble012 | CC0 1.0 | basecolor, normal_gl, roughness |
| wood | Oak Veneer 01 (oak_veneer_01) | Jenelle van Heerden | https://polyhaven.com/a/oak_veneer_01 | CC0 1.0 | basecolor, normal_gl, roughness |
| leather | Brown Leather (brown_leather) | Rob Tuytel | https://polyhaven.com/a/brown_leather | CC0 1.0 | basecolor, normal_gl, roughness |
| gold | Metal 048 C (Metal048C_1K-PNG.zip) | ambientCG | https://ambientcg.com/view?id=Metal048C | CC0 1.0 | basecolor, normal_gl, roughness, metallic |
| terracotta | Glazed Terracotta 001 (GlazedTerracotta001_1K-PNG.zip) | ambientCG | https://ambientcg.com/view?id=GlazedTerracotta001 | CC0 1.0 | basecolor, normal_gl, roughness |

Licence texts: https://creativecommons.org/publicdomain/zero/1.0/legalcode (Poly Haven: https://polyhaven.com/license;
ambientCG: https://docs.ambientcg.com/license/).

## Pinned downloads

The files tools/materials/build_bundled_sets.py fetches (1K PNGs from Poly Haven, 1K-PNG zips from ambientCG), each
checked against this SHA-256 before it is used; a file that differs is deleted and the build stops.

| File | URL | SHA-256 |
|---|---|---|
| `clay_plaster__diff.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/clay_plaster/clay_plaster_diff_1k.png | `d7f41da274e0a9f9ddd5b45a3f25ac66c90c6810ab9e613a97a0369c263d9887` |
| `clay_plaster__nor_gl.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/clay_plaster/clay_plaster_nor_gl_1k.png | `b41bda0045405286641c22f47b30277bdf7072e9c53dedd3cbe7854bcd776aec` |
| `clay_plaster__rough.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/clay_plaster/clay_plaster_rough_1k.png | `e55f81b83e45efd262e27c2811c7eb7e07956320f24207b1006d580026079afe` |
| `Metal013.zip` | https://ambientcg.com/get?file=Metal013_1K-PNG.zip | `4f71d4debec09fdea86371c7fde69e3e7583956da89f7fda5442293c9b6e3fbc` |
| `rock_boulder_dry__diff.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/rock_boulder_dry/rock_boulder_dry_diff_1k.png | `0bfb547e1785e4639a3735b2412099dac8d3077e39777299e4e273da6efd8ed5` |
| `rock_boulder_dry__nor_gl.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/rock_boulder_dry/rock_boulder_dry_nor_gl_1k.png | `7ae21a2702d613d9d3eedcfb8b42d212b69302c07e2c4fd94ecaa91d52e9345b` |
| `rock_boulder_dry__rough.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/rock_boulder_dry/rock_boulder_dry_rough_1k.png | `ef66a872c0197e766f024cfaee95a48589c3435fa83581840dffdc2523a9a19c` |
| `Marble012.zip` | https://ambientcg.com/get?file=Marble012_1K-PNG.zip | `7c733a107be2cc068c8d7a4fb36b548b8e6fdadec5db3dec04b063357078e72b` |
| `brown_leather__albedo.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/brown_leather/brown_leather_albedo_1k.png | `24f8bf54ee3b436f3077eacefb710ab77f62772fb75c5298e862854b597cd664` |
| `brown_leather__nor_gl.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/brown_leather/brown_leather_nor_gl_1k.png | `6354daff40330a2fcd6c1061912876ddc79889c960975adba336b013db5edcd5` |
| `brown_leather__rough.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/brown_leather/brown_leather_rough_1k.png | `80f3b3b886e2ca6deb1b54559457fc50945745df021c7773e39e1bebc9d8daa1` |
| `Metal048C.zip` | https://ambientcg.com/get?file=Metal048C_1K-PNG.zip | `4b4ea4cf090ff5c4b3f8611de55568a26ae7daa6f9432fc999aa1f99972e660c` |
| `GlazedTerracotta001.zip` | https://ambientcg.com/get?file=GlazedTerracotta001_1K-PNG.zip | `68c420e116b2dface586dad7a776656c8f7c53e3782e0f83cf90b216abfcba07` |
| `oak_veneer_01__diff.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/oak_veneer_01/oak_veneer_01_diff_1k.png | `0f815b3d49d21c4edeea00c8708455ecd904fc747b0c1d3402e52c26fa70cbc9` |
| `oak_veneer_01__nor_gl.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/oak_veneer_01/oak_veneer_01_nor_gl_1k.png | `662d0514253d80a0b68a882ead3dbdcd5ab389d6e0b00bcf22b0f6baa3158877` |
| `oak_veneer_01__rough.png` | https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/oak_veneer_01/oak_veneer_01_rough_1k.png | `35947213050e8e54e9ff6b91cdb5317f5b3560a03e5724d461a73beb89a2aa11` |
