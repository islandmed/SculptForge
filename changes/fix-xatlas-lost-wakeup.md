---
tour: none (no new tool)
fixed: A rare freeze when an unwrap ended, above all one stopped early: **Auto UV**, or a Part merge or remesh that
  carries a texture, could wait for ever for a helper thread that had missed its wake-up call.
testers:
  - Auto UV on a detailed mesh, press Cancel at once, several times: every time it ends and the app stays usable.
---
