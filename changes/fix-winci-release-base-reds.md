---
changed: Nothing a user sees: four automatic tests now pass on the Windows test machines (a line-ending difference, a thread that started late on a busy machine, a test window that needed a graphics library the machine lacks, and a panel that took longer than 10 s to settle).
---
Tests only (tests/test_stb_patch.cpp, tests/test_http_quit.cpp, tests/quit_during_request.py, tests/ui/cloth_panel.sfui); no app change.
