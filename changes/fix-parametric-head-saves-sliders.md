---
whats_new: A saved **Parametric Head** reopens with its sliders where you left them.
highlight:
tour: none (no new tool)
fixed: A **Parametric Head** project saved before **Sculpt It** now keeps its slider values: it reopens with the
  sliders live and where you left them. Before, the panel showed every slider at 0 and the first drag replaced your face.
  Heads saved by 0.16.17 to 0.16.21 have no stored values and open as ordinary meshes, so nothing overwrites them.
testers:
  - Any OS: File > New from Starter Mesh > New Parametric Head, move sliders, save, reopen. Good: the sliders are where
    you left them and the face does not jump when you drag one.
  - Open a head saved with 0.16.21. Good: the face is as you left it and the panel offers a new head instead of sliders.
limits: not covered: Undo does not restore the shape after a slider drag (sliders make no undo step; double-click, Reset
  or reopening are the ways back); heads saved by 0.16.21 or older have no values and open as plain meshes; 0.16.21
  itself still shows them at 0.
---
