---
added: **SpaceMouse probe for macOS** (`SculptForge --hid-probe [vid:pid]`; reported by @fenixpoints): for ten seconds it listens to a SpaceMouse's raw input reports (shared, read only: the device is never taken from its driver and nothing is sent to it) beside what the system's joystick interface says about the same device, and prints a short text to paste into a report: the devices macOS lists, whether they could be listened to, how many reports of each kind arrived, the first few in full with the six axes and buttons read from them. It tells a SpaceMouse that macOS hides while its driver runs from one SculptForge reads wrongly. Other systems say it is not available. Guide: Navigation > SpaceMouse.
testers:
  - macOS with a SpaceMouse (driver running or not): quit SculptForge, run `/Applications/SculptForge.app/Contents/MacOS/SculptForge --hid-probe` in Terminal, turn the cap and press the buttons for ten seconds, paste the text it prints (under 1,500 characters).
---
Core: core/HidProbe.{h,cpp} (report reader, bounded log, text; tests/test_hidprobe.cpp); app/HidProbe.cpp (IOHIDManager shared open + SDL joystick; macOS only).
