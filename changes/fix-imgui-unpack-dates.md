---
fixed: **Building from source in an existing build folder** rebuilds everything that uses the interface library after that library is updated, instead of mixing the old and new versions.
tour: none (a build fix)
testers:
  - Building from source with a build folder from 0.16.23, after the next library update: build again in the same folder; it finishes without errors.
---
The files of the ImGui archive are dated when unpacked (DOWNLOAD_EXTRACT_TIMESTAMP FALSE). The other dependencies get the same change later.
