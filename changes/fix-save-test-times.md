---
changed: Build checks: the tests that save while strokes are still being placed take less time, and one of them also runs on macOS. Nothing changes in the app.
---
tests/ui/save_waits_*.sfui (1, 2, 3 and 5 strokes; the round of four is gone), their environment in CMakeLists.txt, ci.yml's macOS list,
tools/test/run.py (a test's working folder is part of what a stored pass stands for).
