---
changed: The nightly GPU render check (every shading mode drawn at 1M triangles) runs with Mesa's driver thread off on D3D12 (Windows with WSL, Windows on ARM): that driver thread removed the GPU device and crashed inside the driver, so the check was red on those machines since it was added.
---
Test setup only (CMakeLists.txt); no app change. Cause is in Mesa 25.2.8's threaded buffer path; GALLIUM_THREAD=0 passed 3 of 3 runs on the RTX 3060 WSL path.
