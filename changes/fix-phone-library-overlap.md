---
whats_new: **Library on phones**: the open Library no longer covers the tops of the side shelf and the rail.
tour: none (a layout fix)
fixed: **Library strip on phones**: with the Library open on a phone (upright or sideways), the left shelf and the right rail now start
  below the strip, so the Standard tile, Undo/Redo, Dots and Frame stay reachable. Desktop and tablet layouts are unchanged.
testers:
  - Phone, upright and sideways: open the Library with a side shelf open; the shelf and rail start under the strip, nothing is cut off. Close it: they go back.
---
Reviewers: ShellMetrics::libraryH, set in App::shellMetrics when the Library is open; computeShell insets the overlaid shelves. Unit case in tests/test_shell_layout.cpp (no ui test, no CMake row).
