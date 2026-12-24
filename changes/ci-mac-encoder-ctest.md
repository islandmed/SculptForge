---
changed: Build checks: on macOS the video encoder's test runs on its own with a time limit, and repeating a failed test can no longer hang a whole check. Test setup only; nothing changes in the app.
---
tools/test/run.py `rerun_limit`, ctest `os_video_encoder_mac`, tests/quarantine.txt.
