---
whats_new: **Library on phones**: the open Library no longer covers the tops of the side shelf and the rail.
tour: none (a layout fix)
fixed: **Library strip on phones**: with the Library open on a phone held upright, the left shelf and the right rail now start below
  the strip, so the Standard tile, Undo/Redo, Dots and Frame stay reachable. Held sideways there is no room for them under the strip: both side
  shelves fold while the Library is open (their edge lines stay, and pressing one closes the Library and brings the shelf back), and
  closing the Library restores what was open. Desktop and tablet layouts are unchanged.
testers:
  - Phone, upright: open a side shelf and the Library; the shelf and rail start under the strip, nothing is cut off. Close it: they go back.
  - Phone, sideways: open the Library; the side shelves fold and their edge lines stay. Press a side line: the Library closes and the shelf is back.
---
Reviewers: ShellMetrics::libraryH, set in App::shellMetrics when the Library is open; computeShell insets the overlaid shelves, and folds them (ShellGeometry::libraryFolded) when under kOverlayShelfMinH is left; App::setShelfHidden turns "open" on a folded side into "close the Library". Unit case in tests/test_shell_layout.cpp (no ui test, no CMake row). Built on feat/edge-ui; the main-based version is fix/phone-library-overlap @ 5f3d4ff4.
