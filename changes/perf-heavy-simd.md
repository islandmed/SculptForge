---
changed: Big brushes on heavy models: Standard and Clay work out four vertices at once. Each dab moves the surface exactly as
  it did one vertex at a time. On a 28M-triangle model the Standard brush's exact pass went from 97 to 82 ms a dab (Windows,
  12 threads). On every build that has the fast loop: Windows, Linux and Mac, Intel and ARM (Apple silicon too).
---
