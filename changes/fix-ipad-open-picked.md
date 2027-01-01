---
fixed: iPad: picking a project from Files a second time no longer replaces what you saved in it since. Your saved version stays under
  **File > Open Recent**, the picked file opens beside it, and a line says so.
testers:
  - iPad: File > Open, pick a project, change it, Save, then pick the same file again. The original opens as "2 name"; your saved
    version is under File > Open Recent.
no test: the iPad's own file picker can't be driven by our UI tests; old and new app compared in Apple's simulator (12-31), the shared rule has tests/test_picked_file.cpp
---
