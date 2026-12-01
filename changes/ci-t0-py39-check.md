---
changed: Build checks: every Python tool and test script is now checked for Python 3.9 compatibility (the VFX packages run them on 3.9) before a change can merge. Test setup only; nothing changes in the app.
---
tools/ci/check_py39.py (T0 step `py39`, ctest `py39_syntax`): syntax, `X | None` in evaluated annotations, a few newer library names.
