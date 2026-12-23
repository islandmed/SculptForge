---
whats_new: **Auto UV** always ends: it shows what it is doing, **Cancel** stops it at any point, and on a mesh too detailed for it, it stops after 10 minutes with your model unchanged and offers **Decimate a copy**.
tour: none (no new tool)
fixed: **Auto UV** on a very noisy scan could run for hours without a word. It now shows the stage, percent and time,
  Cancel stops the work at every stage (also over MCP, which gets progress too), and after 10 minutes it stops, changes
  nothing and says what to do next (**Decimate a copy**); **Run without time limit** switches the limit off for one run
  (`uv_auto time_limit=0`).
testers:
  - A detailed scan of 800k+ triangles: Tool > Texture Image > Auto UV. The stage and time move; Cancel stops it at
    once and the CPU goes quiet; the mesh and any old UVs are as before.
---
