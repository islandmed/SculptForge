---
changed: **Build tooling**: the repo's own Python tools are checked for Python 3.9 compatibility on every test run (the VFX-platform builds and Rocky 9 still run 3.9), the release script checks What's New and the highlights for unbacked performance figures before it stages, and regenerating the CJK UI fonts gives identical files unless the glyph set changed.
---
Tooling only; no user-visible change in the app.
