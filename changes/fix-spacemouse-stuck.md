---
whats_new: **SpaceMouse device log**: **Preferences > Input > SpaceMouse > Log device reports** writes what your SpaceMouse sends to a file on your computer, to paste into a bug report.
tour: none (a troubleshooting switch in Preferences)
added: **Log device reports** (Preferences > Input > SpaceMouse, or the environment variable `SF_SPACEMOUSE_LOG=1`; off unless switched on, local only): writes the SpaceMouse's axis values and its raw HID reports with their report ids and times to `spacemouse-log.txt` in the user data folder (no paths or names in it); **Copy log** puts a short excerpt on the clipboard. To paste into a bug report as text.
testers:
  - SpaceMouse owners, any OS: switch on **Log device reports**, move the cap for ten seconds, switch it off, **Copy log** and paste it into your report.
---
