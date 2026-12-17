---
whats_new: **Blender add-on 1.3.1**: SculptForge and Blender now say when the add-on is older than the one this SculptForge comes with (**File > Blender**, the add-on's panel and its preferences), with how to update it.
tour: none (a bridge notice, no slide)
added: The Blender add-on (1.3.1) and SculptForge tell each other their versions: when the add-on is older than the one SculptForge comes with, **File > Blender**, Send to Blender and Receive from Blender say so in plain words, and so do the add-on's panel, its preferences (which now show the add-on and Blender versions) and its messages, with how to install the new `sculptforge_bridge.zip`. A send that places Parts by their transform (moved Parts, Linked Duplicates) is refused by an add-on before 1.3.0 with "update the add-on" instead of stacking the objects at the origin. Members' betas carry the add-on under its own version (1.3.1), plus `sculptforge_bridge.zip`.
testers:
  - Blender with the add-on from this release: Edit > Preferences > Get Extensions shows SculptForge Bridge 1.3.1; its preferences start with "Add-on version 1.3.1, Blender <version>". Send a cube to SculptForge and back: no notice anywhere.
  - With the old add-on 1.2.1 installed instead: send something from Blender, then open SculptForge's File > Blender: an orange line says the add-on is older than 1.3.1 and how to update. Move a Part in SculptForge and Send to Blender: Blender says "The manifest is from a newer SculptForge; update the add-on" (nothing lands at the origin).
---
Follows fix/bridge-linked-dups (0.16.16-beta.1). Reviewers: `kBlenderAddonVersion` (src/io/BlenderBridge.h) must equal
blender_manifest.toml (`build_addon.py --check` refuses otherwise, so a stamped `--version` fails too: the beta job
no longer stamps). Manifest format 2 only when an object has `matrix_world` or `instance_of`; the add-on still writes 1.
