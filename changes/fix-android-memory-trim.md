---
changed: **Android**: the app gives its freed memory back to the system when it goes to the background and when Android asks apps to trim, so a big sculpt that was undone, closed or replaced no longer keeps its memory while you are in another app.
testers:
  - Android tablet or phone: open a sculpt of a few million triangles, undo or close it (File > New), switch to another app for a minute, come back: the sculpt (or the restore offer) is there as before.
  - Android: Settings > Apps > SculptForge (or Developer options > Running services) shows less memory in use while the app is in the background than before.
---
Brief: Google Play memory vitals (Anonymous RSS + Swap, enforced from 2027-02-15) count the resident memory of the app in every state, background included. core/MemoryGuard trimProcessMemory(): glibc malloc_trim / Android mallopt(M_PURGE[_ALL]); App calls it after saveForBackground and on SDL_EVENT_LOW_MEMORY (SDLActivity.onTrimMemory sends it). Test memory_trim_gives_freed_heap_back. Report: ops/android-p90-check REPORT.md.
