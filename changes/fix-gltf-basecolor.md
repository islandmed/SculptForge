---
whats_new: **glTF and GLB** models now open with their colour: the base colour image and colour factor of the material are read, so a textured model no longer loads grey.
fixed: **glTF / GLB import**: the material's base colour was ignored. A PNG or JPEG `baseColorTexture` (embedded in the file, a `data:` image, or a file beside the `.gltf`) is now the Part's colour texture on its UVs, `baseColorFactor` multiplies it (or becomes the vertex colour when there is no image), and a model saved from SculptForge as GLB comes back with its texture. Images are read only from the model's folder, never the network; a damaged, unsupported or oversized image (8192 pixels on a side, 64 million pixels in all) is skipped and the model still opens.
testers:
  - Any OS: open a textured .glb (for example one exported from Blender with an image texture): it shows the image on its UVs instead of grey.
  - Any OS: sculpt a model with a texture, File > Export GLB, open the .glb again: the texture is there.
---
Tests: tests/test_gltf_basecolor.cpp (embedded PNG/JPEG, data URI, factor only and factor x texture, no UVs / second UV set, damaged / huge / out-of-range images, external files inside the folder only incl. encoded `..`, absolute, links, round trip with saveGlb). Parser fuzz: standalone ASan/UBSan + _GLIBCXX_ASSERTIONS harness of GltfIO.cpp, mutated and truncated copies. A Part holds one colour texture: with several primitives on different images, the first one's image is used.
