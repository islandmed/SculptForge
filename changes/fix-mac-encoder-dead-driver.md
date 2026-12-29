---
changed: Build checks: a crash of the Mac's video encoder in its test always counts, and the system's crash report of it is kept. Test setup only; nothing changes in the app.
---
The encoder passed on a hosted Mac without the driver AppleM2ScalerParavirtDriver, so the missing driver alone isn't what crashed it on 12-22; the cause is open. tests/tools/mac_driver_probe.cpp runs the test in a process of its own, ends as it ended, and puts driver yes/no and the result in the job summary, in a green run too. ci.yml keeps the .ips report of the test program as an artifact, also when the rerun passes. The quarantine line of `os_video_encoder_mac` is gone.
