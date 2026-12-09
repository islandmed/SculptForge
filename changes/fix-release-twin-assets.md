---
fixed: The release page says which fixed-name downloads (`sculptforge_maya.zip`, `SculptForge-macos.dmg` and the rest) are the same file as the versioned one, so it is clear which is latest. Fixes #265.
tour: none (release page only)
---
Release notes now end with one generated line per version-less copy (tools/release/site_download_names.py --twin-notes, the same list the site links use); the self-test checks the list against release.yml.
