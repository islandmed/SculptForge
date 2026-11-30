---
fixed: After Bake Micro your strokes went to the coarse source Part under the dense baked surface and poked through it as bumps. Now the baked Part is the active one and the source is hidden (kept; one Undo brings back the state before the bake), and the status line says which: "Baked Micro 4 into 'Sphere baked' (21.0M); 'Sphere' is hidden". Sculpting a Part that sits inside a much denser visible Part shows a one-time note naming both.
---
Core: micro_bake (src/core/MicroCommands.cpp, PartStep as Make Boolean Mesh uses); Document::buriedPartNote + App::beginStroke note; ui test bake_micro_active.
