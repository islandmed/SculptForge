---
fixed: **AI scene replace note fits the status line**: after an AI tool replaced your scene, the status line "Previous scene kept: File > Recover AI-replaced scene" was cut off ("Previous scene ke..."); it now reads "Previous scene kept (File menu)" in every language, and a short status message (up to about 40 characters) gets the room it needs by dropping the least important status chip first. The File menu item keeps its name.
testers:
  - Any OS, 1440 px wide window: Preferences > AI > Let AI tools control this window; let the AI tool replace a scene with Allow for this session on; the status line shows the whole note, and File > Recover AI-replaced scene brings the scene back.
---
Status line text in ten languages, message-aware room in the status bar, a status_cut UI metric, ai_status_line UI test at 1440 + 2880 (English and German, both layouts).
