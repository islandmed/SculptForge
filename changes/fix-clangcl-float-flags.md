---
changed: **Windows build**: the compiler's float rules (no fused multiply-adds, no fast-math) were ignored by the Windows compiler and now apply, as on Linux and macOS. No change for x86-64 PCs; Windows on ARM results now match the other platforms.
---
Build-only. clang-cl ignored the GCC-style flags (default -ffp-contract=on).
