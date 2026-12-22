---
whats_new: **Auto UV** always ends: it shows what it is doing, **Cancel** stops it at any point, and on a mesh too detailed for it, it stops after 10 minutes and offers **Decimate a copy**.
tour: none (no new tool)
fixed: **Auto UV** on a very noisy scan could run for hours without a word. It now shows the stage, percent and time,
  Cancel stops the work at every stage (also over MCP, which gets progress too), and after 10 minutes it stops with a
  note on what to do; **Run without time limit** switches that off for one run (`uv_auto time_limit=0`).
testers:
  - A detailed scan of 800k+ triangles: Tool > Texture Image > Auto UV. The stage and time move; Cancel stops it at
    once and the CPU goes quiet; the mesh and any old UVs are as before.
---
