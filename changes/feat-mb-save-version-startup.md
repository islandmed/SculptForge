---
whats_new: **Save Version Up** (File, Ctrl+Alt+Shift+S) saves Dragon_v002, v003 and so on in one click. **Preferences > Files** sets a startup project. The timelapse can use **Current view** instead of the turntable. **Help > About** shows your system with a **Copy system info** button.
highlight: Save Version Up, a startup project, timelapse from the current view
tour: none (menu items and settings, no slide)
added: **Save Version Up** (File, Ctrl+Alt+Shift+S): saves the project as the next numbered file beside it (Dragon_v002.sfproj, then _v003), never over an existing file; thanks _wacom on Discord.
  **Startup project** (Preferences > Files): a project that opens at each start as an untitled copy, with Choose, Save current as startup project and Clear; a missing file, or a start that did not survive opening it, falls back to the normal start with a status line; thanks tpqz.draw on Discord.
  **Export timelapse > Camera > Current view**: the camera stays where the view is, no turntable; thanks tpqz.draw on Discord.
  **Help > About > System** shows the version, OS, graphics card and driver, CPU and RAM, with **Copy system info** for bug reports (nothing is sent); thanks chet9999 on Discord.
member_request: true
testers:
  - Any OS: save a project, File > Save Version Up twice; Name_v002 then Name_v003 appear beside it and the first file is unchanged.
  - Any OS: Preferences > Files > Save current as startup project, restart; the scene comes back untitled. Delete startup.sfproj, restart; a sphere and a status line.
  - Any OS: draw a long stroke on a heavy model and press Ctrl+Alt+Shift+S twice at once; two new files, both with the stroke.
  - Any OS: sculpt, Export timelapse, Camera > Current view; the video does not turn.
  - Any OS: Help > About > Copy system info, paste it in a text editor; the GPU and driver lines are right.
---
Files: core/Project.h nextVersionPath (tests project_save_version_up_names); app PanelProject.cpp (saveVersionUp, startup project, Files prefs),
PanelTimeline.cpp (Camera radio, fixed-view job), HardwareProfile.h systemInfoText (test hw_system_info_text), App.cpp About block.
