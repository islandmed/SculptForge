---
whats_new: **Timelapse**: the export dialog shows where the video will be saved (**Change...** picks another folder, and the last one is remembered), and when it is done a notice stays on screen with the path, **Show in Finder / Explorer / Files** and **Copy path**.
tour: none (the export dialog and its notice; no tour slide shows them)
fixed: **Timelapse export**: the saved path showed only in the progress box and the status line, so it was gone once the render finished. A notice now stays until you close it (x or Esc) with the full path, Show in Finder / Explorer / Files (the folder opens with the file selected on macOS and Windows; the folder on Linux) and Copy path; the message is in the status history too. Reported by Fenix.
changed: **Export timelapse**: the File text box is a **Save to** row (folder and file name, shortened in the middle, the full path in the tooltip) with a **Change...** button that opens the save dialog; the last folder chosen is remembered. The default name and place are unchanged until you pick one, and each project gets its own name. A name that is already taken gets -2, so a second export does not replace the first video.
testers:
  - macOS (also Windows, Linux): Edit > Sculpt Timeline > film icon. The dialog shows Save to with Change...; pick another folder, Export. When it finishes, a notice stays at the bottom of the canvas; wait a minute, it is still there.
  - Show in Finder opens the folder with the video selected (Explorer: selected too; Linux: the folder). Copy path, then paste somewhere: it is the exact path. x or Esc closes the notice.
  - Mac and Windows: save to a folder whose name has spaces and accents (for example "Mes vidéos"), then Show in Finder / Explorer: the folder opens with the video selected.
  - Open the dialog again: it starts in the folder you chose last.
---
Brief: timelapse-where-saved (Fenix's report, macOS 0.14.5). Path with spaces, quotes, `;` and non-ASCII are covered by tests/test_open_url.cpp.
