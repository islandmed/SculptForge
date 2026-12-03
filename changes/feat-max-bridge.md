---
whats_new: **3ds Max bridge**: sculpt your 3ds Max meshes in SculptForge and send them back into the same objects. Choose **File > 3ds Max > Exchange folder...** (and the same folder in the SculptForge script in 3ds Max), send from Max, sculpt, then **File > 3ds Max > Send to 3ds Max**. Requested by a member.
highlight: A two-way 3ds Max bridge (requested by a member)
added: **3ds Max bridge**: `integrations/max/sculptforge_max.py` (one Python file, pymxs, 3ds Max 2022 or newer: a
  SculptForge menu and macros to send the selected meshes, get what SculptForge sends back, and watch for it) and
  **File > 3ds Max** (Send to 3ds Max, Get from 3ds Max, Get automatically, Exchange folder...). The Maya bridge's
  folder design: one folder chosen in both apps, OBJ files with quads and UVs and a strictly checked manifest, no
  ports, nothing in the folder is run, off until a folder is chosen. Each object replaces the mesh of the Max node of
  the same name (transform, parent, material and modifiers stay; the whole Get is one undo step), new objects become
  Editable Polys; 3ds Max's Z-up is turned to Y-up and back. Commands `max_send` / `max_receive`. The folder protocol
  is now shared with the Maya bridge (`io/FolderBridge`), unchanged for Maya. Guide: Working with 3ds Max.
member_request: true
member_credit: Richard Throgmorton (MakIt3D)
testers:
  - 3ds Max 2022 or newer, see TESTERS.md "3ds Max bridge": Scripting > Run Script > sculptforge_max.py adds a SculptForge menu; same folder in both apps; send an Editable Poly with UVs from Max, sculpt, send back: the object's mesh is replaced, transform and material stay, one undo step.
---
The script has not run inside a real 3ds Max (no licence here): written against the pymxs / MAXScript reference and tested with a mocked pymxs (tests/max). Member tests in Max.
