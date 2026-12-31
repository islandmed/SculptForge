---
fixed: Android: picking a project from the system's file list a second time no longer replaces what you saved in it since. Your saved
  version stays under **File > Open Recent**, the picked file opens beside it, and a line says so.
fixed: Android: a model picked from **Recent** or **Downloads** in the system's file list opens. It was taken for a project before. A file
  of a kind SculptForge doesn't open, an empty one or one that can't be read now says that.
testers:
  - Android: File > Open, pick a project, change it, Save, then pick the same file again. The original opens as "2 name"; your saved
    version is under File > Open Recent.
  - Android: File > Open, pick a GLB, OBJ or STL under Recent, then one under Downloads. Each opens with its own name.
  - Android: File > Open, pick a PDF or a text file. A note says SculptForge can't open this kind of file; the scene stays.
---
