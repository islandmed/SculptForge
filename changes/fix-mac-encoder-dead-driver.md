---
changed: Build checks: the video encoder's test always runs on a Mac. A crash in it is skipped only on a rented Mac whose virtual graphics driver is gone; anywhere else it counts. Test setup only; nothing changes in the app.
---
tests/tools/mac_driver_probe.cpp runs the test in a process of its own and passes on how it ended. The job summary shows in every run, a green one too, whether the driver was there and the result. A pass without the driver means it excuses nothing: then the skip goes. The quarantine line of `os_video_encoder_mac` is gone.
