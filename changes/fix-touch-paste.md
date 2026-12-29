---
tour: none (tests only)
changed: Internal: the built-in UI tests no longer empty the shared clipboard under one another (a Paste test failed now and then).
no test: it has one, outside tests/: ctest ui_serve_clipboard (CMakeLists.txt, tools/test/warm_ui.py clipboard-check), two test servers on one display
---
