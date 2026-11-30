---
fixed: **Bridge**: sending a model to the other app works again on Windows and macOS: it was written to a misnamed folder since 0.11.0. Reported by @infinder (#245)
---
src/io/BridgeProtocol.h: three constants had one letter doubled by the IP purge (inbox folder, both notifier names). tests/test_bridge.cpp pins every protocol constant and the composed Windows and macOS paths by SHA-256, and checks what Send writes against the documented layout.
