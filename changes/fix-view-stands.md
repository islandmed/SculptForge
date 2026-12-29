---
fixed: Right after turning a heavy model, a stroke that is still being applied no longer makes the view stutter.
---
- At rest with a stroke on its way to the mesh or the graphics card the finished view is drawn once and shown again until something in it changes (Renderer::viewStands). SF_VIEW_STANDS=0: as before; =check: each one is drawn too and compared to the bit.
