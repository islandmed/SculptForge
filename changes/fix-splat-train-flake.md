---
changed: Nothing a user sees: the splat training UI test (tests/ui/splat_train.sfui) and its 1440 and 2880 px variants take turns (a CMake resource lock), because they shared one capture folder and wiped each other's checkpoints when ctest ran them in parallel.
---
Test-only.
