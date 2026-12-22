---
fixed: The Library has its close button again (the x at the right end of its header), and in the 2027 layout the Tool Shelf starts below the open Library instead of hiding under it.
---
LibraryBrowser.cpp: an always-shown close button (never clipped by the header's right-hand group); Ui2027.cpp: the calm column and
its Tools pill start below the open strip (end above it when the Library sits at the bottom). UiTest: library_y0 / library_y1.
Tests: library_2027_close at 1440 + 2880, library_2027_close_ipad (2388x1668 touch). Reported on 0.16.19 Windows.
