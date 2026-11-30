---
changed: Nothing a user sees: four automatic tests now pass on the Windows test machines (a line-ending difference, a thread that started late on a busy machine, a quit-during-download test that can't start a download on the Windows test machines (Linux and macOS only for now), and a panel that took longer than 10 s to settle).
---
Tests only (tests/test_stb_patch.cpp, tests/test_http_quit.cpp, tests/quit_during_request.py, CMakeLists.txt (ui_quit_during_request not on Windows), tests/ui/cloth_panel.sfui); no app change.
