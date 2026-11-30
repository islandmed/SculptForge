---
fixed: Windows on ARM laptops (Snapdragon, OpenGL through Microsoft's compatibility pack) and Windows Subsystem for Linux: big
  frames (orbiting a mesh of a million triangles or more) could lose the graphics device and crash inside the graphics driver.
  The app now runs that driver layer (Mesa's OpenGL over D3D12) with its own driver thread off; the log and the hardware
  profile say so. Orbiting is slower there (about 130-145 instead of 215-260 frames a second on an RTX 3060 under WSL, still far
  above the display's rate); set GALLIUM_THREAD=1 before starting the app to turn that thread back on. Other systems are unchanged.
testers:
  - Windows on ARM (Snapdragon X): open a big project (or a sphere divided to 1M triangles or more) and orbit fast for a minute,
    then sculpt a few strokes. Good: no crash, no frozen or black view. Then Help > Copy log to clipboard: it has a line
    "Driver setting: GALLIUM_THREAD=0 (for Mesa over D3D12)" and an "OpenGL ... on D3D12 (...)" line; paste both to us.
---
core/DriverEnv.h: set first thing in main() (Mesa reads it when the context is made). Detection: Linux with /dev/dxg (the WSL 2 GPU);
Windows where IsWow64Process2 names an ARM64 CPU (our x64 build under emulation; an ARM64 build always). Not set when the user
set GALLIUM_THREAD (any value). Mac, native Linux, Windows x64: nothing set (one stat on Linux, one call on Windows).
