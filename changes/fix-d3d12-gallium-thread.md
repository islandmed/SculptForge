---
fixed: Windows Subsystem for Linux: big frames (orbiting a mesh of a million triangles or more) could lose the graphics
  device and crash inside the graphics driver. The app now runs that driver layer (Mesa's OpenGL over D3D12) with its own driver thread off; the log and the hardware
  profile say so. Orbiting is slower there (about 130-145 instead of 215-260 frames a second on an RTX 3060 under WSL, still far
  above the display's rate); set GALLIUM_THREAD=1 before starting the app to turn that thread back on. Other systems are unchanged.
testers:
  - Windows on ARM (Snapdragon X; nothing changes there yet, we want to know whether it needs the same): sphere divided to
    1M triangles or more, orbit fast for a minute, sculpt a few strokes. Tell us if it crashed, froze or went black, and paste
    the "OpenGL ... on ..." line from Help > Copy log to clipboard.
---
core/DriverEnv.h: set first thing in main() (Mesa reads it when the context is made). Detection: Linux with /dev/dxg (the WSL 2 GPU).
Not set when the user set GALLIUM_THREAD (any value). Mac, native Linux, Windows (Windows on ARM too, until a device shows the
crash): nothing set (one stat on Linux).
