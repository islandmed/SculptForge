---
whats_new: **Voxel Remesh Resolution** now goes down to 4 for very coarse starts, with **Coarse / Medium / Fine / Very fine** buttons under the slider (Medium is the default, 200).
tour: none (options in an existing panel)
member_request: true
queue: 1583547652895801384
added: **Voxel Remesh Resolution** (Tool > Remesh) goes from 4 to 4096 (was 32 to 4096; `remesh resolution=` and the command bar `remesh 12` too).
  4 to 16 make a small closed mesh to start a sculpt from. The slider has its own first stretch for
  4 to 31, four buttons under it jump to **Coarse** (16), **Medium** (200), **Fine** (512) and **Very fine** (1024), Ctrl+click or a double-click types an exact
  value and **Medium** puts the default, 200, back. The triangle estimate under the slider and the memory line above
  512 are unchanged.
changed: Voxel Remesh on an open Part (one with holes or torn edges) closes wide gaps in proportion to the Resolution, so at Resolutions below 96 it closes wide gaps less than before and a Part no longer comes out as a box. The default Resolution is unchanged.
testers:
  - Any OS: sphere, Tool > Remesh, Coarse: the result is a closed, low-poly shape with no holes; try Resolution 4, 8 and 12 on a torus and on a flat plate.
  - Any OS: drag the Resolution slider from end to end (4 to 4096), click each of the four buttons, click Medium (back to 200), Ctrl+click or double-click and type 24.
  - PC with 16 GB or more: Very fine (1024) on a sphere: the line under the slider gives the triangles and memory, Cancel stops it and the Part is unchanged.
---
Reuses the estimate, memory warnings, confirm dialog and Cancel already on main (PanelRetopo.cpp, MemoryGuard). Seam blend strength for merged Parts is a different feature and not part of this change.
