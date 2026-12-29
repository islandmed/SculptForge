---
changed: Build checks: on a rented Mac whose virtual graphics driver is gone, the video encoder's test is skipped and says so; anywhere else a crash in it counts. Test setup only; nothing changes in the app.
---
tests/tools/mac_driver_probe.cpp asks for the driver before the test starts and never touches the encoder. The quarantine line of `os_video_encoder_mac` is gone.
