---
fixed: **AI pictures**: the headless MCP server's viewport_image and view_closeup now show a Part set to Flat shading faceted, as the viewport draws it, so fine engraving can be checked by eye. Fixes #254. Reported by @fnord23.
testers:
  - Any OS: run `sculptforge-cli --mcp`, open a mesh, call part_shading with mode flat, then viewport_image or view_closeup: the picture is faceted, and smooth again with mode default.
---
The live window's pictures already drew each Part's shading; only the headless picture path ignored it. Scene-wide Flat shading and cavity are not part of a headless document (follow-up).
