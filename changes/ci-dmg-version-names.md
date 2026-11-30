---
whats_new: **Downloads carry their version**: the website's download buttons now save files named with the version (for example `SculptForge-0.15.0-darwin-universal.dmg`), and the Maya script zip is versioned like the Blender add-on's.
changed: The website's download links name the versioned release files (macOS .dmg, Windows, Linux, the Claude Desktop bundles and the Blender add-on) instead of the version-less copies, so a saved file says which version it is. The Maya script zip is now `sculptforge_maya-X.Y.Z.zip` (the version-less `sculptforge_maya.zip` stays for fixed links). Release assets and the update feed are unchanged.
testers:
  - Website home page, Download: save the macOS or Windows file; its name has the version number.
---
The Pages deploy step rewrites the links through tools/release/site_download_names.py (ctest release_site_download_names). release.yml's publish job dispatches the Website workflow once the assets are up (a release made with the workflow token starts no release event), as integrations.yml does, so the links follow every release.
